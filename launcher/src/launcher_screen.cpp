#include "ssx/launcher/launcher_screen.h"

#include "screen_common.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

namespace ssx::launcher {
namespace {

using detail::kBarWidth;
using detail::kListTop;
using detail::kRowGap;
using detail::kRowHeight;
using detail::kIconGap;
using detail::kIconMargin;
using detail::kIconSize;
constexpr float kPlayWidth = 380.0f;
constexpr float kPlayHeight = 100.0f;
constexpr float kPlayMargin = 64.0f;
constexpr float kLogoRightMargin = 120.0f;
constexpr float kNoticeRightMargin = 300.0f;  // the version stands there
constexpr const char* kNotice[] = {
    "SSX Universe is an unofficial fan project. It is not affiliated with, endorsed by or sponsored by Electronic Arts Inc.",
    "SSX and related names are trademarks of Electronic Arts Inc. No game content is included: you need your own copy of each game."};
constexpr float kPi = 3.14159265f;

std::string Upper(std::string s) {
  for (char& c : s) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  }
  return s;
}

const char* StatusText(const GameEntry& e) {
  switch (e.state) {
    case InstallState::NotInstalled: return "NOT INSTALLED";
    case InstallState::Queued: return "WAITING TO UNPACK";
    case InstallState::Copying: return "COPYING";
    case InstallState::Unpacking: return "UNPACKING";
    case InstallState::Installed: return "INSTALLED";
    case InstallState::Removing: return "UNINSTALLING";
  }
  return "";
}

// What pressing Play, or the game's row, does: None while there is nothing to do.
LauncherAction ActionOf(const GameEntry& e) {
  if (e.kind == EntryKind::Online) return e.available ? LauncherAction::Play : LauncherAction::None;
  if (e.kind == EntryKind::Workshop || e.kind == EntryKind::Extras) return LauncherAction::Play;
  switch (e.state) {
    case InstallState::NotInstalled:
    case InstallState::Copying:
    case InstallState::Unpacking: return LauncherAction::Install;  // the app offers to stop one that is running
    case InstallState::Installed: return LauncherAction::Play;
    case InstallState::Queued:
    case InstallState::Removing: break;
  }
  return LauncherAction::None;
}

}  // namespace

struct LauncherScreen::Frame : detail::ScreenFrame {};

LauncherScreen::LauncherScreen(std::vector<GameEntry> entries, ui::Theme theme)
    : entries_(std::move(entries)), theme_(theme) {}

void LauncherScreen::Select(int index) {
  if (index >= 0 && index < static_cast<int>(entries_.size())) selected_ = index;
}

void LauncherScreen::SetShowUnstarted(bool show) {
  if (show == showUnstarted_) return;
  showUnstarted_ = show;
  const std::string selectedId = entries_.empty() ? std::string() : entries_[static_cast<size_t>(selected_)].id;
  if (show) {
    // In order, so each place counts the ones put back before it.
    for (auto& [place, entry] : hidden_) entries_.insert(entries_.begin() + static_cast<std::ptrdiff_t>(place), std::move(entry));
    hidden_.clear();
  } else {
    std::vector<GameEntry> kept;
    for (size_t i = 0; i < entries_.size(); ++i) {
      if (entries_[i].started) kept.push_back(std::move(entries_[i]));
      else hidden_.emplace_back(i, std::move(entries_[i]));
    }
    entries_ = std::move(kept);
  }
  selected_ = 0;
  for (size_t i = 0; i < entries_.size(); ++i) {
    if (entries_[i].id == selectedId) selected_ = static_cast<int>(i);
  }
  refocus_ = true;
}

LauncherResult LauncherScreen::Update(ui::Context& ui, render::Canvas& canvas) {
  Frame f{detail::MakeFrame(ui, canvas)};
  LauncherResult result;
  if (entries_.empty()) return result;

  ui.SetDefaultFocus(ui::HashId("row", selected_));
  if (refocus_) ui.SetFocus(ui::HashId("row", selected_));
  refocus_ = false;

  DrawBackground(f);
  const bool row = DrawGameList(f);
  DrawLogo(f);
  DrawNotice(f);

  const LauncherAction top = DrawTopRightButtons(f);
  const LauncherAction play = DrawPlayButton(f);
  LinkButtons(f);
  if (top != LauncherAction::None) {
    result.action = top;
  } else if (play != LauncherAction::None || row) {
    result.action = row ? ActionOf(entries_[static_cast<size_t>(selected_)]) : play;
    pressedRow_ = row;
  }
  result.entryIndex = selected_;
  return result;
}

std::string LauncherScreen::AcceptName() const {
  if (entries_.empty()) return {};
  const GameEntry& e = entries_[static_cast<size_t>(selected_)];
  switch (ActionOf(e)) {
    case LauncherAction::Play: return e.kind == EntryKind::Workshop || e.kind == EntryKind::Extras ? "Open" : "Play";
    case LauncherAction::Install: return e.state == InstallState::NotInstalled ? "Install" : "Stop";
    default: return {};
  }
}

// The list, the Play button and the icons are far apart, so say what leads where: Right from a game to Play, Up from there
// to the icons, and Left back to the game that is selected.
void LauncherScreen::LinkButtons(Frame& f) {
  ui::Context& ui = f.ui;
  const bool play = ActionOf(entries_[static_cast<size_t>(selected_)]) != LauncherAction::None;
  const ui::WidgetId row = RowId(selected_), icon = ui::HashId("settings");
  const int last = static_cast<int>(entries_.size()) - 1;
  for (int i = 0; i <= last; ++i) ui.LinkNav(RowId(i), ui::NavDirection::Right, play ? PlayId() : icon);
  ui.LinkWrap(RowId(0), ui::NavDirection::Up, RowId(last));
  ui.LinkWrap(RowId(last), ui::NavDirection::Down, RowId(0));
  ui.LinkNav(PlayId(), ui::NavDirection::Left, row);
  ui.LinkNav(PlayId(), ui::NavDirection::Up, icon);
  ui.LinkNav(ui::HashId("discord"), ui::NavDirection::Left, update_ == UpdateButton::None ? row : ui::HashId("update"));
  ui.LinkNav(ui::HashId("update"), ui::NavDirection::Left, row);
  for (const char* id : {"update", "discord", "memory_cards", "settings", "close"}) ui.LinkNav(ui::HashId(id), ui::NavDirection::Down, play ? PlayId() : row);
}

void LauncherScreen::DrawBackground(Frame& f) { detail::DrawBackground(f, theme_); }

bool LauncherScreen::DrawGameList(Frame& f) {
  detail::DrawSideBar(f, theme_);
  bool pressed = false;

  float y = kListTop;
  for (int i = 0; i < static_cast<int>(entries_.size()); ++i) {
    const GameEntry& e = entries_[i];
    if (e.kind == EntryKind::Online && i > 0) {
      y += 20.0f;  // SSX Online is set apart from the games
      detail::DrawSideBarDivider(f, theme_, y);
      y += 20.0f;
    }
    const render::CanvasImage* logo = e.logoPath.empty() ? nullptr : f.canvas.LoadImageFile(e.logoPath);
    const ui::Interaction ia = detail::SideBarRow(f, theme_, ui::HashId("row", i), y, e.name, selected_ == i, e.available, logo);
    if (ia.clicked || (ia.focused && f.ui.UsingNav())) selected_ = i;
    // A click only selects: with a mouse the Play button is as near. Install Extras is no more than a pop-up, so it opens.
    if (ia.clicked && (f.ui.AcceptedByNav(RowId(i)) || e.kind == EntryKind::Extras)) pressed = true;
    y += kRowHeight + kRowGap;
  }
  listBottom_ = y;
  return pressed;
}

bool LauncherScreen::IconButton(Frame& f, ui::WidgetId id, const Rect& rect, bool gear) {
  if (!gear) return detail::CloseButton(f, theme_, id, rect);
  render::Canvas& c = f.canvas;
  const float s = f.s;
  float hot = 0.0f;
  const ui::Interaction ia = detail::IconButtonPlate(f, theme_, id, rect, &hot);
  const Vec2 ctr = rect.Center();
  const Color col = detail::IconColor(theme_, hot);
  {
    c.StrokeCircle(ctr, 11 * s, col, 5 * s);
    for (int k = 0; k < 8; ++k) {
      const float a = static_cast<float>(k) * kPi / 4.0f;
      const Vec2 pos = ctr + Vec2(std::cos(a), std::sin(a)) * (14 * s);
      c.FillRotatedRect(pos, Vec2(7 * s, 6 * s), a, col, 1 * s);
    }
  }
  return ia.clicked;
}

// A face with ears and a smile, like the one Discord is known by.
bool LauncherScreen::DiscordButton(Frame& f, ui::WidgetId id, const Rect& rect) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  float hot = 0.0f;
  const ui::Interaction ia = detail::IconButtonPlate(f, theme_, id, rect, &hot);
  const Vec2 ctr = rect.Center();
  const Color col = detail::IconColor(theme_, hot);
  const auto line = [&](float x0, float y0, float x1, float y1) {
    for (const float side : {-1.0f, 1.0f}) {
      const Vec2 a = ctr + Vec2(side * x0, y0) * s, b = ctr + Vec2(side * x1, y1) * s;
      c.DrawLine(a, b, 3.5f * s, col);
      c.FillCircle(b, 1.75f * s, col);
    }
  };
  line(0, -9, 6, -9.5f);    // forehead
  line(6, -9.5f, 8, -12);   // up the ear
  line(8, -12, 13, -10);
  line(13, -10, 17, 2);     // down the cheek
  line(17, 2, 17, 8);
  line(17, 8, 11, 12);
  line(11, 12, 8.5f, 8);    // and along the jaw
  line(8.5f, 8, 0, 9.5f);
  c.FillCircle(ctr + Vec2(-6.5f, 0) * s, 3.4f * s, col);
  c.FillCircle(ctr + Vec2(6.5f, 0) * s, 3.4f * s, col);
  return ia.clicked;
}

// A PS2 memory card: upright, with the arrow mark at the top, a hole in each top corner and the label below.
bool LauncherScreen::MemoryCardButton(Frame& f, ui::WidgetId id, const Rect& rect) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  float hot = 0.0f;
  const ui::Interaction ia = detail::IconButtonPlate(f, theme_, id, rect, &hot);
  const Vec2 ctr = rect.Center();
  const Color col = detail::IconColor(theme_, hot);
  const auto line = [&](float x0, float y0, float x1, float y1) { c.DrawLine(ctr + Vec2(x0, y0) * s, ctr + Vec2(x1, y1) * s, 3.5f * s, col); };
  c.StrokeRect(Rect(ctr.x - 13 * s, ctr.y - 17 * s, 26 * s, 34 * s), col, 3 * s, 3 * s);
  c.FillTriangle({ctr + Vec2(-5, -10) * s, ctr + Vec2(5, -10) * s, ctr + Vec2(0, -14) * s}, {col, col, col});
  c.FillCircle(ctr + Vec2(-8, -12) * s, 1.6f * s, col);
  c.FillCircle(ctr + Vec2(8, -12) * s, 1.6f * s, col);
  c.FillRect(Rect(ctr.x - 9 * s, ctr.y + 1 * s, 18 * s, 12 * s), col, 1.5f * s);  // the label
  (void)line;
  return ia.clicked;
}

// An arrow going round to look for an update, with what it does under it as the picture alone could mean other things; once
// there is one, a wide button in the accent colour that gets it.
LauncherAction LauncherScreen::DrawUpdateButton(Frame& f, float right) {
  if (update_ == UpdateButton::None) return LauncherAction::None;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const ui::WidgetId id = ui::HashId("update");
  if (update_ == UpdateButton::Get) {
    constexpr const char* kLabel = "Update now";
    const float px = 30 * s, textWidth = c.MeasureText(theme_.fontBold, px, kLabel);
    const float width = textWidth / s + 82.0f;
    const Rect rect = f.R(right - width, kIconMargin, width, kIconSize);
    const ui::Interaction ia = f.ui.Interact(id, rect);
    const float hot = f.ui.Animate(id ^ 0x9E3779B9u, ia.focused || (ia.hovered && !f.ui.UsingNav()) ? 1.0f : 0.0f);
    c.FillRect(rect, Color::Lerp(theme_.accent, Color(1, 1, 1, 1), 0.18f * hot), theme_.Round(14 * s));
    if (ia.focused && f.ui.UsingNav()) c.StrokeRect(rect.Inflated(4 * s), theme_.Ink(0.9f), 2 * s, theme_.Round(18 * s));
    const Color col = theme_.accentText;
    const Vec2 ctr(rect.x + 34 * s, rect.Center().y);
    c.DrawLine(ctr + Vec2(0, -13) * s, ctr + Vec2(0, 0) * s, 4 * s, col);
    c.FillTriangle({ctr + Vec2(-9, -2) * s, ctr + Vec2(9, -2) * s, ctr + Vec2(0, 7) * s}, {col, col, col});
    c.FillRect(Rect(ctr.x - 13 * s, ctr.y + 10 * s, 26 * s, 4 * s), col, 1 * s);
    c.DrawTextBaseline(theme_.fontBold, px, Vec2(rect.x + 60 * s, f.CapBaseline(theme_.fontBold, px, ctr.y)), col, kLabel);
    return ia.clicked ? LauncherAction::GetUpdate : LauncherAction::None;
  }
  const Rect rect = f.R(right - kIconSize, kIconMargin, kIconSize, kIconSize);
  float hot = 0.0f;
  const ui::Interaction ia = detail::IconButtonPlate(f, theme_, id, rect, &hot);
  const Vec2 ctr = rect.Center();
  const Color col = detail::IconColor(theme_, hot);
  const bool looking = update_ == UpdateButton::Checking;
  turn_ = looking ? std::fmod(turn_ + f.ui.DeltaTime() * 5.0f, 2.0f * kPi) : 0.0f;
  const auto at = [&](float angle, float radius) { return ctr + Vec2(std::cos(angle), std::sin(angle)) * (radius * s); };
  for (const float half : {0.0f, kPi}) {
    constexpr int kPieces = 10;
    constexpr float kLong = 2.2f;  // of the half turn, the rest is the arrow's head
    const float start = turn_ + half + 0.2f;
    for (int i = 0; i < kPieces; ++i) {
      const float a = start + kLong * static_cast<float>(i) / kPieces, b = start + kLong * static_cast<float>(i + 1) / kPieces;
      c.DrawLine(at(a, 12), at(b, 12), 3.5f * s, col);
    }
    const float end = start + kLong;
    c.FillTriangle({at(end - 0.05f, 5.5f), at(end - 0.05f, 18.5f), at(end + 0.65f, 12.5f)}, {col, col, col});
  }
  if (hot > 0.01f) {
    const char* const label = looking ? "Looking for updates" : "Check for updates";
    const float px = 24 * s, width = c.MeasureText(theme_.fontSemiBold, px, label);
    c.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(ctr.x - width * 0.5f, rect.y + rect.h + 30 * s), theme_.mainText.WithAlpha(theme_.mainText.a * hot), label);
  }
  return ia.clicked && !looking ? LauncherAction::CheckForUpdate : LauncherAction::None;
}

LauncherAction LauncherScreen::DrawTopRightButtons(Frame& f) {
  const float closeX = f.W - kIconMargin - kIconSize;
  const float settingsX = closeX - kIconGap - kIconSize;
  const float cardsX = settingsX - kIconGap - kIconSize;
  const float discordX = cardsX - kIconGap - kIconSize;
  LauncherAction action = DrawUpdateButton(f, discordX - kIconGap);
  if (DiscordButton(f, ui::HashId("discord"), f.R(discordX, kIconMargin, kIconSize, kIconSize))) {
    action = LauncherAction::OpenDiscord;
  }
  if (MemoryCardButton(f, ui::HashId("memory_cards"), f.R(cardsX, kIconMargin, kIconSize, kIconSize))) {
    action = LauncherAction::OpenMemoryCards;
  }
  if (IconButton(f, ui::HashId("settings"), f.R(settingsX, kIconMargin, kIconSize, kIconSize), true)) {
    action = LauncherAction::OpenSettings;
  }
  if (IconButton(f, ui::HashId("close"), f.R(closeX, kIconMargin, kIconSize, kIconSize), false)) {
    action = LauncherAction::Quit;
  }
  return action;
}

void LauncherScreen::DrawLogo(Frame& f) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const GameEntry& e = entries_[selected_];

  // Text placeholder for the logo. Right-aligned, shrunk if the window is too narrow.
  const std::string title = Upper(e.name);
  float px = 128 * s;
  const float maxWidth = (f.W - kBarWidth - kLogoRightMargin - 80) * s;
  float width = c.MeasureText(theme_.fontBold, px, title);
  if (width > maxWidth && width > 0.0f) {
    px *= maxWidth / width;
    width = maxWidth;
  }
  const float right = (f.W - kLogoRightMargin) * s;
  const float centerY = f.H * 0.5f * s;
  const render::CanvasImage* logo = e.logoPath.empty() ? nullptr : c.LoadImageFile(e.logoPath);
  if (logo && logo->width > 0 && logo->height > 0) {
    // The game's own logo in place of the title, right-aligned, ending where the title's
    // capitals would end so the accent line and subtitle stay put.
    const float boxW = std::min(maxWidth, 820 * s);
    const float boxH = 300 * s;
    const float k = std::min(boxW / static_cast<float>(logo->width), boxH / static_cast<float>(logo->height));
    const float w = static_cast<float>(logo->width) * k;
    const float h = static_cast<float>(logo->height) * k;
    const float bottom = centerY + px * 0.5f;
    c.DrawImage(*logo, Rect(right - w, bottom - h, w, h));
  } else {
    c.DrawTextBaseline(theme_.fontBold, px, Vec2(right - width, f.CapBaseline(theme_.fontBold, px, centerY)), theme_.mainText,
                       title);
  }

  c.FillRect(Rect(right - 160 * s, centerY + px * 0.5f + 20 * s, 160 * s, 6 * s), theme_.mainAccent, theme_.Round(3 * s));

  std::string subtitle;
  if (e.kind == EntryKind::Online) {
    subtitle = std::format("ONLINE  \xC2\xB7  {}", e.available ? (e.versionLabel.empty() ? std::string("READY") : Upper(e.versionLabel)) : Upper(e.unavailableReason));
  } else if (e.kind == EntryKind::Workshop) {
    subtitle = "MODS  \xC2\xB7  OUTFITS";
  } else if (e.kind == EntryKind::Extras) {
    subtitle = "FROM DISCS AND TEXTURE PACKS";
  } else {
    subtitle = std::format("{}  \xC2\xB7  {}", e.year, StatusText(e));
    if (e.state == InstallState::Installed && !e.versionLabel.empty()) subtitle += "  \xC2\xB7  " + Upper(e.versionLabel);
  }
  const float subPx = 36 * s;
  const float subWidth = c.MeasureText(theme_.fontSemiBold, subPx, subtitle);
  c.DrawTextBaseline(theme_.fontSemiBold, subPx,
                     Vec2(right - subWidth, centerY + px * 0.5f + 20 * s + 6 * s + 24 * s + c.Fonts().CapHeight(theme_.fontSemiBold, subPx)),
                     theme_.mainTextDim, subtitle);
}

// Whose the games are, small at the bottom, between the list and the version in the corner.
void LauncherScreen::DrawNotice(Frame& f) {
  const float s = f.s, left = (kBarWidth + 24.0f) * s;
  const float room = (f.W - kNoticeRightMargin) * s - left;
  float px = 20 * s;
  float widest = 0.0f;
  for (const char* line : kNotice) widest = std::max(widest, f.canvas.MeasureText(theme_.fontSemiBold, px, line));
  if (widest > room) px *= room / widest;
  float y = (f.H - 20.0f) * s - static_cast<float>(std::size(kNotice) - 1) * px * 1.2f;
  for (const char* line : kNotice) {
    f.canvas.DrawTextBaseline(theme_.fontSemiBold, px, Vec2(left, y), theme_.textDim, line);
    y += px * 1.2f;
  }
}

LauncherAction LauncherScreen::DrawPlayButton(Frame& f) {
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const GameEntry& e = entries_[selected_];

  std::string label;
  bool enabled = true;
  bool filled = false;
  float progress = -1.0f;
  const LauncherAction action = ActionOf(e);

  if (e.kind == EntryKind::Online) {
    label = e.available ? "PLAY" : "UNAVAILABLE";
    enabled = e.available;
    filled = e.available;
  } else if (e.kind == EntryKind::Workshop || e.kind == EntryKind::Extras) {
    label = "OPEN";
    filled = true;
  } else {
    switch (e.state) {
      case InstallState::NotInstalled:
        label = "INSTALL";
        break;
      case InstallState::Copying:
      case InstallState::Unpacking:
        label = std::format("{} {}%", e.state == InstallState::Copying ? "COPYING" : "UNPACKING",
                            static_cast<int>(std::round(e.progress * 100.0f)));
        progress = std::clamp(e.progress, 0.0f, 1.0f);
        if (e.state == InstallState::Unpacking && progress >= 1.0f) label = "FINISHING";  // fonts and art take a while after the files
        break;
      case InstallState::Queued:
        label = "WAITING";
        enabled = false;
        break;
      case InstallState::Removing:
        label = "UNINSTALLING";
        enabled = false;
        break;
      case InstallState::Installed:
        label = "PLAY";
        filled = true;
        break;
    }
  }

  Rect rect = f.R(f.W - kPlayMargin - kPlayWidth, f.H - kPlayMargin - kPlayHeight, kPlayWidth, kPlayHeight);
  const ui::WidgetId id = ui::HashId("play");
  ui::Interaction ia;
  if (enabled) ia = f.ui.Interact(id, rect);
  const float hot = f.ui.Animate(id ^ 0x9E3779B9u, ia.focused ? 1.0f : 0.0f);
  const float grow = 5 * s * hot;
  rect = rect.Inflated(grow);
  const float radius = theme_.Round(16 * s);

  Color textColor = theme_.accent;
  if (!enabled || progress >= 0.0f) {
    c.FillRect(rect, theme_.Ink(0.07f + 0.05f * hot), radius);
    if (progress >= 0.0f) {
      c.PushClip(Rect(rect.x, rect.y, rect.w * progress, rect.h));
      c.FillRect(rect, theme_.accent.WithAlpha(0.35f), radius);
      c.PopClip();
    }
    c.StrokeRect(rect, theme_.Ink(0.18f), 2 * s, radius);
    textColor = theme_.Ink(progress >= 0.0f ? 0.9f : 0.4f);
  } else if (filled) {
    c.FillRect(rect, Color::Lerp(theme_.accent, Color(1, 1, 1, 1), 0.18f * hot), radius);
    textColor = theme_.accentText;
  } else {
    c.FillRect(rect, theme_.accent.WithAlpha(0.12f + 0.12f * hot), radius);
    c.StrokeRect(rect, theme_.accent, 3 * s, radius);
  }
  if (ia.focused && f.ui.UsingNav()) c.StrokeRect(rect.Inflated(6 * s), theme_.Ink(0.9f), 2 * s, radius + 6 * s);

  const float px = 52 * s;
  const float width = c.MeasureText(theme_.fontBold, px, label);
  c.DrawTextBaseline(theme_.fontBold, px, Vec2(rect.Center().x - width * 0.5f, f.CapBaseline(theme_.fontBold, px, rect.Center().y)),
                     textColor, label);

  return (enabled && ia.clicked) ? action : LauncherAction::None;
}

}  // namespace ssx::launcher
