#include "ssx/launcher/launcher_app.h"

#include "screen_common.h"
#include "ssx/core/log.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/system_info.h"
#include "ssx/platform/time.h"
#include "ssx/launcher/style.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <sstream>
#include <optional>

namespace ssx::launcher {
namespace {

// A texture pack for PCSX2 that isn't in a file: one of the folders "SLUS-20772" and "replacements" is it, or is in it.
bool IsPackFolder(const std::string& path, int depth = 0) {
  std::string name = platform::FileName(path);
  for (char& c : name) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  if (name == "replacements") return true;
  for (const platform::DirectoryEntry& e : depth < 3 ? platform::ListDirectory(path) : std::vector<platform::DirectoryEntry>{}) {
    if (e.isDirectory && IsPackFolder(platform::JoinPath(path, e.name), depth + 1)) return true;
  }
  return false;
}

std::string Lower(std::string text) {
  for (char& c : text) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  return text;
}

std::string Gigabytes(u64 bytes) { return std::format("{:.1f} GB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0)); }

// Text in lines no wider than `maxWidth` pixels, broken at spaces and where it has line ends itself.
std::vector<std::string> WrapText(render::Canvas& c, render::FontId font, float px, const std::string& text, float maxWidth) {
  std::vector<std::string> lines;
  std::istringstream in(text);
  for (std::string given; std::getline(in, given);) {
    lines.emplace_back();
    std::istringstream words(given);
    for (std::string word; words >> word;) {
      std::string& line = lines.back();
      if (line.empty()) line = word;
      else if (const std::string longer = line + " " + word; c.MeasureText(font, px, longer) <= maxWidth) line = longer;
      else lines.push_back(word);
    }
  }
  return lines;
}

constexpr float kSideBarHintX = 32.0f, kPageHintX = 76.0f;  // where the line of button hints starts

}  // namespace

LauncherApp::LauncherApp(std::vector<GameEntry> entries, ui::Theme theme, Settings settings, SettingsEnvironment env,
                         std::string settingsPath, InstallController* installer)
    : theme_(theme),
      baseTheme_(theme),
      main_(std::move(entries), theme),
      settingsScreen_(theme, std::move(env)),
      online_(theme),
      join_(theme),
      lobby_(theme, LobbyKind::SingleEvent),
      outfit_(theme),
      memoryCards_(theme),
      serverScreen_(theme),
      leaderboards_(theme),
      replays_(theme),
      workshop_(theme),
      modDownload_(theme),
      studioScreen_(theme),
      creatorScreen_(theme),
      paintScreen_(theme),
      settings_(settings),
      saved_(settings),
      settingsPath_(std::move(settingsPath)),
      installer_(installer) {}

void LauncherApp::OpenSettings(SettingsPage page) {
  settingsScreen_.SetPage(page);
  // The Games page starts on the game selected in the list.
  settingsScreen_.SetGames(main_.Entries());
  if (main_.Selected() >= 0 && main_.Selected() < static_cast<int>(main_.Entries().size())) {
    settingsScreen_.SelectGame(main_.Entries()[static_cast<size_t>(main_.Selected())].id);
  }
  if (screen_ != Screen::Settings) {
    settingsFrom_ = screen_;
    settingsFocus_ = ui::HashId("settings");  // the gear
  }
  screen_ = Screen::Settings;
  focusOnEnter_ = true;
}

bool LauncherApp::ToggleSettings(ui::Context& ui) {
  if (DialogOpen() || ui.KeyCapture() || ui.TextInputActive()) return false;
  if (screen_ == Screen::Settings) {
    LeaveSettings(ui);
    return true;
  }
  const ui::WidgetId focus = ui.FocusedId();
  OpenSettings(settingsScreen_.Page());
  settingsFocus_ = focus;
  return true;
}

void LauncherApp::LeaveSettings(ui::Context& ui) {
  screen_ = settingsFrom_;
  focusOnEnter_ = false;
  ui.SetFocus(settingsFocus_);
  SaveIfChanged();
}

bool LauncherApp::ToggleUnstartedGames() {
  if (screen_ != Screen::Main || DialogOpen()) return false;
  main_.SetShowUnstarted(!main_.ShowsUnstarted());
  return true;
}

void LauncherApp::OpenGameMenu(std::string gameName, std::vector<GameCheat> cheats, bool canRestart, std::string note, GameMenuExtras extras) {
  if (installer_) installer_->Update(main_.MutableEntries());  // a game started at once (--play) comes before any Update
  gameMenuName_ = std::move(gameName);
  gameMenuNote_ = std::move(note);
  gameMenuExtras_ = std::move(extras);
  if (dialog_.kind == DialogKind::EndEvent) CloseDialog();
  quitAsked_ = false;
  cheats_ = std::move(cheats);
  cheatChanges_.clear();
  raceInfo_.reset();
  cheatsShown_ = false;
  cheatsFocus_ = false;
  cheatsLastFocus_ = ui::kNoWidget;
  gameMenuSettings_ = false;
  gameMenuFocus_ = true;
  gameMenuRestart_ = canRestart;
  gameMenuTime_ = 0.0f;
}

namespace {
constexpr double kStyleLookSeconds = 1.0;  // how often the style's files are looked at
constexpr double kPreviewSeconds = 0.15;   // on a game before its look is shown, so that passing over the list changes nothing
}  // namespace

std::string LauncherApp::WantedStyle() const {
  const auto has = [&](const std::string& id) {
    return std::any_of(styleSources_.begin(), styleSources_.end(), [&](const StyleSource& s) { return s.id == id && !s.name.empty(); });
  };
  const Screen on = Under();
  if (settings_.matchOnlineGame && on != Screen::Main && on != Screen::MemoryCards && on != Screen::Workshop && on != Screen::Downloads && on != Screen::Studio && on != Screen::Creator && on != Screen::Clothes) {
    if (std::string game = lobby_.ThisEvent().game; has(game)) return game;
  }
  if (settings_.launcherStyle != kLastGameStyle) return settings_.launcherStyle;
  // Neither for SSX Online nor for a game that has no look of its own.
  if (screen_ == Screen::Main && previewOn_) {
    const auto& entries = main_.Entries();
    const auto selected = static_cast<size_t>(main_.Selected());
    if (selected < entries.size() && entries[selected].kind == EntryKind::Game && has(entries[selected].id)) return entries[selected].id;
  }
  return settings_.lastGame;
}

const std::string& LauncherApp::SettledStyle(double now) {
  const bool arrived = previewOn_ != screen_;
  previewOn_ = screen_;
  std::string id = WantedStyle();
  if (arrived || screen_ == Screen::Settings) preview_ = previewNext_ = id;  // nothing to pass over there
  if (id != previewNext_) {
    previewNext_ = std::move(id);
    previewSince_ = now;
  }
  if (preview_ != previewNext_ && (now >= previewSince_ + kPreviewSeconds || now < previewSince_)) preview_ = previewNext_;
  return preview_;
}

void LauncherApp::RefreshStyle(render::Canvas& canvas, double now, bool look) {
  // What there is, only looked up when an install changed, and now and then for files changed by hand.
  std::string installs;
  for (const GameEntry& e : main_.Entries()) {
    if (!e.artDir.empty()) installs += '\n' + e.id + '\t' + e.artDir;
  }
  const bool due = look && (now >= styleLooked_ + kStyleLookSeconds || now < styleLooked_);
  bool changed = installs != styleInstalls_;
  if (changed || due) {
    styleInstalls_ = installs;
    styleLooked_ = now;
    std::vector<StyleSource> found;
    for (const GameEntry& e : main_.Entries()) {
      if (!e.artDir.empty()) found.push_back({e.id, platform::JoinPath(e.artDir, install::kArtStyleDir), {}, 0});
    }
    if (!ownStylesDir_.empty()) {
      std::vector<platform::DirectoryEntry> own = platform::ListDirectory(ownStylesDir_);
      std::sort(own.begin(), own.end(), [](const auto& a, const auto& b) { return a.name < b.name; });
      for (const platform::DirectoryEntry& e : own) {
        if (e.isDirectory) found.push_back({kOwnStylePrefix + e.name, platform::JoinPath(ownStylesDir_, e.name), {}, 0});
      }
    }
    for (StyleSource& f : found) {
      f.stamp = StyleStamp(f.dir);
      const auto known = std::find_if(styleSources_.begin(), styleSources_.end(), [&](const StyleSource& s) { return s.dir == f.dir; });
      if (known != styleSources_.end() && known->stamp == f.stamp) {
        f.name = known->name;
        continue;
      }
      changed = true;
      if (f.stamp != 0) f.name = ReadStyleName(f.dir);
      // One that is being worked on may be broken for a moment: it stays as it was read last.
      if (f.stamp != 0 && f.name.empty() && known != styleSources_.end()) f.name = known->name;
    }
    changed = changed || found.size() != styleSources_.size();
    styleSources_ = std::move(found);
    if (changed) {
      std::vector<StyleChoice> choices;
      for (const StyleSource& s : styleSources_) {
        if (!s.name.empty()) choices.push_back({s.id, s.name});
      }
      settingsScreen_.SetStyles(std::move(choices));
    }
  }

  std::string wanted = look ? SettledStyle(now) : WantedStyle();
  if (!look && wanted == previewNext_) wanted = preview_;  // over a game: as it was when that started
  const auto source = std::find_if(styleSources_.begin(), styleSources_.end(), [&](const StyleSource& s) { return s.id == wanted && !s.name.empty(); });
  const std::string dir = source == styleSources_.end() ? std::string() : source->dir;
  if (!changed && dir == styleDir_) return;
  styleDir_ = dir;
  const ui::Theme* theme = &baseTheme_;
  if (!dir.empty()) {
    KeptStyle& kept = styles_[dir];  // kept: its letters stay in the font atlas
    if (kept.stamp != source->stamp) {
      if (kept.stamp != 0) canvas.ForgetImageFiles(dir);
      if (std::optional<LoadedStyle> read = LoadStyle(dir, baseTheme_, canvas.Fonts(), kept.style.font)) {
        kept.style = std::move(*read);
        if (kept.usable) log::Info("Launcher style '{}' has changed: read again", source->name);
        kept.usable = true;
      }
      kept.stamp = source->stamp;
      ++kept.revision;
    }
    if (kept.usable) theme = &kept.style.theme;
  }
  theme_ = *theme;
  main_.SetTheme(theme_);
  settingsScreen_.SetTheme(theme_);
  online_.SetTheme(theme_);
  join_.SetTheme(theme_);
  lobby_.SetTheme(theme_);
  outfit_.SetTheme(theme_);
  memoryCards_.SetTheme(theme_);
  leaderboards_.SetTheme(theme_);
  replays_.SetTheme(theme_);
  workshop_.SetTheme(theme_);
  modDownload_.SetTheme(theme_);
  studioScreen_.SetTheme(theme_);
  creatorScreen_.SetTheme(theme_);
  paintScreen_.SetTheme(theme_);
  serverScreen_.SetTheme(theme_);
}

namespace {
constexpr double kNoticeSeconds = 3.0;
constexpr double kNoticeFade = 0.25;
constexpr float kNoticeLeft = 40.0f;
constexpr float kNoticeBottom = 104.0f;  // what the buttons do is under them (DrawScreenHints)
constexpr size_t kMaxNotices = 4;  // more at once would cover the picture; the oldest goes first
}  // namespace

void LauncherApp::NoteController(const std::string& name, bool connected, double now) {
  Note(connected ? "Controller connected" : "Controller disconnected", name.empty() ? std::string("Controller") : name, now);
}

void LauncherApp::Note(const std::string& title, const std::string& text, double now) {
  std::erase_if(notices_, [&](const Notice& n) { return n.title == title && n.name == text; });
  notices_.push_back({title, text, now});
  if (notices_.size() > kMaxNotices) notices_.erase(notices_.begin());
}

bool LauncherApp::HasNotices(double now) const {
  return std::any_of(notices_.begin(), notices_.end(), [&](const Notice& n) { return now - n.shown < kNoticeSeconds; });
}

RaceInfo LauncherApp::Named(RaceInfo race) const {
  for (const GameEntry& e : main_.Entries()) {
    if (race.game.empty() && e.id == race.gameId) race.game = e.name;
  }
  for (const GameEventLists& lists : eventLists_) {
    for (const LobbyMap& m : lists.maps) {
      if (race.map.empty() && !m.contentId.empty() && m.contentId == race.courseId) race.map = m.name;
    }
    for (const LobbyCharacter& c : lists.characters) {
      for (RaceInfo::Rider& r : race.riders) {
        if (r.character.empty() && !c.contentId.empty() && c.contentId == r.characterId) r.character = c.name;
      }
    }
  }
  for (RaceInfo::Rider& r : race.riders) {
    if (!r.character.empty() || !r.characterId.starts_with(kCustomCharacterIds)) continue;
    const auto mine = std::find_if(made_.begin(), made_.end(), [&](const LobbyCharacter& c) { return c.contentId == r.characterId; });
    r.character = mine != made_.end() ? mine->name : kCustomCharacter;
  }
  return race;
}

void LauncherApp::DrawRace(render::Canvas& canvas, Vec2 size, RaceInfo race, double now) {
  RefreshStyle(canvas, now, false);
  const float s = ui::ScreenScale(size), pad = 40.0f * s;
  const float w = std::min(1100.0f * s, size.x - 80.0f * s);
  const float h = std::min((230.0f + 60.0f * static_cast<float>(race.riders.size()) + (race.more.empty() ? 0.0f : 34.0f)) * s, size.y - 120.0f * s);
  const Rect plate((size.x - w) * 0.5f, (size.y - h) * 0.5f, w, h);
  canvas.FillRect(plate, theme_.panel.WithAlpha(0.88f), theme_.Round(16.0f * s));
  DrawRaceInfo(canvas, theme_, Named(std::move(race)), Rect(plate.x + pad, plate.y + pad * 0.7f, w - pad * 2.0f, h - pad * 1.4f), s);
}

bool LauncherApp::DrawNotices(render::Canvas& canvas, Vec2 size, double now) {
  std::erase_if(notices_, [&](const Notice& n) { return now - n.shown >= kNoticeSeconds; });
  if (notices_.empty()) return false;
  RefreshStyle(canvas, now, false);
  const float s = ui::ScreenScale(size);
  const float titlePx = 24.0f * s, namePx = 34.0f * s, pad = 18.0f * s, gap = 10.0f * s;
  const float h = pad * 2.0f + titlePx + namePx + 6.0f * s;
  const float maxW = size.x * 0.6f;
  float y = size.y - kNoticeBottom * s - h;  // the latest at the bottom
  for (auto notice = notices_.rbegin(); notice != notices_.rend(); ++notice) {
    const Notice& n = *notice;
    const double age = now - n.shown;
    // Slides in from the side and fades in, then fades out.
    const float in = static_cast<float>(std::clamp(age / kNoticeFade, 0.0, 1.0));
    const float out = static_cast<float>(std::clamp((kNoticeSeconds - age) / kNoticeFade, 0.0, 1.0));
    const float a = std::min(in, out);
    const std::string name = detail::FitText(canvas, theme_.fontBold, namePx, n.name, maxW - pad * 2.0f);
    const float w = std::clamp(std::max(canvas.MeasureText(theme_.fontBold, namePx, name),
                                        canvas.MeasureText(theme_.fontSemiBold, titlePx, n.title)) + pad * 2.0f + 6.0f * s,
                               320.0f * s, maxW);
    const float x = kNoticeLeft * s - (1.0f - in) * 30.0f * s, top = y;
    canvas.FillRect(Rect(x, top, w, h), theme_.panel.WithAlpha(0.94f * a), theme_.Round(10.0f * s));
    canvas.FillRect(Rect(x, top, 6.0f * s, h), theme_.accent.WithAlpha(a), theme_.Round(3.0f * s));
    canvas.DrawTextBaseline(theme_.fontSemiBold, titlePx, Vec2(x + pad + 6.0f * s, top + pad + titlePx * 0.85f),
                            theme_.textDim.WithAlpha(theme_.textDim.a * a), n.title);
    canvas.DrawTextBaseline(theme_.fontBold, namePx, Vec2(x + pad + 6.0f * s, top + pad + titlePx + 6.0f * s + namePx * 0.85f),
                            theme_.textPrimary.WithAlpha(a), name);
    y -= h + gap;
  }
  return true;
}

void LauncherApp::DrawStillThere(render::Canvas& canvas, Vec2 size, int seconds, double now) {
  RefreshStyle(canvas, now, false);
  const float s = ui::ScreenScale(size), w = std::min(760.0f * s, size.x - 80.0f * s), h = 250.0f * s;
  canvas.FillRect(Rect(0.0f, 0.0f, size.x, size.y), Color(0.0f, 0.0f, 0.0f, 0.55f));
  const Rect plate((size.x - w) * 0.5f, (size.y - h) * 0.5f, w, h);
  canvas.FillRect(plate, theme_.panel.WithAlpha(0.97f), theme_.Round(16.0f * s));
  const auto line = [&](render::FontId font, float px, float y, Color colour, const std::string& text) {
    const std::string fits = detail::FitText(canvas, font, px, text, w - 60.0f * s);
    canvas.DrawTextBaseline(font, px, Vec2(plate.x + (w - canvas.MeasureText(font, px, fits)) * 0.5f, plate.y + y), colour, fits);
  };
  line(theme_.fontBold, 52.0f * s, 82.0f * s, theme_.textPrimary, "Still there?");
  line(theme_.fontSemiBold, 30.0f * s, 142.0f * s, theme_.textPrimary, std::format("You leave the party in {} second{}.", seconds, seconds == 1 ? "" : "s"));
  line(theme_.fontSemiBold, 26.0f * s, 196.0f * s, theme_.textDim, "Press anything to stay.");
}

void LauncherApp::DrawLoading(ui::Context& ui, render::Canvas& canvas, const std::string& text) {
  if (installer_) installer_->Update(main_.MutableEntries());  // an event started at once comes before any Update
  RefreshStyle(canvas, ui.Time(), false);
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  detail::DrawBackground(f, theme_, vote_.Shown());
  vote_.Update(ui.DeltaTime());
  vote_.Draw(f, theme_);
  const float px = (vote_.Shown() ? 40.0f : 56.0f) * f.s;
  const std::string shown = detail::FitText(canvas, theme_.fontBold, px, text, (f.W - 160.0f) * f.s);
  canvas.DrawTextBaseline(theme_.fontBold, px, Vec2(80.0f * f.s, (f.H - 90.0f) * f.s), theme_.textPrimary, shown);
}

void LauncherApp::ShowVote(const VoteResult& vote) {
  std::vector<PartyPick> games;
  for (const std::string& id : lobby_.VoteGames()) games.push_back({.gameId = id});
  std::vector<std::pair<std::string, std::string>> logos;
  for (const GameEntry& e : main_.Entries()) logos.emplace_back(e.id, e.logoPath);
  vote_.Show(vote, lobby_.Content(), games, lobby_.VoteMaps(), logos);
}

GameMenuAction LauncherApp::UpdateGameMenu(ui::Context& ui, render::Canvas& canvas) {
  if (ui.Input().navCancel) ui.AddCue(ui::Cue::Back);  // it always leads somewhere here
  const GameMenuAction action = UpdateGameMenuScreens(ui, canvas);
  if (!hintButtons_ || DialogOpen() || ui.KeyCapture()) return action;
  if (gameMenuSettings_) {
    DrawSettingsHints(ui, canvas);
  } else {
    const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
    const bool onCheats = cheatsShown_ && std::any_of(cheats_.begin(), cheats_.end(), [&, i = 0](const GameCheat&) mutable { return ui.FocusedId() == ui::HashId("game_cheat", i++); });
    const detail::ButtonHint hints[] = {{render::PromptButton::South, "Select"}, {render::PromptButton::East, onCheats ? "Back" : "Resume"}};
    if (gameMenuBottom_ < f.H - 86.0f) detail::DrawHints(f, theme_, *hintButtons_, kSideBarHintX, f.H - 62.0f, detail::kBarWidth - kSideBarHintX, theme_.barText, hints);
  }
  return action;
}

void LauncherApp::DrawSettingsHints(ui::Context& ui, render::Canvas& canvas) {
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  const bool onPage = settingsScreen_.OnPage(ui);
  const detail::ButtonHint hints[] = {{render::PromptButton::South, onPage ? "Select" : "Open"},
                                      {render::PromptButton::East, "Back"},
                                      {render::PromptButton::LeftShoulder, onPage && settingsScreen_.PageHasTabs() ? "Switch tab" : "Switch page", render::PromptButton::RightShoulder}};
  if (settingsScreen_.WindowOpen()) {
    const Vec2 at = settingsScreen_.WindowHints();
    return (void)detail::DrawHints(f, theme_, *hintButtons_, at.x, at.y, f.W - at.x, Color(1, 1, 1, 0.9f), std::span(hints).first(2));
  }
  if (settingsScreen_.ListBottom() > f.H - 130.0f) return;  // the list needs the room
  detail::DrawHints(f, theme_, *hintButtons_, kSideBarHintX, f.H - 106.0f, detail::kBarWidth - kSideBarHintX, theme_.barText, hints);
}

void LauncherApp::DrawScreenHints(ui::Context& ui, render::Canvas& canvas) {
  // A dialog has its own under it, and the memory cards theirs. While a key or text is asked for, no button does what it says.
  const bool paints = screen_ == Screen::Studio && studio_ && studio_->Sheet();  // whose pen holds the buttons back, too
  if (!hintButtons_ || DialogOpen() || (ui.KeyCapture() && !paints) || screen_ == Screen::MemoryCards) return;
  if (screen_ == Screen::Settings) return DrawSettingsHints(ui, canvas);
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  using render::PromptButton;
  std::vector<detail::ButtonHint> hints;
  if (screen_ == Screen::Main) {
    if (main_.ListBottom() > f.H - 86.0f) return;
    bool onGame = ui.FocusedId() == LauncherScreen::PlayId();
    for (int i = 0; i < static_cast<int>(main_.Entries().size()); ++i) onGame = onGame || ui.FocusedId() == LauncherScreen::RowId(i);
    hints.push_back({PromptButton::South, onGame ? main_.AcceptName() : "Select"});
    detail::DrawHints(f, theme_, *hintButtons_, kSideBarHintX, f.H - 62.0f, detail::kBarWidth - kSideBarHintX, theme_.barText, hints);
    return;
  }
  if (screen_ == Screen::Studio && studio_ && studio_->Posing()) return;
  if (paints) {
    const bool pen = paintScreen_.HoldsPen();
    hints.push_back({PromptButton::South, pen || paintScreen_.OnPicture(ui) ? paintScreen_.PressDoes() : "Select"});
    hints.push_back({PromptButton::East, pen || paintScreen_.PicksColour() ? "Done" : "Back"});
    if (pen) hints.push_back({PromptButton::LeftShoulder, "Zoom", PromptButton::RightShoulder}), hints.push_back({PromptButton::West, "Undo"});
    detail::DrawHints(f, theme_, *hintButtons_, kPageHintX, f.H - 30.0f, f.W * 0.6f, theme_.textPrimary, hints);
    return;
  }
  const bool letters = (screen_ == Screen::Join && join_.KeyboardOpen()) || (screen_ == Screen::Studio && studioScreen_.KeyboardOpen()) || (screen_ == Screen::Creator && creatorScreen_.KeyboardOpen()) || (screen_ == Screen::Server && serverScreen_.KeyboardOpen()) || (screen_ == Screen::Lobby && lobby_.KeyboardOpen());
  if (screen_ == Screen::Outfit && outfits_ && outfits_->OwnScreen() != OutfitSource::Own::None) return;  // the game's own, with its own
  const bool carrying = screen_ == Screen::Workshop && workshop_.Carrying();
  if (!carrying || !workshop_.Dragging()) hints.push_back({PromptButton::South, letters ? "Type" : screen_ == Screen::Workshop ? workshop_.AcceptName(ui) : screen_ == Screen::Studio ? studioScreen_.AcceptName(ui) : "Select"});
  const bool says = letters && screen_ == Screen::Lobby && lobby_.SaysWithKeyboard();
  hints.push_back({PromptButton::East, says ? "Back" : letters ? "Done" : carrying ? "Put back" : "Back"});
  if (says) hints.push_back({PromptButton::Start, "Send"});
  if (letters) hints.push_back({PromptButton::LeftShoulder, "Delete"}), hints.push_back({PromptButton::RightShoulder, "Capitals"});
  if (screen_ == Screen::Leaderboards && leaderboards_.Content().games.size() > 1) hints.push_back({PromptButton::LeftShoulder, "Switch game", PromptButton::RightShoulder});
  if (screen_ == Screen::Leaderboards && leaderboards_.HasBest()) hints.push_back({PromptButton::West, "Your best"});
  if (screen_ == Screen::Server && serverScreen_.HasTabs()) hints.push_back({PromptButton::LeftShoulder, "Switch tab", PromptButton::RightShoulder});
  if (screen_ == Screen::Downloads) hints.push_back({PromptButton::LeftShoulder, "Switch game", PromptButton::RightShoulder});
  if (screen_ == Screen::Workshop && !carrying) hints.push_back({PromptButton::LeftShoulder, "Switch page", PromptButton::RightShoulder});
  if (screen_ == Screen::Workshop && !carrying && workshop_.OnMod(ui)) hints.push_back({PromptButton::West, "Move"});
  if (screen_ == Screen::Lobby && !letters && !lobby_.PickerOpen() && lobby_.CanChat()) hints.push_back({PromptButton::West, "Chat"});
  if (screen_ == Screen::Lobby && lobby_.PickerOpen()) hints.push_back({PromptButton::LeftShoulder, "Switch tab", PromptButton::RightShoulder});
  const float end = detail::DrawHints(f, theme_, *hintButtons_, kPageHintX, f.H - 30.0f, f.W * 0.6f, letters ? Color(1, 1, 1, 0.9f) : theme_.textPrimary, hints);
  if (screen_ != Screen::Lobby || letters || lobby_.PickerOpen()) return;
  if (const std::string why = lobby_.NotKept(); !why.empty()) detail::DrawWarning(f, theme_, end + 12.0f, f.H - 30.0f, f.W - end - 12.0f - kPageHintX, why);
}

GameMenuAction LauncherApp::UpdateGameMenuScreens(ui::Context& ui, render::Canvas& canvas) {
  RefreshStyle(canvas, ui.Time(), false);
  if (gameMenuSettings_) {
    if (focusOnEnter_) {
      ui.SetFocus(settingsScreen_.TabId(settingsScreen_.Page()));
      focusOnEnter_ = false;
    }
    settingsScreen_.SetGames(main_.Entries());
    GiveSettingsMods(true);
    UpdateMods(ui);
    const bool modal = dialog_.kind != DialogKind::None;
    ui.SetInteractionEnabled(!modal);
    const bool leave = settingsScreen_.Update(ui, canvas, settings_);
    ui.SetInteractionEnabled(true);
    const std::string uninstall = settingsScreen_.TakeUninstallRequest();
    const std::string clearImage = settingsScreen_.TakeClearImageRequest();
    TakeSettingsMods();
    if (modal) {
      DrawDialog(ui, canvas);
    } else if (settingsScreen_.TakeModRestart()) {
      gameMenuSettings_ = false;
      SaveIfChanged();
      return GameMenuAction::Restart;
    } else if (leave) {
      gameMenuSettings_ = false;
      ui.SetFocus(ui::HashId("game_menu", 1));  // back on Settings (Row kSettings)
      SaveIfChanged();
    } else if (!clearImage.empty()) {
      OpenMessage("Leave the game first", {"Its kept disc image can be cleared once no game is running."}, SettingsScreen::ClearImageId());
    } else if (!uninstall.empty()) {
      OpenMessage("Leave the game to uninstall", {"A game can't be uninstalled while it is running."},
                  SettingsScreen::UninstallId());
    }
    return GameMenuAction::None;
  }

  const bool asks = dialog_.kind == DialogKind::EndEvent;
  ui.SetInteractionEnabled(!asks);
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  const float s = f.s;
  gameMenuTime_ += ui.DeltaTime();
  // The launcher's side bar, the full height of the picture, over the game as it dims.
  const float t = std::min(gameMenuTime_ / 0.16f, 1.0f);
  const float ease = 1.0f - (1.0f - t) * (1.0f - t);
  const float left = 0.0f;
  const float top = 0.0f;
  const float titleH = 150.0f;

  canvas.FillRect(Rect(0, 0, f.W * s, f.H * s), Color(0, 0, 0, 0.45f * ease));
  canvas.FillRect(f.R(left, 0, detail::kBarWidth, f.H), theme_.menuBar, 0);
  canvas.FillRect(f.R(left + detail::kBarWidth - 1.5f, 0, 1.5f, f.H), theme_.barText.WithAlpha(0.08f));

  const float titlePx = 40 * s;
  const std::string name = detail::FitText(canvas, theme_.fontBold, titlePx, gameMenuName_, (detail::kBarWidth - 2 * 52.0f) * s);
  canvas.DrawTextBaseline(theme_.fontBold, titlePx, Vec2((left + 52) * s, f.CapBaseline(theme_.fontBold, titlePx, (top + 64) * s)),
                          theme_.barText, name);
  const float notePx = 26 * s;
  canvas.DrawTextBaseline(theme_.fontRegular, notePx, Vec2((left + 52) * s, f.CapBaseline(theme_.fontRegular, notePx, (top + 112) * s)),
                          theme_.barTextDim, quitAsked_ ? gameMenuExtras_.quitAsks : gameMenuNote_);

  // Resume, Restart (where there is something to start over), Settings, the game's own, Cheats (when it has any), Quit.
  enum Row { kResume, kSettings, kCheats, kQuit, kRestart, kLast, kExtra };
  std::vector<std::pair<int, const char*>> rows = {{kResume, gameMenuExtras_.resume.c_str()}};
  if (RestartsForMods()) rows.push_back({kRestart, "Restart with mods"});
  else if (gameMenuRestart_) rows.push_back({kRestart, "Restart"});
  rows.push_back({kSettings, "Settings"});
  for (size_t i = 0; i < gameMenuExtras_.rows.size(); ++i) {
    rows.push_back({kExtra + static_cast<int>(i), gameMenuExtras_.rows[i].second.c_str()});
  }
  if (!cheats_.empty()) rows.push_back({kCheats, "Cheats"});
  if (!gameMenuExtras_.last.first.empty()) rows.push_back({kLast, gameMenuExtras_.last.second.c_str()});
  rows.push_back({kQuit, quitAsked_ ? "Press again to quit" : gameMenuExtras_.quit.c_str()});
  gameMenuBottom_ = top + titleH + static_cast<float>(rows.size()) * (detail::kRowHeight + detail::kRowGap);
  int pressed = -1;
  int startsOn = gameMenuExtras_.onSettings ? kSettings : kResume;
  for (size_t i = 0; i < gameMenuExtras_.rows.size(); ++i) {
    if (!gameMenuExtras_.onRow.empty() && gameMenuExtras_.rows[i].first == gameMenuExtras_.onRow) startsOn = kExtra + static_cast<int>(i);
  }
  for (size_t i = 0; i < rows.size(); ++i) {
    const ui::WidgetId id = ui::HashId("game_menu", rows[i].first);
    if (gameMenuFocus_ && rows[i].first == startsOn) {
      ui.SetFocus(id);
      gameMenuFocus_ = false;
    }
    const float y = top + titleH + static_cast<float>(i) * (detail::kRowHeight + detail::kRowGap);
    const bool selected = rows[i].first == kCheats && cheatsShown_;
    if (detail::SideBarRow(f, theme_, id, y, rows[i].second, selected).clicked) pressed = rows[i].first;
  }
  ui.LinkWrap(ui::HashId("game_menu", rows.front().first), ui::NavDirection::Up, ui::HashId("game_menu", rows.back().first));
  ui.LinkWrap(ui::HashId("game_menu", rows.back().first), ui::NavDirection::Down, ui::HashId("game_menu", rows.front().first));

  // The race, beside the bar.
  if (raceInfo_) {
    const float contentLeft = detail::kBarWidth + 68.0f, contentWidth = std::min(f.W - contentLeft - 84.0f, 1200.0f);
    canvas.FillRect(f.R(detail::kBarWidth, 0, f.W - detail::kBarWidth, f.H), theme_.menuPage);
    DrawRaceInfo(canvas, theme_, *raceInfo_, f.R(contentLeft, 60.0f, contentWidth, f.H - 180.0f), s);
    detail::DrawNote(f, theme_, contentLeft, f.H - 60.0f, "To see this while you ride, hold Tab, or press the right stick in and hold it.");
  }

  // The Cheats page, beside the bar as a settings page is.
  bool onCheatPage = false;
  if (cheatsShown_) {
    const float contentLeft = detail::kBarWidth + 68.0f;
    const float contentWidth = std::min(f.W - contentLeft - 84.0f, 1100.0f);
    canvas.FillRect(f.R(detail::kBarWidth, 0, f.W - detail::kBarWidth, f.H), theme_.menuPage);
    const float pageTitlePx = 64 * s;
    canvas.DrawTextBaseline(theme_.fontBold, pageTitlePx, Vec2(contentLeft * s, f.CapBaseline(theme_.fontBold, pageTitlePx, 104 * s)),
                            theme_.textPrimary, "CHEATS");
    // Scrolls as Settings > Games does: the wheel, the bar, or moving the focus, whose row is kept in view.
    const float listTop = 160.0f;
    const float viewH = f.H - listTop - 24.0f;
    const auto idOf = [](size_t i) { return ui::HashId("game_cheat", static_cast<int>(i)); };
    const auto heightOf = [this](size_t i) { return 72.0f + (cheats_[i].note.empty() ? 0.0f : 40.0f); };
    const auto headingOf = [this](size_t i) {  // what the heading above it takes, if it starts a category
      const bool starts = !cheats_[i].category.empty() && (i == 0 || cheats_[i].category != cheats_[i - 1].category);
      return starts ? detail::kHeadingHeight : 0.0f;
    };
    float total = 0.0f;
    for (size_t i = 0; i < cheats_.size(); ++i) total += headingOf(i) + heightOf(i);
    if (cheatsFocus_) {
      ui.SetFocus(idOf(0));
      cheatsFocus_ = false;
      cheatsScroll_ = 0;
    }
    const Rect view = f.R(contentLeft - 8, listTop, contentWidth + 40, viewH);
    if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && view.Contains(in.mousePos)) {
      cheatsScroll_ -= static_cast<int>(std::lround(in.wheel * 72.0f));
    }
    if (const ui::WidgetId focus = ui.FocusedId(); focus != cheatsLastFocus_) {
      cheatsLastFocus_ = focus;
      float from = 0.0f;
      for (size_t i = 0; ui.UsingNav() && i < cheats_.size(); ++i) {
        const float to = from + headingOf(i) + heightOf(i);
        if (idOf(i) == focus) cheatsScroll_ = std::clamp(cheatsScroll_, std::min(static_cast<int>(std::ceil(to - viewH)), static_cast<int>(from)), static_cast<int>(from));
        from = to;
      }
    }
    const int maxScroll = std::max(0, static_cast<int>(std::ceil(total - viewH)));
    cheatsScroll_ = std::clamp(cheatsScroll_, 0, maxScroll);
    ui::ScrollBar(ui, canvas, theme_, ui::HashId("cheats_scroll"), f.R(contentLeft + contentWidth + 18, listTop, 8, viewH - 8), cheatsScroll_,
                  static_cast<int>(viewH), static_cast<int>(viewH) + maxScroll);

    canvas.PushClip(view);
    ui.SetPointerArea(view);
    float y = listTop - static_cast<float>(cheatsScroll_);
    for (size_t i = 0; i < cheats_.size(); ++i) {
      GameCheat& c = cheats_[i];
      const ui::WidgetId id = idOf(i);
      if (const float heading = headingOf(i); heading > 0.0f) {
        detail::DrawHeading(f, theme_, contentLeft, y, contentWidth, c.category);
        y += heading;
      }
      const Rect row = f.R(contentLeft, y, contentWidth, 64.0f);
      if (c.toggle) {
        if (ui::ToggleRow(ui, canvas, theme_, id, row, c.label, c.on)) cheatChanges_.emplace_back(c.key, c.on ? 1 : 0);
      } else if (!c.choices.empty()) {
        if (ui::OptionRow(ui, canvas, theme_, id, row, c.label, c.choice, c.choices)) cheatChanges_.emplace_back(c.key, c.choice);
      } else if (ui::ButtonRow(ui, canvas, theme_, id, row, c.label, "Go")) {
        cheatChanges_.emplace_back(c.key, 1);
      }
      onCheatPage = onCheatPage || ui.FocusedId() == id;
      if (!c.note.empty()) detail::DrawNote(f, theme_, contentLeft + 24.0f, y + 86.0f, c.note);
      y += heightOf(i);
    }
    ui.ClearPointerArea();
    canvas.PopClip();
  }

  ui.SetInteractionEnabled(true);
  if (asks) {
    DrawDialog(ui, canvas);
    if (!std::exchange(endsEvent_, false)) return GameMenuAction::None;
    cheatChanges_.emplace_back(gameMenuExtras_.last.first, 1);
    return GameMenuAction::Resume;
  }

  if (ui.Input().navCancel && pressed < 0) {
    if (onCheatPage) {
      ui.SetFocus(ui::HashId("game_menu", static_cast<int>(kCheats)));  // Back leaves the page first
    } else {
      pressed = kResume;
    }
  }

  if (quitAsked_ && ui.FocusedId() != ui::HashId("game_menu", static_cast<int>(kQuit))) quitAsked_ = false;
  if (pressed == kQuit && !gameMenuExtras_.quitAsks.empty() && !std::exchange(quitAsked_, true)) return GameMenuAction::None;
  if (pressed == kLast && !gameMenuExtras_.lastAsks.empty()) {
    OpenMessage(gameMenuExtras_.lastTitle, {gameMenuExtras_.lastAsks}, ui::HashId("game_menu", static_cast<int>(kLast)));
    dialog_.kind = DialogKind::EndEvent;
    return GameMenuAction::None;
  }
  if (pressed == kLast) {
    cheatChanges_.emplace_back(gameMenuExtras_.last.first, 1);
    return GameMenuAction::Resume;
  }
  if (pressed >= kExtra) {
    cheatChanges_.emplace_back(gameMenuExtras_.rows[static_cast<size_t>(pressed - kExtra)].first, 1);
    return GameMenuAction::Resume;
  }
  switch (pressed) {
    case kResume: return GameMenuAction::Resume;
    case kSettings:
      settingsScreen_.SetGames(main_.Entries());
      if (!gameMenuExtras_.gameId.empty()) {
        settingsScreen_.SetPage(SettingsPage::Games);
        settingsScreen_.SelectGame(gameMenuExtras_.gameId);
        settingsScreen_.ShowPlayed(std::exchange(gameMenuExtras_.playedAs, {}));
        gameMenuExtras_.gameId.clear();  // once: then the page the player left it on
      }
      gameMenuSettings_ = true;
      focusOnEnter_ = true;
      return GameMenuAction::None;
    case kCheats:
      cheatsShown_ = true;
      cheatsFocus_ = true;
      return GameMenuAction::None;
    case kRestart: return GameMenuAction::Restart;
    case kQuit: return GameMenuAction::Quit;
    default: return GameMenuAction::None;
  }
}

// What a run came to, and who rode it.
static std::string GhostName(const LeaderboardRun& r) {
  const bool points = r.type == EventType::Slopestyle || r.type == EventType::MirrorSlopestyle;
  return std::format("{}  \xC2\xB7  {}", points ? PointsText(r.points) : RunTimeText(r.time), r.player.empty() ? r.character : r.player);
}

void LauncherApp::SetLeaderboards(std::vector<LeaderboardRun> runs) {
  std::vector<LobbyGhost> ghosts;
  for (const LeaderboardRun& r : runs) {
    if (!r.ghost.empty()) ghosts.push_back({r.courseId, r.gameId, r.type, GhostName(r), r.ghost, r.shared});
  }
  std::stable_partition(ghosts.begin(), ghosts.end(), [](const LobbyGhost& g) { return !g.shared; });
  lobby_.SetGhosts(std::move(ghosts));
  leaderboards_.SetRuns(std::move(runs));
}

void LauncherApp::OpenDeleteRun(const LeaderboardRun& run, ui::WidgetId returnFocus) {
  OpenMessage("Delete this run?", {GhostName(run), run.ghost.empty() ? "You can't get it back." : "You can't get it back, or its ghost."}, returnFocus);
  if (leaderboards_.SignedIn()) dialog_.lines.push_back("It is taken off the online leaderboard as well.");
  else if (settings_.online.sendRuns == OnlineSettings::kShareOn) dialog_.lines.push_back("If it was uploaded, it stays online. Sign in to delete it there too.");
  dialog_.kind = DialogKind::DeleteRun;
  deleteRun_ = run;
}

void LauncherApp::OnGhostExported(const std::string& path) {
  if (path.empty()) OpenMessage("The ghost can't be saved", {"The file couldn't be written."}, dialogReturnFocus_);
  else OpenMessage("Ghost saved", {"Send this file to whoever wants to race it:", path}, dialogReturnFocus_);
}

void LauncherApp::OnRunValidated(bool holds, std::vector<std::string> lines, bool unknown) {
  OpenMessage(holds ? "This run is valid" : unknown ? "This run can't be checked" : "This run isn't valid", std::move(lines), leaderboards_.LastRunId());
}

void LauncherApp::OnGhostFetched(const std::string& file, const std::string& problem) {
  leaderboards_.SetFetching({});
  LeaderboardScreen::Asked asked = std::exchange(fetching_, {});
  if (screen_ != Screen::Leaderboards || asked.what == LeaderboardScreen::Ask::None) return;  // the player went on
  if (file.empty()) return OnRunUnavailable(problem);
  asked.run.ghost = file;
  fetched_ = std::move(asked);
}

void LauncherApp::OnRunUnavailable(const std::string& reason) {
  if (screen_ == Screen::Replays) return OpenMessage("This replay can't be watched", {reason}, ReplayScreen::WatchId());
  OpenMessage("This run can't be ridden", {reason}, leaderboards_.LastRunId());
}

void LauncherApp::OnGhostAdded(const LeaderboardRun* run, const std::string& error) {
  if (!run) return OpenMessage("Can't add this ghost", {"This file is of no use: " + error + "."});
  const LobbyContent content = Content();
  std::string map, game;
  for (const LobbyGame& g : content.games) {
    if (g.id == run->gameId) game = g.name;
    for (const LobbyMap& m : g.maps) {
      if (m.contentId == run->courseId) map = m.name;
    }
  }
  const bool points = run->type == EventType::Slopestyle || run->type == EventType::MirrorSlopestyle;
  const std::string what = std::format("{} by {}", points ? PointsText(run->points) + " points" : RunTimeText(run->time), run->player.empty() ? run->character : run->player);
  if (map.empty() || game.empty()) return OpenMessage("Ghost added", {what, "Its game isn't installed here, so it can't be raced yet."});
  if (screen_ == Screen::Leaderboards) {
    leaderboards_.Show(LeaderboardScreen::Whose::All);
    leaderboards_.ShowRider({});
    leaderboards_.OpenAt(run->courseId, run->type, run->gameId);
  }
  OpenMessage("Ghost added", {what, std::format("{}, {}, played as {}", map, EventTypeName(run->type), game), "It is on the leaderboards."});
}

// The first few of them, and how many more there are.
static std::string NameList(const std::vector<std::string>& names) {
  constexpr size_t kMost = 2;  // what fits on a line
  std::string out;
  for (size_t i = 0; i < std::min(names.size(), kMost); ++i) out += (i == 0 ? "" : ", ") + names[i];
  return names.size() > kMost ? out + std::format(" and {} more", names.size() - kMost) : out;
}

void LauncherApp::FillLobby() {
  lobby_.SetLastCharacter(settings_.online.character);
  lobby_.SetLastEvent(settings_.online.last);
  lobby_.SetRoom({.most = settings_.online.roomPlayers, .open = true, .listed = settings_.online.roomPublic, .toFinish = settings_.online.roomFinish, .nextGame = settings_.online.roomNextGame, .nextMap = settings_.online.roomNextMap, .chat = settings_.online.roomChat, .name = settings_.online.roomName});
  lobby_.SetContent(Content());
}

void LauncherApp::OpenOnline() {
  FillLobby();
  screen_ = Screen::Online;
  focusOnEnter_ = true;
}

void LauncherApp::LeaveParty() {
  CloseOutfits();
  if (boardsOverLobby_) CloseLeaderboards();
  party_ = {};
  if (lobbyOnServer_) OpenOnlinePlay();
  else screen_ = Screen::Join, focusOnEnter_ = true;
}

bool LauncherApp::AsksSignIn() const {
  return server_.state != ServerView::State::NotOpen && server_.account.state == ServerAccount::State::Guest && !server_.account.kept;
}

void LauncherApp::OpenSendRuns(ui::WidgetId returnTo) {
  dialog_ = {};
  dialog_.kind = DialogKind::SendRuns;
  dialog_.title = "Send your best runs to the leaderboards?";
  dialog_.lines = {"The server gets your best runs with rider, outfit and result, and", "what you pressed, to check them. Others see them with your name.",
                   "In a party, how the others rode and their outfits go along, without names.", "This includes the best runs you have already.", "You can change it in Settings > Games > SSX Online."};
  dialogReturnFocus_ = returnTo;
  focusDialog_ = true;
}

void LauncherApp::EnterOnline() {
  OpenOnline();
  askSignIn_ = !askedSignIn_;
}

void LauncherApp::LeaveOnlineWithoutGames() {
  askSignIn_ = false;
  CloseOutfits();
  if (party_.state != PartyView::State::None) leaveParty_ = true;
  screen_ = Screen::Main;
  focusOnEnter_ = false;
  for (const GameEntry& e : main_.Entries()) {
    if (e.kind != EntryKind::Game || (e.state != InstallState::Copying && e.state != InstallState::Unpacking)) continue;
    OpenMessage("No games installed yet", {std::format("{} is still being installed.", e.name), "SSX Online can be opened once that is done."});
    return;
  }
  // OK leaves the player on the Install button of a game that can be.
  for (const GameEntry& e : main_.Entries()) {
    if (e.kind != EntryKind::Game || !installer_ || !installer_->ImporterFor(e.id)) continue;
    SelectGame(e.id);
    break;
  }
  OpenMessage("No games installed", {"SSX Online plays with the games you have installed.", "Pick one from the list and choose Install, with its disc or a disc image (.iso or .bin)."});
}

void LauncherApp::OpenSingleEvent() {
  lobby_.Reset();
  FillLobby();
  screen_ = Screen::Lobby;
  focusOnEnter_ = true;
}

void LauncherApp::SetEventLists(std::vector<GameEventLists> lists) {
  eventLists_ = std::move(lists);
  FillLobby();
}

// ---------------------------------------------------------------------------
// Install flow
// ---------------------------------------------------------------------------
void LauncherApp::SelectGame(const std::string& gameId) {
  const auto& entries = main_.Entries();
  for (size_t i = 0; i < entries.size(); ++i) {
    if (entries[i].id == gameId) main_.Select(static_cast<int>(i));
  }
}

void LauncherApp::ShowWait(std::string title, std::string line) {
  if (dialog_.kind != DialogKind::Wait) {
    dialog_ = {};
    dialogReturnFocus_ = ui::kNoWidget;
    dialog_.kind = DialogKind::Wait;
    waitCancelled_ = false;
    focusDialog_ = true;
  }
  dialog_.title = std::move(title);
  dialog_.lines = {std::move(line)};
}

void LauncherApp::OpenUpdate() {
  dialog_ = {};
  dialogReturnFocus_ = ui::kNoWidget;
  dialog_.kind = DialogKind::Update;
  dialog_.title = std::format("SSX Universe {} is out", updateOffer_->version);
  dialog_.lines.push_back(std::format("You have {}.  {}", updateOffer_->running, updateOffer_->about));
  if (!updateOffer_->rebuilds.empty()) {
    std::string names;
    for (const std::string& name : updateOffer_->rebuilds) names += (names.empty() ? "" : ", ") + name;
    dialog_.lines.push_back(std::format("Made ready again afterwards, which can take minutes: {}", names));
  }
  dialog_.notes = std::move(updateOffer_->notes);
  updateOffer_.reset();
  focusDialog_ = true;
}

void LauncherApp::EndWait() {
  waitCancelled_ = false;
  if (dialog_.kind == DialogKind::Wait) CloseDialog();
}

void LauncherApp::OpenMessage(std::string title, std::vector<std::string> lines, ui::WidgetId returnFocus, std::string copy) {
  dialog_ = {};
  dialog_.copy = std::move(copy);
  dialogReturnFocus_ = returnFocus;
  dialog_.kind = DialogKind::Message;
  dialog_.title = std::move(title);
  dialog_.lines = std::move(lines);
  focusDialog_ = true;
}

void LauncherApp::Ask(std::string key, std::string title, std::vector<std::string> lines, std::string yes, std::string no, ui::WidgetId returnFocus, bool yesFirst) {
  OpenMessage(std::move(title), std::move(lines), returnFocus);
  dialog_.kind = DialogKind::Question;
  dialog_.key = std::move(key), dialog_.yes = std::move(yes), dialog_.no = std::move(no);
  dialog_.yesFirst = yesFirst;
}

void LauncherApp::OpenConfirm(const install::IdentifyResult& identify, const std::string& sourcePath, bool sourceIsDevice,
                              const std::string& sourceName) {
  dialog_ = {};
  dialogReturnFocus_ = ui::kNoWidget;
  dialog_.kind = DialogKind::ConfirmInstall;
  dialog_.gameId = identify.importer->GameId();
  dialog_.identify = identify;
  dialog_.sourcePath = sourcePath;
  dialog_.sourceIsDevice = sourceIsDevice;
  dialog_.sourceName = sourceName;
  dialog_.title = std::format("Install {}", identify.importer->GameName());
  dialog_.lines.push_back(std::format("{}  ({})", identify.version->label, identify.disc.bootSerial));
  dialog_.lines.push_back(std::format("From: {}  \xC2\xB7  {}", sourceName, Gigabytes(identify.disc.imageSize)));
  dialog_.lines.push_back(std::format("Installs to: {}", installer_->LibraryRoot()));
  dialog_.lines.push_back(std::format("Needs about {} free. A copy of the disc is kept so the game", Gigabytes(identify.disc.imageSize * 2)));
  dialog_.lines.push_back("can be rebuilt later without it. Your original is only read.");
  if (installer_->IsInstalled(dialog_.gameId)) dialog_.lines.push_back("Already installed: this replaces the current install.");
  SelectGame(dialog_.gameId);
  focusDialog_ = true;
}

void LauncherApp::OpenConfirmUninstall(const std::string& gameId) {
  const GameEntry* e = nullptr;
  for (const GameEntry& g : main_.Entries()) {
    if (g.id == gameId) e = &g;
  }
  if (!installer_ || !e || !installer_->IsInstalled(gameId)) return;
  if (installer_->Busy()) {
    OpenMessage("An install is running", {"Wait for it to finish, then try again."}, SettingsScreen::UninstallId());
    return;
  }
  dialog_ = {};
  dialogReturnFocus_ = SettingsScreen::UninstallId();
  dialog_.kind = DialogKind::ConfirmUninstall;
  dialog_.gameId = gameId;
  dialog_.title = std::format("Uninstall {}?", e->name);
  if (!e->versionLabel.empty()) dialog_.lines.push_back(e->versionLabel);
  dialog_.lines.push_back("Deletes the game from the library, including the copy of the disc image kept");
  dialog_.lines.push_back("for rebuilds. Your original disc or ISO is not touched; you can install again from it.");
  dialog_.lines.push_back(std::format("Location: {}", platform::JoinPath(installer_->LibraryRoot(), gameId)));
  focusDialog_ = true;
}

void LauncherApp::OpenConfirmClearImage(const std::string& gameId) {
  const auto& entries = main_.Entries();
  const auto e = std::find_if(entries.begin(), entries.end(), [&](const GameEntry& g) { return g.id == gameId; });
  if (!installer_ || e == entries.end() || e->keptImageBytes == 0) return;
  if (installer_->Busy()) {
    OpenMessage("An install is running", {"Wait for it to finish, then try again."}, SettingsScreen::ClearImageId());
    return;
  }
  dialog_ = {};
  dialogReturnFocus_ = SettingsScreen::ClearImageId();
  dialog_.kind = DialogKind::ConfirmClearImage;
  dialog_.gameId = gameId;
  dialog_.title = std::format("Clear {}'s kept disc image?", e->name);
  dialog_.lines = {std::format("Frees {:.1f} GB. The game stays installed and plays as before.", static_cast<double>(e->keptImageBytes) / 1e9),
                   "If a later version has to unpack it again, you'll need your own disc or image.", "Those are never touched."};
  focusDialog_ = true;
}

void LauncherApp::OpenExtras() {
  dialog_ = {};
  dialogReturnFocus_ = ui::kNoWidget;
  dialog_.kind = DialogKind::Extras;
  dialog_.title = "Install Extras";
  dialog_.lines = {"From an image of your own disc, or a texture pack you downloaded."};
  for (const install::GameImporter* game : installer_ ? installer_->Importers() : std::vector<const install::GameImporter*>{}) {
    for (const install::ExtraDisc& e : game->Extras()) {
      if (!e.ready) continue;  // listed once it can be installed
      dialog_.extras.push_back({game->GameId(), game->GameName(), e.console ? std::format("{} version: {}", install::ConsoleName(*e.console), e.adds) : e.adds, e.mod, e.brings});
    }
  }
  LookAtMods();  // for which of them are installed
  focusDialog_ = true;
}

void LauncherApp::OpenExtraInfo(int row) {
  const Dialog::Extra e = dialog_.extras[static_cast<size_t>(row)];
  const int scroll = dialog_.scroll;
  OpenMessage(e.game, {e.what}, dialogReturnFocus_);
  dialog_.kind = DialogKind::ExtraInfo;
  dialog_.extra = row;
  dialog_.extrasScroll = scroll;
  for (const std::string& line : e.brings) dialog_.notes += (dialog_.notes.empty() ? "- " : "\n- ") + line;
}

void LauncherApp::OnExtrasDisc(const install::ConsoleDisc& disc, const std::string& path) {
  log::Info("Install Extras: {} disc {}, \"{}\"", install::ConsoleName(disc.console), disc.id, disc.title);
  for (const install::GameImporter* game : installer_ ? installer_->Importers() : std::vector<const install::GameImporter*>{}) {
    for (const install::ExtraDisc& e : game->Extras()) {
      if (!modLibrary_ || !e.ready || e.console != disc.console || std::find(e.discs.begin(), e.discs.end(), disc.id) == e.discs.end()) continue;
      if (!installer_->InstalledVersion(game->GameId())) return OpenMessage(std::format("{} isn't installed", game->GameName()), {"Install it from its PS2 disc first: this is added to it."});
      if (modLibrary_->Busy()) return;
      if (dialog_.kind != DialogKind::Extras) OpenExtras();  // which shows how far it is
      extraAsked_ = path;
      return modLibrary_->Add(path, false);
    }
  }
  OpenMessage("Extras can't be installed yet", {std::format("{} disc: {}{}", install::ConsoleName(disc.console), disc.title.empty() ? "no name on it" : disc.title, disc.id.empty() ? "" : std::format("  ({})", disc.id)),
                                                "It can be read, but installing from it comes in a later version.", std::format("File: {}", platform::FileName(path))});
}

void LauncherApp::CloseDialog() {
  dialog_ = {};
  // dialogReturnFocus_ is read right after closing, then cleared on the next open.
  focusDialog_ = false;
}

void LauncherApp::OnInstallPressed(int entryIndex) {
  const GameEntry& e = main_.Entries()[static_cast<size_t>(entryIndex)];
  if (!installer_ || !installer_->ImporterFor(e.id)) {
    OpenMessage(std::format("{} can't be installed yet", e.name),
                {"Only SSX 3 (PlayStation 2, NTSC-U) can be installed so far.", "The other games follow as their support is built."});
    return;
  }
  if (installer_->BusyGameId() == e.id) {
    dialog_ = {};
    dialog_.kind = DialogKind::CancelInstall;
    dialog_.gameId = e.id;
    dialog_.title = std::format("Stop installing {}?", e.name);
    dialog_.lines = {"The partly copied files are removed. Your original disc or image is not touched."};
    focusDialog_ = true;
    return;
  }
  if (installer_->Busy()) {
    OpenMessage("Another install is running", {"Wait for it to finish, then try again."});
    return;
  }
  dialog_ = {};
  dialog_.kind = DialogKind::AddGame;
  dialog_.gameId = e.id;
  dialog_.title = std::format("Install {}", e.name);
  dialog_.lines = {std::format("Choose your {} disc image (.iso or .bin), drag it onto this window,", e.name), "or put the disc in your disc drive."};
  focusDialog_ = true;
}

void LauncherApp::OnOnlineModeChosen(OnlineMode mode) {
  if (mode == OnlineMode::SingleEvent) {
    OpenSingleEvent();
    return;
  }
  if (mode == OnlineMode::DirectConnect) {
    OpenDirectConnect();
    return;
  }
  if (mode == OnlineMode::OnlinePlay) {
    OpenOnlinePlay();
    // Guests need a name for the others to see.
    if (AsksSignIn() && server_.guests && settings_.online.username.empty()) serverScreen_.AskGuestName(), focusOnEnter_ = false;
    return;
  }
  if (mode == OnlineMode::Leaderboards) {
    OpenLeaderboards();
    return;
  }
  if (mode == OnlineMode::Replays) {
    replays_.Open();
    screen_ = Screen::Replays;
    return;
  }
  OpenMessage(std::format("{} is coming", OnlineModeName(mode)),
              {OnlineModeDescription(mode), "It needs the hosted game code, which isn't ready yet."}, OnlineScreen::ModeId(mode));
}

void LauncherApp::OpenDirectConnect() {
  joinFromServer_ = screen_ == Screen::Server;
  screen_ = Screen::Join;
  focusOnEnter_ = true;
}

void LauncherApp::OpenOnlinePlay() {
  serverScreen_.Open();
  serverScreen_.SetRoomName(settings_.online.roomName);
  screen_ = Screen::Server;
  focusOnEnter_ = true;
}

void LauncherApp::OnServerChoice(ui::Context& ui, const ServerResult& choice) {
  switch (choice.action) {
    case ServerAction::None:
    case ServerAction::Refresh: return;  // what is listed comes in every frame
    case ServerAction::OpenSignIn:
    case ServerAction::OpenDiscord: return;  // the app's, see UpdateScreens
    case ServerAction::SetGuestName:
      settings_.online.username = choice.name;
      SaveIfChanged();
      return;
    case ServerAction::Back:
      screen_ = Screen::Online;
      ui.SetFocus(OnlineScreen::ModeId(OnlineMode::OnlinePlay));
      return;
    case ServerAction::DirectConnect:
      OpenDirectConnect();
      return;
    case ServerAction::SignOutEverywhere:
    case ServerAction::DeleteAccount: {
      const bool gone = choice.action == ServerAction::DeleteAccount;
      dialog_ = {};
      dialog_.kind = gone ? DialogKind::DeleteAccount : DialogKind::SignOutEverywhere;
      dialog_.title = gone ? "Delete your account?" : "Sign out everywhere?";
      if (gone) dialog_.lines = {"The server forgets your name, your profile and your online runs,", "for good. What is on this computer stays."};
      else dialog_.lines = {"Every computer and phone you signed in on has to sign in again,", "this one as well."};
      dialogReturnFocus_ = ui.FocusedId();
      focusDialog_ = true;
      return;
    }
    case ServerAction::SignIn:
      if (!server_.preview) break;
      server_.account = {.state = ServerAccount::State::SigningIn, .link = "https://example.com/"};
      previewSignIn_ = 0.0f;
      return;
    case ServerAction::CancelSignIn:
    case ServerAction::SignOut:
      if (!server_.preview) break;
      server_.account = {};
      return;
    case ServerAction::SetName:
      if (!server_.preview) break;
      server_.account.name = choice.name;
      return;
    case ServerAction::SetProfile:
      if (!server_.preview) break;
      server_.account.rider = choice.rider, server_.account.board = choice.board, server_.account.shown = choice.shown;
      return;
    case ServerAction::GetData:
    case ServerAction::QuickMatch:
    case ServerAction::CreateParty:
    case ServerAction::JoinCode:
    case ServerAction::JoinDirect:
    case ServerAction::DropDirect:
    case ServerAction::JoinParty: break;
  }
  // The app gets these once there is a server to ask.
  if (!server_.preview && server_.state != ServerView::State::NotOpen) {
    const bool there = server_.state == ServerView::State::Online || server_.state == ServerView::State::Ready;
    return OpenMessage(there ? "No parties on the server yet" : "The official server can't be reached", {there ? "It only has accounts so far." : "Try again later.", "Until then, play together with Direct Connect."}, ui.FocusedId());
  }
  OpenMessage("The official server isn't open yet", {"This will work once it is.", "Until then, play together with Direct Connect."}, ui.FocusedId());
}

void LauncherApp::OpenMemoryCards() {
  memoryCards_.Open(saveSource_ ? saveSource_() : std::vector<SaveShelf>{});
  screen_ = Screen::MemoryCards;
}

void LauncherApp::OpenWorkshop(WorkshopPage page) {
  LookAtMods();
  workshopFromSettings_ = false;
  workshop_.Open(settings_.lastGame, page);
  screen_ = Screen::Workshop;
}

void LauncherApp::GiveSettingsMods(bool inGame) {
  if (modLibrary_ && !modsLookedAt_) LookAtMods();
  const bool way = !inGame && (settingsFrom_ == Screen::Main || settingsFrom_ == Screen::Workshop);  // not from amid something else, such as a lobby
  settingsScreen_.SetMods(modLibrary_ ? &workshop_.Mods() : nullptr, way);
  const bool online = modsUsed_.first == kOnlineMods;
  if (!inGame || !RestartsForMods()) settingsScreen_.SetModRestart({}, {});
  else settingsScreen_.SetModRestart(modsUsed_.first, online ? "The race has to load again to show what you changed here. It starts over." : "The game has to start again to use what you changed here. What you haven't saved in it is lost.");
}

std::vector<std::string> LauncherApp::ModsOn(const std::string& gameId) const {
  std::vector<std::string> on;
  const auto choices = settings_.mods.find(gameId);
  for (const ModChoice& c : choices == settings_.mods.end() ? std::vector<ModChoice>{} : choices->second) {
    if (c.enabled) on.push_back(c.id);
  }
  return on;
}

bool LauncherApp::ModsChanged() const { return !modsUsed_.first.empty() && ModsOn(modsUsed_.first) != modsUsed_.second; }

void LauncherApp::TakeSettingsMods() {
  if (const auto asked = settingsScreen_.TakeModSwitch()) SwitchMod(asked->gameId, asked->id, asked->on);
}

void LauncherApp::LookAtMods() {
  modsLookedAt_ = true;
  if (installer_) installer_->Update(main_.MutableEntries());  // at the start it comes before any Update
  workshop_.SetContent(Content());
  if (modLibrary_) {
    std::map<std::string, std::string> installs;
    for (const LobbyGame& g : workshop_.Content().games) {
      const install::Manifest* const installed = installer_ && !installer_->Working(g.id) ? installer_->InstalledVersion(g.id) : nullptr;
      if (installed) installs[g.id] = install::InstallPaths::For(installer_->LibraryRoot(), g.id, installed->versionId).files;
    }
    modLibrary_->SetInstalls(std::move(installs));
    modLibrary_->Refresh();
  }
}

void LauncherApp::ListMods() {
  std::vector<WorkshopMod> mods = foundMods_;
  for (WorkshopMod& m : mods) {
    const install::Manifest* const installed = installer_ ? installer_->InstalledVersion(m.gameId) : nullptr;
    if (m.fault.empty() && installed && !m.gameVersions.empty() && std::find(m.gameVersions.begin(), m.gameVersions.end(), installed->versionId) == m.gameVersions.end())
      m.fault = "It was made for another version of the game than the one you have installed.";
  }
  std::vector<std::string> games;
  for (const WorkshopMod& m : mods) {
    if (std::find(games.begin(), games.end(), m.gameId) == games.end()) games.push_back(m.gameId);
  }
  for (const std::string& game : games) {
    const auto it = settings_.mods.find(game);
    ArrangeMods(mods, game, it == settings_.mods.end() ? std::vector<ModChoice>{} : it->second);
  }
  // SSX Online's list is of those in the others that change nothing but what is seen.
  std::vector<WorkshopMod> online;
  for (const WorkshopMod& m : mods) {
    const auto& shown = workshop_.Content().games;
    const auto game = std::find_if(shown.begin(), shown.end(), [&](const LobbyGame& g) { return g.id == m.gameId; });
    if (!m.onlyLooks || !m.fault.empty() || game == shown.end()) continue;
    WorkshopMod& copy = online.emplace_back(m);
    copy.listedFrom = m.gameId, copy.listedFromName = game->name, copy.gameId = kOnlineMods;
  }
  const auto chosen = settings_.mods.find(kOnlineMods);
  ArrangeMods(online, kOnlineMods, chosen == settings_.mods.end() ? std::vector<ModChoice>{} : chosen->second);
  std::move(online.begin(), online.end(), std::back_inserter(mods));
  workshop_.SetMods(std::move(mods));
}

void LauncherApp::SwitchMod(const std::string& gameId, const std::string& id, bool on) {
  std::vector<ModChoice> choices = ChoicesOf(workshop_.Mods(), gameId);
  const auto it = std::find_if(choices.begin(), choices.end(), [&](const ModChoice& c) { return c.id == id; });
  if (it == choices.end()) return;
  it->enabled = on;
  settings_.mods[gameId] = std::move(choices);
  SaveIfChanged();
  ListMods();
}

void LauncherApp::UpdateMods(ui::Context& ui) {
  if (!modLibrary_) return;
  if (screen_ == Screen::Workshop && ui.Time() - modsLooked_ > 2.0) {  // zips put into the folder or taken out meanwhile
    modsLooked_ = ui.Time();
    modLibrary_->Refresh();
  }
  using What = ModLibrary::Done::What;
  std::vector<ModLibrary::Done> done = std::exchange(modsWaiting_, {});
  for (ModLibrary::Done& d : modLibrary_->Take()) done.push_back(std::move(d));
  for (ModLibrary::Done& d : done) {
    const bool overExtras = dialog_.kind == DialogKind::Extras;
    const ui::WidgetId back = overExtras ? ui::kNoWidget : ui.FocusedId();
    const bool downloaded = std::find(downloaded_.begin(), downloaded_.end(), d.path) != downloaded_.end();
    if (DialogOpen() && !overExtras && d.what != What::Listed && d.what != What::Added && d.what != What::Removed) {
      modsWaiting_.push_back(std::move(d));
      continue;
    }
    const std::string version = d.mod.version.empty() ? std::string("another version") : "version " + d.mod.version;
    // One that was there before and was deleted is new again: to the top with it.
    if (d.what == What::Added && BaseOrder(d.mod) < 2 && std::none_of(foundMods_.begin(), foundMods_.end(), [&](const WorkshopMod& m) { return m.gameId == d.mod.gameId && m.id == d.mod.id; })) {
      for (const std::string& list : {d.mod.gameId, std::string(kOnlineMods)}) {
        if (const auto it = settings_.mods.find(list); it != settings_.mods.end()) std::erase_if(it->second, [&](const ModChoice& c) { return c.id == d.mod.id; });
      }
      SaveIfChanged();
    }
    if (d.what == What::Listed) {
      foundMods_ = std::move(d.mods);
      modsNew_ = true;
    } else if (d.what == What::Added && downloaded) {  // whatever the player is at by now, they stay there
      std::erase(downloaded_, d.path);
      modDownloads_->Forget(d.path);
      const auto& games = workshop_.Content().games;
      const bool installed = std::any_of(games.begin(), games.end(), [&](const LobbyGame& g) { return g.id == d.mod.gameId; });
      Note("Downloaded " + d.mod.name, installed ? "It's in the Mod List" : "It's in the Mod List once its game is installed", platform::NowSeconds());
      modLibrary_->Refresh();
    } else if (d.what == What::Added && !extraAsked_.empty() && d.path == extraAsked_) {
      extraAsked_.clear();
      extraAdded_ = {d.mod.gameId, d.mod.id};
      Note("Installed " + d.mod.name, "It's on, at the top of the Mod List", platform::NowSeconds());
      modLibrary_->Refresh();
    } else if (d.what == What::Added) {
      modAdded_ = {d.mod.gameId, d.mod.id};
      modLibrary_->Refresh();
    } else if (d.what == What::Exists) {
      dialog_ = {};
      dialogReturnFocus_ = screen_ == Screen::Creator ? CharacterCreatorScreen::PaintId(creatorScreen_.Piece()) : back;
      dialog_.kind = DialogKind::ReplaceMod;
      dialog_.title = std::format("Replace {}?", d.mod.name);
      dialog_.lines = {std::format("You have {}. This is {}.", d.had.empty() ? std::string("it already") : "version " + d.had, version), "It keeps its place in the list, and stays on or off."};
      dialog_.sourcePath = d.path;
      focusDialog_ = true;
    } else if (d.what == What::Refused) {
      OpenMessage("This mod can't be added", {d.why, std::format("File: {}", platform::FileName(d.path))}, back);
      if (downloaded) std::erase(downloaded_, d.path), modDownloads_->Forget(d.path);
    } else if (d.what == What::Removed) {
      modLibrary_->Refresh();
    } else {
      OpenMessage("The mod can't be removed", {d.why, std::format("File: {}", d.mod.file)}, back);
    }
  }
  if (modsNew_ && !newOutfit_.second.empty() && newOutfit_ == modAdded_) {  // after the others, so that it wins
    const auto made = std::find_if(foundMods_.begin(), foundMods_.end(), [&](const WorkshopMod& m) { return m.gameId == newOutfit_.first && m.id == newOutfit_.second; });
    for (const std::string& list : {newOutfit_.first, std::string(kOnlineMods)}) {
      if (list == kOnlineMods && (made == foundMods_.end() || !made->onlyLooks)) continue;
      std::vector<ModChoice>& choices = settings_.mods[list];
      const auto had = std::find_if(choices.begin(), choices.end(), [&](const ModChoice& c) { return c.id == newOutfit_.second; });
      if (had == choices.end()) choices.push_back({newOutfit_.second, true});
      else had->enabled = true;  // one that got another piece
    }
    if (std::exchange(paintsPiece_, false)) painted_ = newOutfit_.second, ui.SetFocus(CharacterCreatorScreen::PaintId(creatorScreen_.Piece())), Note("Painted", "It's on them, and in the Mod List", platform::NowSeconds());
    newOutfit_ = {};
    SaveIfChanged();
  }
  // One that is being dragged isn't taken out of the player's hand, nor the focus from a message.
  if (modsNew_ && !workshop_.Carrying() && (!DialogOpen() || dialog_.kind == DialogKind::Extras)) {
    modsNew_ = false;
    ListMods();
    if (const auto there = std::find_if(foundMods_.begin(), foundMods_.end(), [&](const WorkshopMod& m) { return m.gameId == extraAdded_.first && m.id == extraAdded_.second; }); there != foundMods_.end()) {
      SwitchMod(extraAdded_.first, extraAdded_.second, true);
      extraAdded_ = {};
    }
    if (const auto [game, id] = std::exchange(modAdded_, {}); !id.empty()) {
      const auto& games = workshop_.Content().games;
      if (std::none_of(games.begin(), games.end(), [&](const LobbyGame& g) { return g.id == game; })) {
        OpenMessage("Mod added", {"Its game isn't installed here, so it will be in the list once that is."}, ui.FocusedId());
      } else if (screen_ == Screen::Workshop) {
        const auto added = std::find_if(foundMods_.begin(), foundMods_.end(), [&](const WorkshopMod& m) { return m.gameId == game && m.id == id; });
        const bool online = workshop_.GameId() == kOnlineMods && workshop_.Page() == WorkshopPage::Mods;
        const bool fits = added != foundMods_.end() && added->onlyLooks;
        if (online && !fits) Note("Added to its game's list", "It changes more than looks", platform::NowSeconds());
        workshop_.Show(online && fits ? kOnlineMods : game, id);
      }
    }
  }
  const int far = static_cast<int>(modLibrary_->Converted() * 100.0f);
  workshop_.SetNote(!modLibrary_->Busy() ? "" : far > 0 ? std::format("Adding the mod... {}%", far) : "Adding the mod...");
}

void LauncherApp::OpenModDownloads() {
  if (!modDownloads_ || !modLibrary_) return OpenMessage("Download mods", {"It isn't there in this run."}, WorkshopScreen::DownloadId());
  std::vector<std::pair<std::string, std::string>> games;
  for (const GameEntry& e : main_.Entries()) {
    if (e.kind == EntryKind::Game) games.emplace_back(e.id, e.name);
  }
  modDownload_.Open(workshop_.Content(), std::move(games), workshop_.GameId());
  modDownloads_->AskForList();
  screen_ = Screen::Downloads;
}

void LauncherApp::UpdateModDownloads(ui::Context& ui) {
  if (!modDownloads_ || !modLibrary_) return;
  modDownloads_->Update();
  if (DialogOpen()) return;  // what came meanwhile waits for it
  for (const ModDownloads::Done& d : modDownloads_->Take()) {
    if (d.path.empty()) {
      OpenMessage("The mod couldn't be downloaded", {d.mod.name + ":", d.why}, ui.FocusedId());
      continue;
    }
    downloaded_.push_back(d.path);
    modLibrary_->Add(d.path, d.same);  // one of another program only shows which mod it is once it is converted, and may ask
  }
}

void LauncherApp::OnModDownloadAsked(ui::Context& ui, const ModDownloadScreen::Asked& asked) {
  using What = ModDownloadScreen::Asked::What;
  switch (asked.what) {
    case What::None: return;
    case What::Refresh:
      modDownloads_->Pictures().Clear();  // one that couldn't be reached may be now
      return modDownloads_->AskForList();
    case What::Download: return modDownloads_->Get(asked.mod);
    case What::Cancel: return modDownloads_->Cancel(asked.mod);
    case What::Show:
      screen_ = Screen::Workshop;
      workshop_.Show(asked.mod.gameId, asked.mod.id);
      ui.AddCue(ui::Cue::Accept);
      return;
  }
}

void LauncherApp::OnWorkshopAsked(const WorkshopScreen::Asked& asked) {
  using Ask = WorkshopScreen::Ask;
  if (asked.what == Ask::Download) {
    OpenModDownloads();
  } else if (asked.what == Ask::Import && modLibrary_) {
    browseForMods_ = true;
  } else if (asked.what == Ask::Changed && modLibrary_) {
    settings_.mods[asked.gameId] = ChoicesOf(workshop_.Mods(), asked.gameId);
    SaveIfChanged();
  } else if (asked.what == Ask::Remove && modLibrary_ && !asked.file.empty()) {
    modLibrary_->Remove(asked.gameId, asked.file);
  } else if (asked.what == Ask::MakeCharacter) {
    make_ = asked.id;
  } else if (asked.what == Ask::RemoveCharacter) {
    removeCharacter_ = asked.id;
  } else if (asked.what == Ask::Dress) {
    dress_ = asked.id;
    for (const LobbyGame& g : workshop_.Content().games) {
      for (const LobbyCharacter& c : g.characters) {
        if (c.contentId == dress_) dressName_ = c.name;
      }
      for (const LobbyBoard& b : g.boards) {
        if (b.contentId == dress_) dressName_ = b.name;
      }
    }
  } else if (asked.what == Ask::OpenFolder && modLibrary_ && !workshop_.GameId().empty()) {
    const bool online = workshop_.GameId() == kOnlineMods;  // whose mods are in the games' folders
    const std::string own = modLibrary_->FolderOf(workshop_.GameId()), all = online ? own.substr(0, own.find_last_of("/\\")) : own, folder = asked.file.empty() ? all : platform::JoinPath(all, asked.file);
    if (!platform::CreateDirectories(folder) || !platform::CanOpenFolders() || !platform::OpenFolder(folder)) OpenMessage("The mods folder", {"Put mods for this game in here:", folder}, dialogReturnFocus_);
  }
}

void LauncherApp::OpenLeaderboards() {
  boardsOverLobby_ = screen_ == Screen::Lobby;
  leaderboards_.SetContent(Content());
  leaderboards_.Show(LeaderboardScreen::Whose::All);
  if (boardsOverLobby_) leaderboards_.OpenAt(lobby_.MapContentId(), lobby_.Settings().type, lobby_.CurrentGame() ? lobby_.CurrentGame()->id : std::string());
  else leaderboards_.Open();
  screen_ = Screen::Leaderboards;
}

void LauncherApp::NoteEvent() {
  settings_.online.last = lobby_.ThisEvent();
  if (const RoomSettings& room = lobby_.Room(); lobby_.Kind() == LobbyKind::Online) {
    if (!lobbyOnServer_) settings_.online.roomPlayers = room.most, settings_.online.roomPublic = room.listed;  // those are chosen anew there
    settings_.online.roomFinish = room.toFinish, settings_.online.roomNextGame = room.nextGame, settings_.online.roomNextMap = room.nextMap, settings_.online.roomChat = room.chat, settings_.online.roomName = room.name;
  }
  if (const std::string id = lobby_.CharacterContentId(0); !id.empty()) settings_.online.character = id, lobby_.SetLastCharacter(id);
  SaveIfChanged();
}

void LauncherApp::OnRunAsked(const LeaderboardScreen::Asked& asked, AppResult& result) {
  using Ask = LeaderboardScreen::Ask;
  const LeaderboardRun& run = asked.run;
  if (asked.what == Ask::Remove && !run.shared) return OpenDeleteRun(run, leaderboards_.LastRunId());
  if (run.ghost.empty()) {
    if (run.onServer.empty()) return;
    fetching_ = asked;
    leaderboards_.SetFetching(run.onServer);
    result.action = AppAction::FetchGhost;
    result.run = run;
    return;
  }
  if (asked.what == Ask::Race) {  // the lobby, with all of it set for that but the rider, whom the player chooses
    const bool open = boardsOverLobby_;
    CloseLeaderboards();
    if (!open) OpenSingleEvent();
    lobby_.PickGame(run.gameId);
    lobby_.SetEventType(run.type);
    lobby_.PickMap(run.courseId);
    lobby_.PickGhost(run.ghost);
    settings_.online.ghost = true;
    SaveIfChanged();
    focusOnEnter_ = false;
    focusStart_ = true;
    return;
  }
  result.action = asked.what == Ask::Watch ? AppAction::WatchRun : asked.what == Ask::Validate ? AppAction::ValidateRun : asked.what == Ask::Export ? AppAction::ExportGhost : AppAction::RemoveGhost;
  result.ghost = run.ghost;
  if (asked.what != Ask::Export) return;
  std::string map = run.courseId;
  for (const LobbyGame& g : leaderboards_.Content().games) {
    for (const LobbyMap& m : g.maps) {
      if (m.contentId == run.courseId) map = m.name;
    }
  }
  result.name = std::format("{} {} {}", map, run.character, run.type == EventType::Slopestyle || run.type == EventType::MirrorSlopestyle ? std::to_string(run.points) : RunTimeText(run.time));
  if (!settings_.online.username.empty()) result.name += " " + settings_.online.username;
}

void LauncherApp::CloseLeaderboards() {
  const Screen under = boardsOverLobby_ ? Screen::Lobby : Screen::Online;
  if (screen_ == Screen::Leaderboards) screen_ = under;
  if (settingsFrom_ == Screen::Leaderboards) settingsFrom_ = under;
  boardsOverLobby_ = false;
}

std::vector<ui::InputSource> LauncherApp::ClaimedSources() const {
  if (Under() != Screen::Lobby && Under() != Screen::Outfit) return {};
  std::vector<ui::InputSource> guests = lobby_.GuestSources();
  if (Under() == Screen::Outfit && outfitSeat_ > 0) std::erase(guests, lobby_.Seat(outfitSeat_).source);
  if (Under() == Screen::Lobby && lobby_.PickerSeat() > 0) std::erase(guests, lobby_.Seat(lobby_.PickerSeat()).source);
  return guests;
}

void LauncherApp::OpenOutfits(OutfitSource& outfits, int seat) {
  if (screen_ != Screen::Lobby) return;
  outfitSeat_ = seat;
  outfits_ = &outfits;
  outfit_.Open();
  screen_ = Screen::Outfit;
}

void LauncherApp::CloseOutfits() {
  if (screen_ == Screen::Clothes) screen_ = clothesOver_;
  if (settingsFrom_ == Screen::Clothes) settingsFrom_ = clothesOver_;
  if (screen_ == Screen::Outfit) screen_ = Screen::Lobby;
  if (settingsFrom_ == Screen::Outfit) settingsFrom_ = Screen::Lobby;
  outfits_ = nullptr;
}

void LauncherApp::OpenClothes(OutfitSource& clothes) {
  if (screen_ != Screen::Studio && screen_ != Screen::Creator) return;
  clothesOver_ = screen_;
  outfits_ = &clothes;
  outfit_.Open();
  screen_ = Screen::Clothes;
}

void LauncherApp::OpenStudio(StudioSource& studio) {
  if (screen_ != Screen::Workshop && screen_ != Screen::Creator) return;
  studioOver_ = screen_;
  studio_ = &studio;
  studioScreen_.Open();
  screen_ = Screen::Studio;
}

void LauncherApp::CloseStudio(ui::Context* ui) {
  if (settingsFrom_ == Screen::Studio) settingsFrom_ = studioOver_;
  if (screen_ == Screen::Studio) screen_ = studioOver_;
  studio_ = nullptr;
  painting_ = false;
  picture_.reset();
  if (ui) ui->SetFocus(studioOver_ == Screen::Creator ? CharacterCreatorScreen::PaintId(creatorScreen_.Piece()) : workshop_.FocusItem());
}

void LauncherApp::OpenCreator(CreatorSource& creator) {
  if (screen_ != Screen::Workshop) return;
  creator_ = &creator;
  creatorScreen_.Open();
  screen_ = Screen::Creator;
}

void LauncherApp::CloseCreator(ui::Context* ui) {
  if (settingsFrom_ == Screen::Creator) settingsFrom_ = Screen::Workshop;
  if (screen_ == Screen::Creator) screen_ = Screen::Workshop;
  creator_ = nullptr;
  if (ui) ui->SetFocus(workshop_.FocusItem());
}

void LauncherApp::SaveCharacterAsked(AppResult& result) {
  if (creator_->CharacterName().find_first_not_of(' ') == std::string::npos) return OpenMessage("They have no name yet", {"Give them one, so you can find them in SSX Online."}, CharacterCreatorScreen::NameId());
  result.action = AppAction::SaveCharacter;
}

void LauncherApp::OnCharacterSaved(const std::string& characterId) {
  if (characterId.empty()) return OpenMessage("They couldn't be saved", {creator_ && !creator_->Doing().empty() ? creator_->Doing() : std::string("Is there room on the disk?")}, CharacterCreatorScreen::SaveId());
  if (creator_) Note("Character saved", creator_->CharacterName(), platform::NowSeconds());
  CloseCreator(nullptr);
  workshop_.ShowCharacter(characterId);
}

void LauncherApp::SetMadeCharacters(std::vector<LobbyCharacter> made) {
  made_ = std::move(made);
  if (Under() == Screen::Workshop || Under() == Screen::Creator) workshop_.SetContent(Content());
}

LobbyContent LauncherApp::Content() const {
  LobbyContent content = BuildLobbyContent(main_.Entries(), eventLists_);
  if (!content.games.empty()) content.customCharacters = made_;
  return content;
}

void LauncherApp::FinalizeAsked(AppResult& result) {
  if (studio_->OutfitName().find_first_not_of(' ') == std::string::npos) return OpenMessage(std::format("Your {} has no name yet", studio_->Thing()), {"Give it one, so that you know it in the Mod List."}, OutfitStudioScreen::NameId());
  if (studio_->NeedsPiece()) return OpenMessage("There is nothing to paint yet", {"Choose a piece of clothing first."}, OutfitStudioScreen::ClothesId());
  if (studio_->Textures().empty()) return;  // still being read
  if (!studio_->Changed())
    return OpenMessage("Nothing has changed yet", {"Press a texture to paint it, or to open your own picture for it."}, OutfitStudioScreen::RowId(0));
  result.action = AppAction::FinalizeOutfit;
}

void LauncherApp::OnPaintAsked(PaintScreen::Ask asked, AppResult& result) {
  using Ask = PaintScreen::Ask;
  const PaintSheet* const sheet = studio_->Sheet();
  if (asked == Ask::OpenImage) result.action = AppAction::BrowseForPicture, studioAsked_ = studio_->SheetRow();
  else if (asked == Ask::ExportImage) result.action = AppAction::ExportSheet;
  else if (asked == Ask::SaveImage) SavePainted();
  else if (asked == Ask::Leave && sheet && sheet->Changed()) {
    OpenMessage("Save what you painted?", {"It isn't saved yet."}, PaintScreen::PictureId());
    dialog_.kind = DialogKind::LeavePaint;
  } else if (asked == Ask::Leave) LeavePaint(false);
}

bool LauncherApp::SavePainted() {
  if (!studio_->SaveSheet()) return OpenMessage("The picture couldn't be saved", {"Is there room on the disk?"}, PaintScreen::SaveId()), false;
  Note("Image saved", studio_->SheetName(), platform::NowSeconds());
  return true;
}

void LauncherApp::LeavePaint(bool save) {
  if (!studio_) return;
  if (save && !SavePainted()) return;
  studio_->CloseSheet();
}

void LauncherApp::OnPictureRefused(int row, std::vector<std::string> why) {
  OpenMessage("This picture can't be used", std::move(why), studio_ && studio_->Sheet() ? PaintScreen::OpenId() : row == OutfitStudioScreen::kIconRow ? OutfitStudioScreen::PickIconId() : OutfitStudioScreen::RowId(row));
}

void LauncherApp::OnNoStudio(const std::string& reason) { OpenMessage(workshop_.Page() == WorkshopPage::Boards ? "Board Studio" : workshop_.Page() == WorkshopPage::Characters ? "Character Creator" : "Outfit Studio", {reason}, screen_ == Screen::Creator ? CharacterCreatorScreen::PaintId(creatorScreen_.Piece()) : workshop_.FocusItem()); }

void LauncherApp::OnOutfitMade(const std::string& path, const std::string& gameId, const std::string& id, bool replace) {
  if (path.empty() || !modLibrary_) return OpenMessage(std::format("The {} couldn't be saved", studio_ ? studio_->Thing() : "mod"), {"Is there room on the disk?"}, OutfitStudioScreen::FinalizeId());
  CloseStudio(nullptr);
  paintsPiece_ = studioOver_ == Screen::Creator;
  if (!paintsPiece_) workshop_.Open(gameId, WorkshopPage::Mods);
  newOutfit_ = {gameId, id};
  modLibrary_->Add(path, replace);
}

void LauncherApp::OnNoOutfits(const std::string& reason) {
  OpenMessage("Outfits unavailable", {reason}, EventLobbyScreen::ItemId(EventLobbyScreen::Item::Outfits));
}

void LauncherApp::OnPartyClosed(const std::string& title, const std::string& reason) {
  party_ = {};
  CloseOutfits();
  if (boardsOverLobby_) CloseLeaderboards();
  if (screen_ == Screen::Lobby && lobbyOnServer_) OpenOnlinePlay();
  if (screen_ == Screen::Lobby) screen_ = Screen::Join;
  if (screen_ == Screen::Settings) {  // open over the party's lobby, which they no longer lead back to
    if (settingsFrom_ == Screen::Lobby) settingsFrom_ = lobbyOnServer_ ? Screen::Server : Screen::Join;
    if (settingsFrom_ == Screen::Join) settingsFocus_ = JoinScreen::JoinId();
    OpenMessage(title, {reason}, settingsScreen_.TabId(settingsScreen_.Page()));
    return;
  }
  OpenMessage(title, {reason}, screen_ == Screen::Join ? JoinScreen::JoinId() : ui::kNoWidget);
}

void LauncherApp::OnEventEnded() {
  if (LobbyOpen()) {  // a party's race can begin while its player is in the settings, the outfits or the leaderboards
    CloseOutfits();
    if (boardsOverLobby_) CloseLeaderboards();
    screen_ = Screen::Lobby;
  }
  focusStart_ = true;
}

void LauncherApp::OnEventFailed(const std::string& reason) {
  OpenMessage("The event couldn't start", {reason}, EventLobbyScreen::StartId());
}

// SSX Online's list takes what changes looks alone; any other list takes whatever mod there is, for its own game's. Packs for PCSX2
// have nothing else: what is converted from one is looked at again in ListMods.
void LauncherApp::AddMod(const std::string& path) {
  if (screen_ == Screen::Workshop && workshop_.Page() == WorkshopPage::Mods && workshop_.GameId() == kOnlineMods) {
    if (const WorkshopMod m = ReadMod(path); m.fault.empty() && !m.onlyLooks) return OpenMessage("SSX Online only takes textures, outfits and boards", {"This mod changes more than that, so it can only be added to its game's own list.", std::format("File: {}", platform::FileName(path))},
                       WorkshopScreen::ImportId());
  }
  extraAsked_.clear();
  modLibrary_->Add(path, false);
}

void LauncherApp::OnFileChosen(const std::string& path) {
  if (path.empty()) return;  // cancelled
  if (screen_ == Screen::Studio) return void(picture_ = {studioAsked_, path});
  if (screen_ == Screen::Workshop && modLibrary_) {
    // A folder can't be picked there, but the file with its mod's details can.
    const std::string name = Lower(platform::FileName(path));
    const bool details = name == "mod.json" || name == "modinfo.json";
    if (details || name.ends_with(".zip") || name.ends_with(".7z")) AddMod(details ? path.substr(0, path.find_last_of("/\\")) : path);
    else OpenMessage("This isn't a mod", {"Mods are .zip files, or folders with a mod.json or ModInfo.json. Texture packs for PCSX2 can be .7z files too.", std::format("File: {}", platform::FileName(path))}, WorkshopScreen::ImportId());
    return;
  }
  OnFileDropped(path);
}

void LauncherApp::OnFilePickerUnavailable() {
  if (screen_ == Screen::Studio) return OpenMessage("Can't open a file picker here", {"Drop a PNG onto this window instead."}, studio_ && studio_->Sheet() ? PaintScreen::OpenId() : studioAsked_ == OutfitStudioScreen::kIconRow ? OutfitStudioScreen::PickIconId() : OutfitStudioScreen::RowId(studioAsked_));
  if (screen_ == Screen::Workshop) return OpenMessage("Can't open a file picker here", {"Drop the mod's zip or folder onto this window instead,", "or put its zip in the Mods folder."}, WorkshopScreen::ImportId());
  if (dialog_.kind == DialogKind::Extras) return OpenMessage("Can't open a file picker here", {"Open Install Extras and drag the disc image or texture pack onto this window instead."});
  OpenMessage("Can't open a file picker here", {"Drag the disc image (.iso or .bin) onto this window instead,", "or put the disc in your disc drive."});
}

void LauncherApp::OnFileDropped(const std::string& path) {
  if (dialog_.kind == DialogKind::Extras) {
    if (const auto disc = install::ReadConsoleDisc(path)) return OnExtrasDisc(*disc, path);
    if (modLibrary_ && (Lower(path).ends_with(".7z") || Lower(path).ends_with(".zip") || (platform::IsDirectory(path) && IsPackFolder(path)))) {
      extraAsked_ = path;
      return modLibrary_->Add(path, false);
    }
    return OpenMessage("There are no extras in this file", {"It isn't an image of an Xbox or GameCube disc, nor a texture pack.", "Compressed images have to be turned into an .iso first.", std::format("File: {}", platform::FileName(path))});
  }
  if (screen_ == Screen::Studio) {
    if (!DialogOpen()) picture_ = {studioScreen_.PictureRow(), path};
    return;
  }
  if (modLibrary_ && (Lower(path).ends_with(".zip") || Lower(path).ends_with(".7z") || (platform::IsDirectory(path) && (IsPackFolder(path) || platform::PathExists(platform::JoinPath(path, "mod.json")) || platform::PathExists(platform::JoinPath(path, "ModInfo.json")))))) {
    if ((screen_ != Screen::Main && screen_ != Screen::Workshop) || DialogOpen()) return;
    if (screen_ == Screen::Main) OpenWorkshop();
    AddMod(path);
    return;
  }
  if (!installer_ || screen_ != Screen::Main) return;
  if (installer_->Busy()) {
    OpenMessage("Another install is running", {"Wait for it to finish, then drop the file again."});
    return;
  }
  const install::IdentifyResult r = installer_->IdentifyFile(path);
  if (r.status != install::IdentifyStatus::Supported) {
    if (const auto disc = install::ReadConsoleDisc(path)) return OnExtrasDisc(*disc, path);
    OpenMessage("This file can't be installed", {r.message, std::format("File: {}", platform::FileName(path))});
    return;
  }
  OpenConfirm(r, path, false, platform::FileName(path));
}

// ---------------------------------------------------------------------------
// Frame
// ---------------------------------------------------------------------------
AppResult LauncherApp::Update(ui::Context& ui, render::Canvas& canvas) {
  if (dialog_.kind == DialogKind::EndEvent) CloseDialog();  // the event ended while it was asked
  const Screen screen = screen_;
  const DialogKind dialog = dialog_.kind;
  if (const ui::InputSource by = ui.Input().navSource; by != ui::kNoInputSource && Under() != Screen::Lobby && Under() != Screen::Outfit) {
    const std::vector<ui::InputSource> guests = lobby_.GuestSources();  // of a lobby that was open before
    if (std::find(guests.begin(), guests.end(), by) == guests.end()) lobby_.SetHost(by);
  }
  const AppResult result = UpdateScreens(ui, canvas);
  DrawScreenHints(ui, canvas);
  if (ui.Input().navCancel && (screen_ != screen || dialog_.kind != dialog)) ui.AddCue(ui::Cue::Back);
  return result;
}

AppResult LauncherApp::UpdateScreens(ui::Context& ui, render::Canvas& canvas) {
  AppResult result;

  if (installer_) installer_->Update(main_.MutableEntries());
  RefreshStyle(canvas, ui.Time(), true);
  if (std::exchange(forgetModPictures_, false)) canvas.ForgetImageFiles(WorkshopScreen::kPictures);  // now that none is in the frame
  if (modDownloads_) ModDownloadScreen::ForgetPictures(canvas, modDownloads_->Pictures());
  UpdateModDownloads(ui);
  UpdateMods(ui);
  if (installer_) {
    if ((screen_ == Screen::Online || screen_ == Screen::Join) && !lobby_.CurrentGame()) FillLobby();  // opened before the installs were known
    if (auto f = installer_->TakeFinished(); f && !f->ok && (f->uninstall || screen_ != Screen::Settings)) {
      const GameEntry* e = nullptr;
      for (const GameEntry& g : main_.Entries()) {
        if (g.id == f->gameId) e = &g;
      }
      const std::string name = e ? e->name : f->gameId;
      if (f->uninstall) OpenMessage(std::format("{} could not be fully uninstalled", name), {f->message}, SettingsScreen::GameTabId(f->gameId));
      else if (f->cancelled) OpenMessage(std::format("{} install stopped", name), {"Nothing was installed. Your original is untouched."});
      else OpenMessage(std::format("{} install failed", name), {f->message});
    }
    for (const std::string& name : installer_->TakeWithoutImage()) {
      Note(name + " can be updated", "Install it again from your disc or image. Until then it stays as it was.", platform::NowSeconds());
    }
    // Offer a supported disc as soon as it is inserted, unless something else is going on.
    if (dialog_.kind == DialogKind::None && screen_ == Screen::Main && !installer_->Busy()) {
      if (auto disc = installer_->TakeInsertedDisc(); disc && !installer_->IsInstalled(disc->identify.importer->GameId())) {
        OpenConfirm(disc->identify, disc->devicePath, true, std::format("disc in {}", disc->root));
      }
    }
  }

  if (!server_.asksDirect) answeredDirect_ = false;
  if (server_.asksDirect && !answeredDirect_ && settings_.online.joinDirect) {
    askServer_ = ServerResult{.action = ServerAction::JoinDirect}, answeredDirect_ = true;
  } else if (server_.asksDirect && !answeredDirect_ && dialog_.kind == DialogKind::None && InServer()) {
    dialog_ = {};
    dialog_.kind = DialogKind::JoinDirect;
    dialog_.title = "Join this room directly?";
    dialog_.lines = {"It runs on a player's own computer, not on the server.", "Whoever runs it will see your internet address, and you theirs.", "If you join, you won't be asked again. You can change that in Settings > Games > SSX Online."};
    dialogReturnFocus_ = ui.FocusedId();
    focusDialog_ = true;
  }
  if (updateOffer_ && dialog_.kind == DialogKind::None && screen_ == Screen::Main && !(installer_ && installer_->Busy())) OpenUpdate();
  // Also for one opened before the installs were known, and one whose game was uninstalled in the settings.
  if (dialog_.kind == DialogKind::None && screen_ != Screen::Main && screen_ != Screen::Settings && screen_ != Screen::MemoryCards && screen_ != Screen::Workshop && screen_ != Screen::Downloads && screen_ != Screen::Studio && screen_ != Screen::Creator && screen_ != Screen::Clothes) {
    const auto& entries = main_.Entries();
    if (std::none_of(entries.begin(), entries.end(), [](const GameEntry& e) { return e.kind == EntryKind::Game && e.state == InstallState::Installed; })) LeaveOnlineWithoutGames();
  }

  if (screen_ == Screen::MemoryCards) {
    switch (memoryCards_.Update(ui, canvas)) {
      case MemoryCardScreen::Result::Changed:
        if (saveSource_) memoryCards_.SetShelves(saveSource_());
        break;
      case MemoryCardScreen::Result::Leave:
        screen_ = Screen::Main;
        ui.SetFocus(ui::HashId("memory_cards"));
        break;
      case MemoryCardScreen::Result::None: break;
    }
    return result;
  }
  if (screen_ == Screen::Settings) {
    if (focusOnEnter_) {
      ui.SetFocus(settingsScreen_.TabId(settingsScreen_.Page()));
      focusOnEnter_ = false;
    }
    settingsScreen_.SetGames(main_.Entries());  // install states can change while settings are open
    GiveSettingsMods(false);
    const bool modal = dialog_.kind != DialogKind::None;
    ui.SetInteractionEnabled(!modal);
    const bool leave = settingsScreen_.Update(ui, canvas, settings_);
    ui.SetInteractionEnabled(true);
    const std::string uninstall = settingsScreen_.TakeUninstallRequest();
    const std::string clearImage = settingsScreen_.TakeClearImageRequest();
    TakeSettingsMods();
    const bool toWorkshop = settingsScreen_.TakeWorkshopRequest();
    if (modal) {
      DrawDialog(ui, canvas);
    } else if (leave) {
      LeaveSettings(ui);
    } else if (toWorkshop) {
      SaveIfChanged();
      const bool from = settingsFrom_ == Screen::Workshop;  // back to where it was there
      if (from) LeaveSettings(ui);
      else OpenWorkshop(), workshopFromSettings_ = true;
    } else if (!clearImage.empty()) {
      OpenConfirmClearImage(clearImage);
    } else if (!uninstall.empty()) {
      OpenConfirmUninstall(uninstall);
    }
  } else {
    const bool modal = dialog_.kind != DialogKind::None;
    ui.SetInteractionEnabled(!modal);
    LauncherResult r;
    OnlineResult online;
    LobbyResult lobby;
    JoinAction join = JoinAction::None;
    ServerResult server;
    if ((screen_ == Screen::Join || screen_ == Screen::Server) && party_.state == PartyView::State::Open) {
      lobby_.Reset(LobbyKind::Online);
      FillLobby();
      lobbyOnServer_ = party_.server;
      if (party_.server && party_.host) {
        RoomSettings room = lobby_.Room();
        room.listed = serverRoom_.first, room.most = serverRoom_.second;
        lobby_.SetRoom(room);
      }
      screen_ = Screen::Lobby;
      focusOnEnter_ = true;
    }
    if (screen_ != Screen::Lobby) lobby_.StopTyping(ui);
    if (focusStart_ && screen_ == Screen::Lobby && !modal) ui.SetFocus(lobby_.Watchable() ? EventLobbyScreen::WatchId() : EventLobbyScreen::StartId());
    focusStart_ = false;
    if (screen_ == Screen::Main) {
      r = main_.Update(ui, canvas);
    } else if (screen_ == Screen::Lobby) {
      if (focusOnEnter_) {
        ui.SetFocus(EventLobbyScreen::ItemId(lobby_.FirstItem()));
        focusOnEnter_ = false;
      }
      // Games can finish installing or be uninstalled while the lobby is open.
      LobbyContent content = Content();
      const auto ids = [](const LobbyContent& c) {
        std::vector<std::string> v;
        for (const LobbyGame& g : c.games) v.push_back(g.id);
        return v;
      };
      if (ids(content) != ids(lobby_.Content())) lobby_.SetContent(std::move(content));
      if (lobby_.Kind() == LobbyKind::Online) lobby_.SetParty(party_);
      if (party_.askSharing && !shareAnswer_ && lobby_.Kind() == LobbyKind::Online && !modal) {
        dialog_ = {};
        dialog_.kind = DialogKind::ShareOutfits;
        dialog_.title = "Share modded outfits and boards?";
        dialog_.lines = {party_.sharesThere ? "Somebody here has an outfit or a board from a mod. Players who share get each other's" : "Somebody here has an outfit or a board from a mod. Players who share send each other",
                         party_.sharesThere ? "pictures through the server, until they leave. Nobody has checked what is in them, so" : "the pictures, straight from their machines. Nobody has checked what is in them, so",
                         party_.sharesThere ? "one may show anything. You can report it under Room settings." : "only do this with people you trust.",
                         "Otherwise, those you don't have are shown as the rider's own."};
        dialogReturnFocus_ = ui.FocusedId();
        focusDialog_ = true;
      }
      if (askSendRuns_ && !modal && lobby_.Kind() == LobbyKind::SingleEvent) {
        askSendRuns_ = false;
        OpenSendRuns(ui.FocusedId());
      }
      lobby_.SetRaceGhost(settings_.online.ghost);
      lobby = lobby_.Update(ui, canvas, settings_.online);
      if (settings_.online.ghost != lobby_.RaceGhost()) {
        settings_.online.ghost = lobby_.RaceGhost();
        SaveIfChanged();
      }
      if (settings_.online.character != lobby_.LastCharacter()) {
        settings_.online.character = lobby_.LastCharacter();
        SaveIfChanged();
      }
    } else if (screen_ == Screen::Outfit) {
      if (lobby_.Kind() == LobbyKind::Online) lobby_.SetParty(party_);  // the event can change meanwhile
      const bool left = outfitSeat_ > 0 && !lobby_.Seat(outfitSeat_).taken;  // their controller is gone
      if (!outfit_.Update(ui, canvas, *outfits_) || left) {
        CloseOutfits();
        ui.SetFocus(EventLobbyScreen::ItemId(EventLobbyScreen::Item::Outfits));
        SaveIfChanged();
        ui.SetInteractionEnabled(true);
        return result;
      }
    } else if (screen_ == Screen::Workshop) {
      LobbyContent content = Content();  // games can finish installing meanwhile
      const auto same = [](const LobbyGame& a, const LobbyGame& b) { return a.id == b.id; };
      if (const auto& had = workshop_.Content().games; !std::equal(content.games.begin(), content.games.end(), had.begin(), had.end(), same)) workshop_.SetContent(std::move(content));
      const bool stays = workshop_.Update(ui, canvas);
      OnWorkshopAsked(workshop_.TakeAsked());
      if (!dress_.empty()) result.action = AppAction::OpenStudio, result.characterId = std::exchange(dress_, {}), result.name = dressName_;
      if (make_) result.action = AppAction::MakeCharacter, result.characterId = *std::exchange(make_, std::nullopt);
      if (!removeCharacter_.empty()) result.action = AppAction::RemoveCharacter, result.characterId = std::exchange(removeCharacter_, {});
      if (!stays && std::exchange(workshopFromSettings_, false)) {
        screen_ = Screen::Settings;
        ui.SetFocus(SettingsScreen::WorkshopId());
        forgetModPictures_ = true;
      } else if (!stays) {
        screen_ = Screen::Main;
        ui.SetFocus(LauncherScreen::RowId(main_.Selected()));
        forgetModPictures_ = true;
      }
    } else if (screen_ == Screen::Downloads) {
      const bool stays = modDownload_.Update(ui, canvas, *modDownloads_, foundMods_);
      OnModDownloadAsked(ui, modDownload_.TakeAsked());
      if (!stays) {
        screen_ = Screen::Workshop;
        ui.SetFocus(WorkshopScreen::DownloadId());
      }
      if (screen_ != Screen::Downloads) modDownloads_->Pictures().Clear();
    } else if (screen_ == Screen::Clothes) {
      if (!outfit_.Update(ui, canvas, *outfits_) || outfits_->Chosen()) {
        const bool chosen = outfits_->Chosen();
        CloseOutfits();
        if (screen_ == Screen::Creator) return ui.SetFocus(CharacterCreatorScreen::DressId(creatorScreen_.Piece())), ui.SetInteractionEnabled(true), result;
        if (chosen) studioScreen_.Open();
        ui.SetFocus(OutfitStudioScreen::ClothesId());
      }
    } else if (screen_ == Screen::Creator) {
      using Ask = CharacterCreatorScreen::Ask;
      const CharacterCreatorScreen::Asked asked = creatorScreen_.Update(ui, canvas, *creator_, Content());
      if (asked.what == Ask::Dress) result.action = AppAction::DressPiece, result.row = asked.piece;
      else if (asked.what == Ask::Paint) result.action = AppAction::PaintPiece, result.row = asked.piece;
      else if (asked.what == Ask::Save || std::exchange(saveCharacter_, false)) SaveCharacterAsked(result);
      else if (asked.what == Ask::Leave && creator_->Changed()) {
        OpenMessage("Save this character?", {"What you changed isn't saved yet."}, CharacterCreatorScreen::NameId());
        dialog_.kind = DialogKind::LeaveCreator;
      } else if (asked.what == Ask::Leave) {
        CloseCreator(&ui);
      }
    } else if (screen_ == Screen::Studio) {
      using Ask = OutfitStudioScreen::Ask;
      const bool paints = studio_->Sheet() != nullptr;
      if (paints && !painting_) paintScreen_.Open();
      if (!paints && painting_) ui.SetFocus(OutfitStudioScreen::RowId(studioScreen_.Row()));
      painting_ = paints;
      if (paints) OnPaintAsked(paintScreen_.Update(ui, canvas, *studio_), result);
      const OutfitStudioScreen::Asked asked = paints ? OutfitStudioScreen::Asked{} : studioScreen_.Update(ui, canvas, *studio_);
      if (asked.what == Ask::Leave) CloseStudio(&ui);
      else if (asked.what == Ask::Choose) result.action = AppAction::PaintTexture, result.row = asked.row;
      else if (asked.what == Ask::Export) result.action = AppAction::ExportTexture, result.row = asked.row;
      else if (asked.what == Ask::Reset) result.action = AppAction::ResetTexture, result.row = asked.row;
      else if (asked.what == Ask::PickIcon) result.action = AppAction::BrowseForPicture, studioAsked_ = OutfitStudioScreen::kIconRow;
      else if (asked.what == Ask::Clothes) result.action = AppAction::ChooseClothes;
      else if (asked.what == Ask::Finalize) FinalizeAsked(result);
    } else if (screen_ == Screen::Leaderboards) {
      if (boardsOverLobby_ && lobby_.Kind() == LobbyKind::Online) lobby_.SetParty(party_);  // the event can change meanwhile
      const LobbyContent content = Content();  // games can be installed or uninstalled meanwhile
      const auto same = [](const LobbyGame& a, const LobbyGame& b) { return a.id == b.id; };
      if (!std::equal(content.games.begin(), content.games.end(), leaderboards_.Content().games.begin(), leaderboards_.Content().games.end(), same)) leaderboards_.SetContent(content);
      leaderboards_.SetCanRace(!boardsOverLobby_ || lobby_.Kind() == LobbyKind::SingleEvent);
      const bool stays = leaderboards_.Update(ui, canvas);
      LeaderboardScreen::Asked asked = leaderboards_.TakeAsked();
      if (asked.what == LeaderboardScreen::Ask::None) asked = std::exchange(fetched_, {});
      if (asked.what != LeaderboardScreen::Ask::None) OnRunAsked(asked, result);
      if (!stays) {
        const bool lobbyUnder = boardsOverLobby_;
        CloseLeaderboards();
        ui.SetFocus(lobbyUnder ? EventLobbyScreen::ItemId(EventLobbyScreen::Item::Leaderboard) : OnlineScreen::ModeId(OnlineMode::Leaderboards));
        ui.SetInteractionEnabled(true);
        return result;
      }
    } else if (screen_ == Screen::Replays) {
      const bool stays = replays_.Update(ui, canvas, Content());
      using Ask = ReplayScreen::Ask;
      if (const ReplayScreen::Asked asked = replays_.TakeAsked(); asked.what != Ask::None) {
        result.action = asked.what == Ask::Watch ? AppAction::WatchReplay : asked.what == Ask::Keep ? AppAction::KeepReplay : AppAction::RemoveReplay;
        result.ghost = asked.replay.file;
      }
      if (!stays) {
        screen_ = Screen::Online;
        ui.SetFocus(OnlineScreen::ModeId(OnlineMode::Replays));
        ui.SetInteractionEnabled(true);
        return result;
      }
    } else if (screen_ == Screen::Join) {
      if (focusOnEnter_) {
        ui.SetFocus(settings_.online.username.empty() ? JoinScreen::UsernameId() : JoinScreen::HostId());
        focusOnEnter_ = false;
      }
      join = join_.Update(ui, canvas, settings_.online, party_, rooms_, Content());
    } else if (screen_ == Screen::Server) {
      if (focusOnEnter_) {
        const bool signedIn = server_.account.state == ServerAccount::State::SignedIn;
        const bool there = server_.state == ServerView::State::Online || server_.state == ServerView::State::Ready;
        ui.SetFocus(!there || (signedIn && !server_.hasParties) ? ServerScreen::DirectId() : signedIn ? ServerScreen::QuickMatchId() : ServerScreen::SignInId());
        focusOnEnter_ = false;
      }
      // The preview signs its player in after a while, as if they had approved it.
      if (server_.preview && server_.account.state == ServerAccount::State::SigningIn && !modal && (previewSignIn_ += ui.DeltaTime()) > 12.0f) {
        server_.account = {.state = ServerAccount::State::SignedIn, .name = "PreviewPlayer", .since = "December 2026"};
      }
      // Once they are signed in, before they play: then it is settled for the first best run already.
      if (server_.account.state == ServerAccount::State::SignedIn && !server_.account.busy && !server_.preview && !modal && settings_.online.sendRuns == OnlineSettings::kShareAsk) {
        OpenSendRuns(server_.hasParties ? ServerScreen::QuickMatchId() : ServerScreen::DirectId());
      }
      server = serverScreen_.Update(ui, canvas, server_, Content(), settings_.online.username);
    } else {
      if (focusOnEnter_) {
        ui.SetFocus(OnlineScreen::ModeId(OnlineMode::OnlinePlay));  // the top option
        focusOnEnter_ = false;
      }
      // Before anything is played, so that the best runs can go to the leaderboards from the first one on.
      if (askSignIn_ && !modal) {
        askSignIn_ = false;
        if (AsksSignIn()) {
          askedSignIn_ = true;
          dialog_ = {};
          dialog_.kind = DialogKind::SignInOrNot;
          dialog_.title = "Sign in to SSX Online?";
          dialog_.lines = {"With an account your best runs can go on the online leaderboards,", "and you can find parties to join.", "You sign in with Discord, in your browser.",
                           server_.guests ? "Offline you can still play, and join a friend by code or Direct Connect." : "Offline you can still play, and join a friend with Direct Connect."};
          dialogReturnFocus_ = ui.FocusedId();
          focusDialog_ = true;
        }
      }
      online = online_.Update(ui, canvas);
    }
    ui.SetInteractionEnabled(true);

    if (modal) {
      DrawDialog(ui, canvas);
    } else if (screen_ == Screen::Main) {
      switch (r.action) {
        case LauncherAction::OpenSettings: OpenSettings(settingsScreen_.Page()); break;
        case LauncherAction::OpenDiscord: result.action = AppAction::OpenDiscord; break;
        case LauncherAction::OpenMemoryCards: OpenMemoryCards(); break;
        case LauncherAction::CheckForUpdate: result.action = AppAction::CheckForUpdate; break;
        case LauncherAction::GetUpdate:
          if (installer_ && installer_->Busy()) OpenMessage("A game is being made ready", {"The update can go in once that is done."}, ui::HashId("update"));
          else updateAnswer_ = true;
          break;
        case LauncherAction::Quit: result.action = AppAction::Quit; break;
        case LauncherAction::Play:
          if (main_.Entries()[static_cast<size_t>(r.entryIndex)].kind == EntryKind::Online) EnterOnline();
          else if (main_.Entries()[static_cast<size_t>(r.entryIndex)].kind == EntryKind::Workshop) OpenWorkshop();
          else if (main_.Entries()[static_cast<size_t>(r.entryIndex)].kind == EntryKind::Extras) OpenExtras();
          else result = {AppAction::Play, r.entryIndex};
          break;
        case LauncherAction::Install: OnInstallPressed(r.entryIndex); break;
        case LauncherAction::None: break;
      }
    } else if (screen_ == Screen::Lobby) {
      switch (lobby.action) {
        case LobbyAction::Back:
          if (lobby_.Kind() == LobbyKind::Online) {
            if (party_.players.size() > 1) {
              dialog_ = {};
              dialog_.kind = DialogKind::LeaveParty;
              dialog_.title = "Leave the party?";
              dialog_.lines = {party_.host ? "You host it, so it ends for everybody." : "The others go on without you."};
              dialogReturnFocus_ = EventLobbyScreen::StartId();
              focusDialog_ = true;
            } else {
              leaveParty_ = true;
            }
            break;
          }
          screen_ = Screen::Online;
          ui.SetFocus(OnlineScreen::ModeId(OnlineMode::SingleEvent));  // where the player came from
          break;
        case LobbyAction::Start:
          if (const std::string course = lobby_.MapContentId(), notYet = lobby_.NotYet(); notYet.empty() && !course.empty()) {
            if (lobby_.Kind() == LobbyKind::Online) {
              std::vector<std::string> unready, without;
              for (const PartyPlayer& p : party_.players) {
                if (p.host || p.signal == PartyPlayer::Signal::Lost) continue;
                if (!p.canPlay) without.push_back(p.name);
                else if (!p.ready) unready.push_back(p.name);
              }
              if (unready.empty() && without.empty()) {
                result.action = AppAction::StartParty, NoteEvent();
                break;
              }
              dialog_ = {};
              dialog_.kind = DialogKind::StartAnyway;
              dialog_.title = "Start without waiting?";
              if (!unready.empty()) dialog_.lines.push_back(std::format("Not ready, ride as they are: {}", NameList(unready)));
              if (!without.empty()) dialog_.lines.push_back(std::format("Can't play it, sit it out: {}", NameList(without)));
              dialogReturnFocus_ = EventLobbyScreen::StartId();
              focusDialog_ = true;
              break;
            }
            NoteEvent();
            result.action = AppAction::StartEvent;
            result.courseId = course;
            result.gameId = lobby_.CurrentGame()->id;
            result.characterId = lobby_.CharacterContentId(0);
            for (int i = 1; i < kMaxLocalPlayers; ++i) {
              if (!lobby_.Seat(i).taken) continue;
              const std::string character = lobby_.CharacterContentId(i);
              result.guests.push_back({lobby_.Seat(i).source, character, lobby_.GuestOutfit(i, character)});
            }
            result.opponents = WithoutOpponents(lobby_.Settings().type) ? 0 : lobby_.Settings().opponents;
            result.eventType = lobby_.Settings().type;
            result.choices = lobby_.Choices();
            result.ghost = lobby_.GhostFile();
            result.raceBest = lobby_.RaceGhost() && lobby_.PickedGhost().empty();
          } else {
            OpenMessage("This can't be played yet", {notYet}, EventLobbyScreen::StartId());
          }
          break;
        case LobbyAction::RemovePlayer:
          for (const PartyView::Seat& p : InParty()) {
            if (p.slot != lobby.slot) continue;
            dialog_ = {};
            dialog_.kind = DialogKind::RemovePlayer;
            dialog_.title = std::format("Remove {}?", p.name);
            dialog_.lines = {"They leave the party and can't come back to it."};
            dialog_.slot = p.slot, dialog_.sourceName = p.name;
            dialogReturnFocus_ = EventLobbyScreen::RemovePlayerId(p.slot);
            focusDialog_ = true;
          }
          break;
        case LobbyAction::HidePicture:
          for (const PartyView::Seat& p : party_.seats) {
            if (p.slot == lobby.slot) result.action = AppAction::HidePicture, result.slot = p.slot, result.name = p.name;
          }
          break;
        case LobbyAction::Order:
          result.action = AppAction::OrderParty;
          result.order = lobby.order, result.slot = lobby.slot, result.courseId = lobby.courseId, result.eventType = lobby.eventType;
          break;
        case LobbyAction::Watch: result.action = AppAction::WatchParty; break;
        case LobbyAction::CloseParty:
          dialog_ = {};
          dialog_.kind = DialogKind::CloseParty;
          dialog_.title = "Close this party?";
          dialog_.lines = {"It is over for everybody in it."};
          dialogReturnFocus_ = EventLobbyScreen::StaffRowId(5);
          focusDialog_ = true;
          break;
        case LobbyAction::ReportPicture:
          for (const PartyView::Painted& p : party_.painted) {
            if (p.number != lobby.slot) continue;
            dialog_ = {};
            dialog_.kind = DialogKind::ReportPicture;
            dialog_.title = std::format("Report what {} painted?", p.name);
            dialog_.lines = {"It goes to whoever runs the server, who will look at it.", "You see their default outfit from now on."};
            dialog_.slot = p.number, dialog_.sourceName = p.name;
            dialogReturnFocus_ = EventLobbyScreen::ReportPictureId(p.number);
            focusDialog_ = true;
          }
          break;
        case LobbyAction::SignInToChat:
          OpenMessage("Sign in to chat", {"Guests can read what the others write, but not write themselves.", "Leave the party and sign in with Discord on Online Play to chat."}, EventLobbyScreen::ChatId());
          break;
        case LobbyAction::ReportChat:
          for (const PartyView::Reportable& p : party_.reportable) {
            if (p.number != lobby.slot) continue;
            dialog_ = {};
            dialog_.kind = DialogKind::ReportChat;
            dialog_.title = std::format("Report what {} wrote?", p.name);
            dialog_.lines = {"This goes to whoever runs the server, with your name.", std::format("{} isn't told.", p.name)};
            dialog_.notes = "- " + p.text;
            if (!p.before.empty()) {
              dialog_.notes += "\n\nWhat they wrote before that goes along:";
              for (const std::string& text : p.before) dialog_.notes += "\n- " + text;
            }
            dialog_.slot = p.number, dialog_.sourceName = p.name;
            dialogReturnFocus_ = EventLobbyScreen::ReportChatId(p.number);
            focusDialog_ = true;
          }
          break;
        case LobbyAction::Outfits:
          if (lobby_.CharacterContentId(lobby.seat).empty()) {
            OnNoOutfits(std::format("{} has no outfits to choose from yet.", lobby_.CharacterName(lobby.seat)));
          } else {
            result.action = AppAction::OpenOutfits;
            result.characterId = lobby_.CharacterContentId(lobby.seat);
            result.seat = lobby.seat;
          }
          break;
        case LobbyAction::Leaderboard: OpenLeaderboards(); break;
        case LobbyAction::None: break;
      }
    } else if (screen_ == Screen::Join) {
      if (settings_.online.username.empty() && (join == JoinAction::Host || join == JoinAction::Join || join == JoinAction::JoinRoom)) {
        OpenMessage("Set a username first", {"Other players see this name when you play together.", "Enter one in the box at the bottom left."}, JoinScreen::UsernameId());
        join = JoinAction::None;
      }
      switch (join) {
        case JoinAction::Back:
          if (joinFromServer_) {
            OpenOnlinePlay();
          } else {
            screen_ = Screen::Online;
            ui.SetFocus(OnlineScreen::ModeId(OnlineMode::DirectConnect));
          }
          SaveIfChanged();  // the address
          break;
        case JoinAction::Host: result.action = AppAction::HostParty; break;
        case JoinAction::Join:
          result.action = AppAction::JoinParty;
          SaveIfChanged();
          break;
        case JoinAction::JoinRoom:
          result.action = AppAction::JoinParty;
          result.address = join_.Room();
          break;
        case JoinAction::Cancel: leaveParty_ = true; break;
        case JoinAction::None: break;
      }
    } else if (screen_ == Screen::Server) {
      // The address comes from the server, and the app has checked it: nothing but a web page is opened for it.
      if (const std::string& link = server_.account.link; server.action == ServerAction::OpenSignIn && (link.starts_with("https://") || link.starts_with("http://127.0.0.1:"))) {
        result.action = AppAction::OpenLink;
        result.link = link;
      }
      // What the app asks the server; the rest is about the screens, or asked about first.
      using enum ServerAction;
      if (server.action == ServerAction::OpenDiscord) result.action = AppAction::OpenDiscord;
      const bool there = !server_.preview && server_.state != ServerView::State::NotOpen;
      if (there && server.action == JoinCode && server_.account.state != ServerAccount::State::SignedIn && server_.guests && settings_.online.username.empty()) {
        serverScreen_.AskGuestName();  // what the others see
        server.action = None;
      }
      if (there && (server.action == SignIn || server.action == CancelSignIn || server.action == SetName || server.action == SetProfile || server.action == GetData ||
                    server.action == SignOut || server.action == Refresh || server.action == QuickMatch || server.action == CreateParty || server.action == JoinCode || server.action == JoinParty)) {
        result.action = AppAction::Server;
        result.server = server;
        if (server.action == CreateParty) {
          settings_.online.roomName = server.name;
          RoomSettings room = lobby_.Room();
          room.name = server.name;
          lobby_.SetRoom(room);  // for when this player hosts it
          SaveIfChanged();
        }
      } else {
        OnServerChoice(ui, server);
      }
    } else if (online.action == OnlineAction::Back) {
      screen_ = Screen::Main;
      ui.SetFocus(dialogReturnFocus_ != ui::kNoWidget ? dialogReturnFocus_ : main_.PressedId());
      dialogReturnFocus_ = ui::kNoWidget;  // back on the Play button the user came from
      SaveIfChanged();                  // the username
    } else if (online.action == OnlineAction::Start) {
      OnOnlineModeChosen(online.mode);
    }
  }

  if (deletes_ && result.action == AppAction::None) {
    deletes_ = false;
    result.action = AppAction::RemoveRun;
    result.run = std::exchange(deleteRun_, {});
  }
  if (std::exchange(startParty_, false) && party_.host && party_.state == PartyView::State::Open && screen_ == Screen::Lobby && result.action == AppAction::None) {
    result.action = AppAction::StartParty;
    result.anyway = true;
    NoteEvent();
  }
  if (askServer_ && result.action == AppAction::None) {
    if (server_.preview) server_.account = {};
    else result.action = AppAction::Server, result.server = *askServer_;
    askServer_.reset();
  }
  // Somebody else can have their place by now.
  const auto removable = [&](int slot) {
    const auto in = InParty();
    return std::any_of(in.begin(), in.end(), [&](const PartyView::Seat& p) { return p.slot == slot && p.name == removeName_; });
  };
  if (const int slot = std::exchange(removePlayer_, 0); slot > 0 && result.action == AppAction::None && removable(slot)) {
    result.action = AppAction::RemovePlayer, result.slot = slot, result.name = removeName_;
  }
  if (std::exchange(closeParty_, false) && result.action == AppAction::None) result.action = AppAction::CloseParty;
  if (const std::optional<int> number = std::exchange(report_, std::nullopt); number && result.action == AppAction::None) {
    result.action = AppAction::ReportPicture, result.slot = *number, result.name = removeName_;
  }
  if (const std::optional<int> number = std::exchange(reportChat_, std::nullopt); number && result.action == AppAction::None) {
    result.action = AppAction::ReportChat, result.slot = *number, result.name = removeName_;
  }
  if (leaveParty_) {
    leaveParty_ = false;
    party_ = {};
    if (screen_ == Screen::Lobby && lobbyOnServer_) OpenOnlinePlay();
    if (screen_ == Screen::Lobby) screen_ = Screen::Join, focusOnEnter_ = true;
    result.action = AppAction::LeaveParty;
  }
  if (browseRequested_ && result.action == AppAction::None) result.action = dialog_.kind == DialogKind::Extras ? AppAction::BrowseForExtras : AppAction::BrowseForImage;
  browseRequested_ = false;
  if (browseForMods_ && result.action == AppAction::None) result.action = AppAction::BrowseForMods;
  browseForMods_ = false;
  return result;
}

void LauncherApp::DrawDialog(ui::Context& ui, render::Canvas& canvas) {
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  const float s = f.s;

  // Buttons for this dialog, primary first.
  struct ButtonSpec {
    const char* label;
    bool primary;
    int action;  // 30 the Workshop, 0 close, 1 install from source, 2 install from detected disc, 3 stop install, 4 uninstall, 5 browse, 6 leave the party, 8 and 9 stop painting, 10 share outfits, 11 update, 12 start anyway, 13 sign out everywhere, 14 delete the account, 28 clear a kept disc image
    bool left = false;  // on the other side from the rest
  };
  std::vector<ButtonSpec> buttons;
  std::vector<std::string> lines = dialog_.lines;
  std::optional<DetectedDisc> disc;
  switch (dialog_.kind) {
    case DialogKind::AddGame: {
      for (const DetectedDisc& d : installer_ ? installer_->Discs() : std::vector<DetectedDisc>{}) {
        if (d.identify.importer && d.identify.importer->GameId() == dialog_.gameId) disc = d;
      }
      lines.push_back(disc ? std::format("Disc found in {}  \xC2\xB7  {}", disc->root, disc->identify.version->label)
                           : std::string("No disc for this game found in a disc drive."));
      if (disc) buttons.push_back({"Install from disc", true, 2});
      buttons.push_back({"Choose image\xE2\x80\xA6", !disc, 5});  // U+2026 ellipsis: opens a picker
      buttons.push_back({"Cancel", false, 0});
      break;
    }
    case DialogKind::Extras:
      buttons = {{"Choose file\xE2\x80\xA6", true, 5}, {"Close", false, 0}, {"Workshop", false, 30, true}};
      if (modLibrary_ && modLibrary_->Busy()) {  // a large pack takes most of a minute
        const int far = static_cast<int>(modLibrary_->Converted() * 100.0f);
        lines = {far > 0 ? std::format("Adding the textures... {}%", far) : std::string("Adding the textures...")};
      }
      break;
    case DialogKind::ExtraInfo:
      buttons = {{"Back", true, 31}};
      break;
    case DialogKind::ConfirmInstall:
      buttons = {{"Install", true, 1}, {"Cancel", false, 0}};
      break;
    case DialogKind::CancelInstall:
      buttons = {{"Keep installing", true, 0}, {"Stop install", false, 3}};
      break;
    case DialogKind::ConfirmUninstall:
      // The safe choice is the primary, focused button.
      buttons = {{"Cancel", true, 0}, {"Uninstall", false, 4}};
      break;
    case DialogKind::ConfirmClearImage:
      buttons = {{"Cancel", true, 0}, {"Clear", false, 28}};
      break;
    case DialogKind::StartAnyway:
      buttons = {{"Wait", true, 0}, {"Start anyway", false, 12}};
      break;
    case DialogKind::RemovePlayer:
      buttons = {{"Cancel", true, 0}, {"Remove", false, 18}};
      break;
    case DialogKind::JoinDirect:
      buttons = {{"Don't join", true, 24}, {"Join", false, 25}};
      break;
    case DialogKind::CloseParty:
      buttons = {{"Cancel", true, 0}, {"Close it", false, 21}};
      break;
    case DialogKind::ReportPicture:
      buttons = {{"Cancel", true, 0}, {"Report", false, 20}};
      break;
    case DialogKind::ReportChat:
      buttons = {{"Cancel", true, 0}, {"Report", false, 26}, {"Report and mute", false, 27}};
      break;
    case DialogKind::LeaveParty:
      buttons = {{"Stay", true, 0}, {"Leave", false, 6}};
      break;
    case DialogKind::Wait:
      buttons = {{"Cancel", true, 0}};
      break;
    case DialogKind::ShareOutfits:
      buttons = {{"Don't share", true, 0}, {"Share", false, 10}};
      break;
    case DialogKind::SignInOrNot:
      buttons = {{"Sign in", true, 16}, {"Continue offline", false, 0}};
      break;
    case DialogKind::SendRuns:
      buttons = {{"Don't send", true, 0}, {"Send", false, 15}};
      break;
    case DialogKind::Update:
      buttons = {{"Update", true, 11}, {"Later", false, 0}};
      break;
    case DialogKind::SignOutEverywhere:
      buttons = {{"Cancel", true, 0}, {"Sign out", false, 13}};
      break;
    case DialogKind::DeleteAccount:
      buttons = {{"Cancel", true, 0}, {"Delete", false, 14}};
      break;
    case DialogKind::DeleteRun:
      buttons = {{"Cancel", true, 0}, {"Delete", false, 29}};
      break;
    case DialogKind::EndEvent:
      buttons = {{"Cancel", true, 0}, {gameMenuExtras_.last.second.c_str(), false, 32}};
      break;
    case DialogKind::ReplaceMod:
      buttons = {{"Keep mine", true, 0}, {"Replace", false, 7}};
      break;
    case DialogKind::LeavePaint:
    case DialogKind::LeaveCreator:
      buttons = {{"Save", true, 8}, {"Don't save", false, 9}, {"Cancel", false, 0}};
      break;
    case DialogKind::Question: {
      const std::string& first = dialog_.yesFirst ? dialog_.yes : dialog_.no;
      const std::string& second = dialog_.yesFirst ? dialog_.no : dialog_.yes;
      buttons = {{first.c_str(), true, dialog_.yesFirst ? 22 : 0}, {second.c_str(), false, dialog_.yesFirst ? 0 : 22}};
      break;
    }
    case DialogKind::Message:
      if (!dialog_.copy.empty()) buttons = {{dialog_.copied ? "Copied" : "Copy", true, 19}, {"Close", false, 0}};
      else buttons = {{"OK", true, 0}};
      break;
    case DialogKind::None:
      return;
  }

  // Layout (virtual units).
  const float panelW = std::min(1100.0f, f.W - 120.0f);
  const float lineH = 46.0f;
  // The notes, wrapped: what stands over a list is its heading, and what goes on in the next line stays clear of the dash.
  constexpr float kDash = 26.0f, kNotesGap = 22.0f, kNotesBar = 36.0f;
  struct NoteLine {
    std::string text;
    bool heading = false, first = false, listed = false;  // `first`: of a point, with its dash
  };
  std::vector<NoteLine> notes;
  for (size_t at = 0; at < dialog_.notes.size();) {
    const size_t end = std::min(dialog_.notes.find('\n', at), dialog_.notes.size());
    std::string text = dialog_.notes.substr(at, end - at);
    at = end + 1;
    if (text.empty()) {
      if (!notes.empty()) notes.emplace_back();
      continue;
    }
    const bool listed = text.starts_with("- ");
    const bool heading = !listed && std::string_view(dialog_.notes).substr(std::min(at, dialog_.notes.size())).starts_with("- ");
    if (listed) text.erase(0, 2);
    bool first = listed;
    for (std::string& part : WrapText(canvas, theme_.fontSemiBold, 30 * s, text, (panelW - 112.0f - kNotesBar - (listed ? kDash : 0.0f)) * s)) {
      notes.push_back({std::move(part), heading, std::exchange(first, false), listed});
    }
  }
  const std::vector<Dialog::Extra>& extras = dialog_.extras;
  const float bareH = 70 + 64 + 24 + static_cast<float>(lines.size()) * lineH + 40 + 76 + 56;
  const float step = extras.empty() ? lineH : 104.0f;  // one line of notes, or one row
  const float notesH = static_cast<float>(extras.empty() ? notes.size() : extras.size()) * step;
  // As much of them as there is room for; the rest scrolls.
  const float notesView = std::min(notesH, std::max(3.0f, std::floor((f.H - 200.0f - bareH - kNotesGap) / step)) * step);
  const float panelH = bareH + (notesH <= 0.0f ? 0.0f : kNotesGap + notesView);
  const float panelX = (f.W - panelW) * 0.5f;
  const float panelY = (f.H - panelH) * 0.5f;

  canvas.FillRect(Rect(0, 0, f.W * s, f.H * s), Color(0, 0, 0, 0.6f));
  canvas.FillRect(f.R(panelX, panelY, panelW, panelH), theme_.panel, theme_.Round(18 * s));
  canvas.StrokeRect(f.R(panelX, panelY, panelW, panelH), theme_.Ink(0.10f), 1.5f * s, theme_.Round(18 * s));

  const float pad = 56.0f;
  const float titlePx = 56 * s;
  canvas.DrawTextBaseline(theme_.fontBold, titlePx,
                          Vec2((panelX + pad) * s, f.CapBaseline(theme_.fontBold, titlePx, (panelY + 70 + 24) * s)),
                          theme_.textPrimary, dialog_.title);
  float y = panelY + 70 + 64 + 24;
  for (const std::string& line : lines) {
    const float px = 30 * s;
    const std::string fitted = detail::FitText(canvas, theme_.fontSemiBold, px, line, (panelW - 2 * pad) * s);
    canvas.DrawTextBaseline(theme_.fontSemiBold, px, Vec2((panelX + pad) * s, f.CapBaseline(theme_.fontSemiBold, px, (y + lineH * 0.5f) * s)),
                            theme_.textDim, fitted);
    y += lineH;
  }
  const int notesMost = static_cast<int>(std::ceil(notesH - notesView));
  int extraPressed = -1, infoPressed = -1;
  if (!extras.empty()) {  // a list as others are: the wheel, the bar, or moving the focus, whose row is kept in view
    y += kNotesGap;
    const int count = static_cast<int>(extras.size()), viewH = static_cast<int>(notesView), rowH = static_cast<int>(step);
    const float rowW = panelW - 2 * pad - (notesMost > 0 ? kNotesBar : 0.0f);
    const Rect view = f.R(panelX + pad, y, panelW - 2 * pad, notesView);
    const auto idOf = [](int i) { return ui::HashId("dialog_extra", i); };
    const auto infoOf = [](int i) { return ui::HashId("dialog_extra_info", i); };
    if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && view.Contains(in.mousePos)) dialog_.scroll -= static_cast<int>(std::lround(in.wheel * step));
    if (const ui::WidgetId focus = ui.FocusedId(); focus != dialog_.lastFocus) {
      dialog_.lastFocus = focus;
      for (int i = 0; ui.UsingNav() && i < count; ++i) {
        if (idOf(i) == focus || infoOf(i) == focus) dialog_.scroll = std::clamp(dialog_.scroll, (i + 1) * rowH - viewH, i * rowH);
      }
    }
    dialog_.scroll = std::clamp(dialog_.scroll, 0, notesMost);
    const ui::WidgetId bar = ui::HashId("dialog_scroll");
    ui::ScrollBar(ui, canvas, theme_, bar, f.R(panelX + panelW - pad - 8, y, 8, notesView - 12), dialog_.scroll, viewH, viewH + notesMost);
    const float shown = ui.Animate(ui::HashId("dialog_scrolled"), static_cast<float>(dialog_.scroll), ui.IsDragging(bar) ? 60.0f : 18.0f);
    canvas.PushClip(f.R(panelX + pad - 4, y - 4, panelW - 2 * pad + 8, notesView));
    ui.SetPointerArea(view);
    for (int i = 0; i < count; ++i) {
      const Dialog::Extra& e = extras[static_cast<size_t>(i)];
      const float rowY = y - shown + static_cast<float>(i) * step;
      const bool inView = i * rowH >= dialog_.scroll && (i + 1) * rowH <= dialog_.scroll + viewH, above = i * rowH < dialog_.scroll;
      const Rect row = f.R(panelX + pad, rowY, rowW, step - 12);
      // Those out of view are thin lines at its edges for the focus to step onto, so that none lies over the buttons.
      const Rect at = inView ? row : f.R(panelX + pad, above ? y - 4 : y + notesView, rowW, 2);
      const ui::WidgetId id = idOf(i);
      const ui::Interaction ia = ui.Interact(id, at, inView ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
      if (ia.clicked) extraPressed = i;
      if (i > 0) ui.LinkNav(id, ui::NavDirection::Up, idOf(i - 1));
      ui.LinkNav(id, ui::NavDirection::Down, i + 1 < count ? idOf(i + 1) : ui::HashId("dialog_button", 0));
      const ui::WidgetId infoId = infoOf(i);
      // A small "i" right after what it is, over its row.
      const float whatPx = 26 * s, whatW = std::min(canvas.MeasureText(theme_.fontSemiBold, whatPx, e.what), (rowW - 360.0f) * s);
      const float infoX = panelX + pad + 28 + whatW / s + 10;
      const Rect info = f.R(infoX, rowY + 65 - 18, 36, 36);
      const ui::Interaction infoIa = ui.Interact(infoId, inView ? info : f.R(infoX, above ? y - 4 : y + notesView, 36, 2), inView ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
      if (infoIa.clicked) infoPressed = i;
      ui.LinkNav(id, ui::NavDirection::Right, infoId);
      ui.LinkNav(infoId, ui::NavDirection::Left, id);
      if (i > 0) ui.LinkNav(infoId, ui::NavDirection::Up, infoOf(i - 1));
      ui.LinkNav(infoId, ui::NavDirection::Down, i + 1 < count ? infoOf(i + 1) : ui::HashId("dialog_button", 0));
      const float hot = ui.Animate(id ^ 0x5BD1E995u, ia.focused ? 1.0f : 0.0f), infoHot = ui.Animate(infoId ^ 0x5BD1E995u, infoIa.focused ? 1.0f : 0.0f);
      if (rowY + step < y || rowY > y + notesView) continue;
      canvas.FillRect(row, theme_.RowFill(theme_.Ink(0.06f + 0.05f * hot), hot), theme_.Round(10 * s));
      if (ia.focused && ui.UsingNav() && !theme_.FillsFocus()) canvas.StrokeRect(row, theme_.accent, 2 * s, theme_.Round(10 * s));
      const auto& mods = workshop_.Mods();
      const auto mod = std::find_if(mods.begin(), mods.end(), [&](const WorkshopMod& m) { return m.gameId == e.gameId && m.id == e.mod; });
      const bool there = mod != mods.end(), usable = there && mod->fault.empty(), on = usable && mod->enabled;
      const std::string_view state = usable ? (on ? "ON" : "OFF") : there ? "Can't be used" : "Not installed";
      const float namePx = 32 * s, statePx = 28 * s;
      float right = (panelX + pad + rowW - 28) * s;
      const float middle = rowY + (step - 12) * 0.5f, left = (panelX + pad + 28) * s;
      if (usable) {
        const float slid = ui.Animate(id ^ 0x27D4EB2Fu, on ? 1.0f : 0.0f);
        const Rect pill(right - 88 * s, (middle - 20) * s, 88 * s, 40 * s);
        canvas.FillRect(pill, theme_.OnRow(Color::Lerp(theme_.Ink(0.18f), theme_.accent, slid), hot), 20 * s);
        canvas.FillCircle(Vec2(pill.x + 20 * s + slid * (pill.w - 40 * s), pill.Center().y), 15 * s, theme_.FillsFocus() ? Color::Lerp(Color(1, 1, 1, 1), theme_.focusFill, hot * slid) : Color(1, 1, 1, 1));
        right = pill.x - 18 * s;
      }
      const float stateW = canvas.MeasureText(theme_.fontSemiBold, statePx, state), room = right - stateW - 24 * s - left;
      canvas.DrawTextBaseline(theme_.fontSemiBold, namePx, Vec2(left, f.CapBaseline(theme_.fontSemiBold, namePx, (rowY + 30) * s)), theme_.OnRow(theme_.textPrimary, hot),
                              detail::FitText(canvas, theme_.fontSemiBold, namePx, e.game, room));
      canvas.DrawTextBaseline(theme_.fontSemiBold, whatPx, Vec2(left, f.CapBaseline(theme_.fontSemiBold, whatPx, (rowY + 65) * s)), theme_.OnRow(theme_.textDim, hot),
                              detail::FitText(canvas, theme_.fontSemiBold, whatPx, e.what, std::min(room, whatW + 1.0f)));
      {
        const Vec2 mid = info.Center();
        const Color bare = theme_.OnRow(theme_.textDim, hot), ink = Color::Lerp(bare, theme_.accentText, infoHot);
        canvas.FillCircle(mid, 13 * s, theme_.accent.WithAlpha(infoHot));
        canvas.StrokeRect(Rect(mid.x - 13 * s, mid.y - 13 * s, 26 * s, 26 * s), Color::Lerp(bare, theme_.accent, infoHot), 2 * s, 13 * s);
        canvas.FillCircle(Vec2(mid.x, mid.y - 5.5f * s), 1.9f * s, ink);
        canvas.FillRect(Rect(mid.x - 1.5f * s, mid.y - 1.8f * s, 3 * s, 8.5f * s), ink, 1.5f * s);
      }
      canvas.DrawTextBaseline(theme_.fontSemiBold, statePx, Vec2(right - stateW, f.CapBaseline(theme_.fontSemiBold, statePx, middle * s)), theme_.OnRow(theme_.textDim, hot), state);
    }
    ui.ClearPointerArea();
    canvas.PopClip();
    // From any of the buttons up to the lowest row in view.
    const int lowest = std::min(count, (dialog_.scroll + viewH) / rowH) - 1;
    for (int b = 0; b < static_cast<int>(buttons.size()); ++b) ui.LinkNav(ui::HashId("dialog_button", b), ui::NavDirection::Up, idOf(std::max(lowest, 0)));
  }
  if (!notes.empty()) {
    y += kNotesGap;
    const Rect view = f.R(panelX + pad, y, panelW - 2 * pad, notesView);
    const ui::InputFrame& in = ui.Input();
    // Up and down have nowhere to go from the buttons, so they turn the text; the shoulder buttons a page of it.
    const float page = std::max(step, notesView - step);
    const float turn = (in.navDown ? 2 * lineH : 0.0f) - (in.navUp ? 2 * lineH : 0.0f) + (in.navNextTab ? page : 0.0f) - (in.navPrevTab ? page : 0.0f) - in.wheel * 2 * lineH;
    dialog_.scroll = std::clamp(dialog_.scroll + static_cast<int>(std::lround(turn)), 0, notesMost);
    const ui::WidgetId bar = ui::HashId("dialog_scroll");
    ui::ScrollBar(ui, canvas, theme_, bar, f.R(panelX + panelW - pad - 8, y, 8, notesView), dialog_.scroll, static_cast<int>(notesView), static_cast<int>(notesView) + notesMost);
    const float shown = ui.Animate(ui::HashId("dialog_scrolled"), static_cast<float>(dialog_.scroll), ui.IsDragging(bar) ? 60.0f : 18.0f);
    canvas.PushClip(view);
    for (size_t i = 0; i < notes.size(); ++i) {
      const float lineY = y - shown + static_cast<float>(i) * lineH;
      if (lineY + lineH < y || lineY > y + notesView) continue;
      const float px = 30 * s;
      const float base = f.CapBaseline(theme_.fontSemiBold, px, (lineY + lineH * 0.5f) * s);
      const Color color = notes[i].heading ? theme_.textPrimary : theme_.textDim;
      if (notes[i].first) canvas.DrawTextBaseline(theme_.fontSemiBold, px, Vec2((panelX + pad) * s, base), color, "-");
      canvas.DrawTextBaseline(theme_.fontSemiBold, px, Vec2((panelX + pad + (notes[i].listed ? kDash : 0.0f)) * s, base), color, notes[i].text);
    }
    canvas.PopClip();
  }

  // Buttons, right-aligned along the bottom.
  const float buttonW = 300.0f;
  const float buttonH = 76.0f;
  const float gap = 20.0f;
  float bx = panelX + panelW - pad - buttonW;
  const float by = panelY + panelH - 56 - buttonH;
  int pressed = -1;
  for (size_t i = 0; i < buttons.size(); ++i) {
    const ui::WidgetId id = ui::HashId("dialog_button", static_cast<int>(i));
    if (focusDialog_ && i == 0) {
      ui.SetFocus(id);
      focusDialog_ = false;
    }
    // Laid out right to left so the primary button sits on the right.
    if (ui::Button(ui, canvas, theme_, id, f.R(buttons[i].left ? panelX + pad : bx, by, buttonW, buttonH), buttons[i].label, buttons[i].primary)) {
      pressed = buttons[i].action;
    }
    if (!buttons[i].left) bx -= buttonW + gap;
  }
  if (hintButtons_) {
    std::vector<detail::ButtonHint> hints = {{render::PromptButton::South, "Select"}, {render::PromptButton::East, dialog_.kind == DialogKind::ExtraInfo ? "Back" : dialog_.kind != DialogKind::Extras && buttons.size() > 1 ? "Cancel" : "Close"}};
    if (notesMost > 0 && extras.empty()) hints.push_back({render::PromptButton::Up, "Scroll", render::PromptButton::Down});
    detail::DrawHints(f, theme_, *hintButtons_, panelX + 8.0f, panelY + panelH + 36.0f, panelW, Color(1, 1, 1, 0.9f), hints);
  }
  if (infoPressed >= 0) return OpenExtraInfo(infoPressed);
  if (extraPressed >= 0) {  // switches the mod, as in the Mod List, or asks for its file
    const Dialog::Extra e = extras[static_cast<size_t>(extraPressed)];
    const auto& mods = workshop_.Mods();
    const auto mod = std::find_if(mods.begin(), mods.end(), [&](const WorkshopMod& m) { return m.gameId == e.gameId && m.id == e.mod; });
    if (mod != mods.end() && mod->fault.empty()) SwitchMod(e.gameId, e.mod, !mod->enabled);
    else if (mod == mods.end()) pressed = 5;
  }
  if (ui.Input().navCancel && pressed < 0) pressed = dialog_.kind == DialogKind::JoinDirect ? 24 : dialog_.kind == DialogKind::ExtraInfo ? 31 : 0;  // Back always closes without doing anything

  switch (pressed) {
    case 31: {
      const int row = dialog_.extra, scroll = dialog_.extrasScroll;
      const ui::WidgetId back = dialogReturnFocus_;
      OpenExtras();
      dialogReturnFocus_ = back;
      dialog_.scroll = scroll;
      dialog_.lastFocus = ui::HashId("dialog_extra_info", row);
      focusDialog_ = false;
      ui.SetFocus(dialog_.lastFocus);
      break;
    }
    case 0:
      if (dialog_.kind == DialogKind::Question) answer_ = {dialog_.key, false};
      waitCancelled_ = dialog_.kind == DialogKind::Wait;
      if (dialog_.kind == DialogKind::ShareOutfits) shareAnswer_ = false;
      if (dialog_.kind == DialogKind::SendRuns) settings_.online.sendRuns = OnlineSettings::kShareOff, SaveIfChanged();
      if (dialog_.kind == DialogKind::Update) updateAnswer_ = false;
      CloseDialog();
      ui.SetFocus(dialogReturnFocus_ != ui::kNoWidget ? dialogReturnFocus_ : main_.PressedId());
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    case 1:
      installer_->Install(dialog_.identify, dialog_.sourcePath, dialog_.sourceIsDevice, dialog_.sourceName);
      CloseDialog();
      ui.SetFocus(dialogReturnFocus_ != ui::kNoWidget ? dialogReturnFocus_ : main_.PressedId());
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    case 2:
      if (disc) OpenConfirm(disc->identify, disc->devicePath, true, std::format("disc in {}", disc->root));
      break;
    case 4: {
      const std::string gameId = dialog_.gameId;
      if (installer_) installer_->Uninstall(gameId);
      CloseDialog();
      ui.SetFocus(SettingsScreen::GameTabId(gameId));  // the Uninstall row goes away
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    }
    case 28: {
      const std::string gameId = dialog_.gameId;
      std::string error;
      const bool ok = !installer_ || installer_->ClearKeptImage(gameId, error);
      CloseDialog();
      ui.SetFocus(SettingsScreen::GameTabId(gameId));  // the row goes away
      dialogReturnFocus_ = ui::kNoWidget;
      if (!ok) OpenMessage("The disc image couldn't be cleared", {error}, SettingsScreen::ClearImageId());
      break;
    }
    case 30:
      CloseDialog();
      OpenWorkshop();
      break;
    case 5:
      browseRequested_ = true;  // the dialog stays open; a chosen image replaces it
      break;
    case 11:
      updateAnswer_ = true;
      CloseDialog();
      ui.SetFocus(main_.PressedId());
      break;
    case 7:
      if (modLibrary_) modLibrary_->Add(dialog_.sourcePath, true);
      CloseDialog();
      ui.SetFocus(dialogReturnFocus_ != ui::kNoWidget ? dialogReturnFocus_ : main_.PressedId());
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    case 32:
    case 29:
      (pressed == 32 ? endsEvent_ : deletes_) = true;
      CloseDialog();
      ui.SetFocus(dialogReturnFocus_);
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    case 22:
      answer_ = {dialog_.key, true};
      CloseDialog();
      ui.SetFocus(dialogReturnFocus_ != ui::kNoWidget ? dialogReturnFocus_ : main_.PressedId());
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    case 10:
      shareAnswer_ = true;
      CloseDialog();
      ui.SetFocus(dialogReturnFocus_);
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    case 8:
    case 9:
      if (dialog_.kind == DialogKind::LeaveCreator) {
        CloseDialog();
        dialogReturnFocus_ = ui::kNoWidget;
        if (pressed == 8) saveCharacter_ = true;
        else CloseCreator(&ui);
        break;
      }
      CloseDialog();
      dialogReturnFocus_ = ui::kNoWidget;
      LeavePaint(pressed == 8);
      break;
    case 19:
      copied_ = dialog_.copy;
      dialog_.copied = true;  // it stays open
      break;
    case 12:
      startParty_ = true;
      CloseDialog();
      ui.SetFocus(EventLobbyScreen::StartId());
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    case 16:
      CloseDialog();
      dialogReturnFocus_ = ui::kNoWidget;
      OpenOnlinePlay();
      askServer_ = ServerResult{.action = ServerAction::SignIn};
      break;
    case 15:
      settings_.online.sendRuns = OnlineSettings::kShareOn;
      SaveIfChanged();
      CloseDialog();
      ui.SetFocus(dialogReturnFocus_);
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    case 13:
    case 14:
      askServer_ = ServerResult{.action = pressed == 13 ? ServerAction::SignOutEverywhere : ServerAction::DeleteAccount};
      CloseDialog();
      ui.SetFocus(dialogReturnFocus_);
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    case 24:
    case 25:
      askServer_ = ServerResult{.action = pressed == 25 ? ServerAction::JoinDirect : ServerAction::DropDirect};
      answeredDirect_ = true;
      if (pressed == 25) settings_.online.joinDirect = true, SaveIfChanged();
      CloseDialog();
      ui.SetFocus(dialogReturnFocus_);
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    case 21:
      closeParty_ = true;
      CloseDialog();
      ui.SetFocus(dialogReturnFocus_);
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    case 18:
    case 20:
    case 26:
    case 27:
      if (pressed == 27) lobby_.Mute(dialog_.sourceName);
      if (pressed >= 26) reportChat_ = dialog_.slot;
      else if (pressed == 20) report_ = dialog_.slot;
      else removePlayer_ = dialog_.slot;
      removeName_ = dialog_.sourceName;
      CloseDialog();
      ui.SetFocus(dialogReturnFocus_);
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    case 6:
      leaveParty_ = true;
      CloseDialog();
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    case 3:
      installer_->CancelCurrent();
      CloseDialog();
      ui.SetFocus(dialogReturnFocus_ != ui::kNoWidget ? dialogReturnFocus_ : main_.PressedId());
      dialogReturnFocus_ = ui::kNoWidget;
      break;
    default:
      break;
  }
}

bool LauncherApp::SaveIfChanged() {
  if (settingsPath_.empty() || settings_ == saved_) return false;
  if (!SaveSettingsFile(settingsPath_, settings_)) return false;
  saved_ = settings_;
  log::Info("Settings saved to {}", settingsPath_);
  return true;
}

std::vector<PartyView::Seat> LauncherApp::InParty() const {
  std::vector<PartyView::Seat> out = party_.seats;
  for (const PartyPlayer& p : party_.players) {
    if (p.slot > 0 && party_.host) out.push_back({p.slot, p.name});
  }
  return out;
}

}  // namespace ssx::launcher
