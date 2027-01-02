#include "online_view.h"

#include "hud_quads.h"

#include "ssx/core/log.h"
#include "ssx/core/sound.h"
#include "ssx/games/common/shown_pictures.h"
#include "ssx/online/made_character.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/time.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <format>
#include <random>

extern const char kBuildVersion[];  // cmake/BuildVersion.cmake

namespace ssx::app {
namespace {

// Whether the riders' game does what the course's things do, and what is heard of them.
bool StyleRunsCourse(const online::Style& style, const online::CourseDetails* details) { return details->GameId() == std::string_view(style.GameId()) && style.RunsOwnCourses(); }

constexpr float kDeadZone = 0.15f;
constexpr float kLookPerPixel = 0.0025f;  // radians
constexpr double kCountdown = 3.0;       // seconds that are counted, where the game has no display of its own
constexpr double kGoShows = 1.0;
constexpr double kFinishShows = 2.9;     // seconds that the games' displays have the finish up before anything else
constexpr double kLoadingShows = 3.0;    // the loading screen, at least: what has only just been loaded makes the first pictures slow
constexpr double kDetailWaits = 5.0;     // and with what a texture pack has for the course on its way, up to this
constexpr double kLooksAround = 1.5;     // of them, the course is drawn from all the way down it
constexpr double kSettles = 1.0;         // that everybody sees the course for before the start they know, in a party once all have loaded
constexpr double kBeforeStart = 60.0;    // a course's own time at the start of a party's race, the same for all of them

float Stick(float value) {
  const float size = std::abs(value);
  return size < kDeadZone ? 0.0f : std::copysign((size - kDeadZone) / (1.0f - kDeadZone), value);
}

// The stick of today's controllers goes round in a circle, so that both of its directions are at 0.7 in a corner. The PS2's got
// nearly to 1 there, which its games count on: with less, a flip together with a spin is too slow to come round.
Vec2 WholeStick(float x, float y) {
  const float most = std::max(std::abs(x), std::abs(y));
  if (most <= 0.0f) return {};
  const float longer = std::hypot(x, y) / most;
  return {std::clamp(x * longer, -1.0f, 1.0f), std::clamp(y * longer, -1.0f, 1.0f)};
}

// A little off is still the same run. More comes of riding that has changed since, and would soon have a replay lost.
constexpr float kStillTheirs = 0.5f;  // m

std::string TimeText(double seconds) {
  const i64 hundredths = static_cast<i64>(seconds * 100.0 + 1e-6);  // as the leaderboard and the race displays have it
  return std::format("{}:{:02}.{:02}", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
}

// A part of a picture where that is in the window.
Rect Moved(const Rect& part, const Rect& to) { return Rect(to.x + part.x, to.y + part.y, part.w, part.h); }

using online::PadButton;
using platform::Key;

}  // namespace

OnlineView::OnlineView(rhi::Device& device, std::vector<std::unique_ptr<online::Content>> contents, std::unique_ptr<online::Style> style, std::string courseId,
                       std::string characterId, std::string outfit, std::vector<std::string> opponents, online::Party* party, online::EventRules rules,
                       std::optional<online::Ghost> ghost, std::vector<GuestSetup> guests, std::shared_ptr<const online::Replay> replay)
    : device_(device), contents_(std::move(contents)), style_(std::move(style)), courseId_(std::move(courseId)), characterId_(std::move(characterId)), outfit_(std::move(outfit)), party_(party), replay_(std::move(replay)), rules_(std::move(rules)), renderer_(device) {
  spectates_ = Live() && !party_->Racing();
  if (replay_) RewindTape();
  renderer_.SetMirrored(rules_.mirrored);
  stage_.SetMirrored(rules_.mirrored);
  if (party_) {
    for (const online::PartyMember& m : party_->Members()) {
      if (m.races && m.id != party_->Me()) others_.push_back({.id = m.id, .name = m.name, .characterId = m.characterId, .outfit = m.shown, .hosted = m.computer && party_->MovesComputers()});
    }
  }
  if (!party_) {
    for (GuestSetup& g : guests) {
      Other& other = others_.emplace_back();
      other.name = std::format("Player {}", others_.size() + 1);
      other.characterId = std::move(g.characterId), other.outfit = std::move(g.outfit);
      other.guest = std::make_unique<Other::Guest>();
      padOwners_.AddGuest(g.gamepad);
    }
    guests_ = others_.size();
  }
  for (std::string& character : opponents) others_.emplace_back().characterId = std::move(character);
  if (ghost) {
    const bool fits = style_ && !guests_ && !Freeride() && ghost->courseId == courseId_ && ghost->gameId == style_->GameId() && online::BoardOf(ghost->rules.kind) == online::BoardOf(rules_.kind) &&
                      ghost->rules.mirrored == rules_.mirrored && ghost->stepsPerSecond == static_cast<u32>(std::lround(1.0 / style_->StepSeconds()));
    if (fits) {
      rival_ = std::make_unique<Rival>();
      if (!ghost->party && !replay_) for (const std::string& character : ghost->opponents) rival_->others.emplace_back().characterId = character;
      rival_->run = std::move(*ghost);
    } else {
      log::Warn("SSX Online: the ghost is of another event than this one");
    }
  }
  if (!renderer_.Init()) {
    error_ = "The course can't be drawn on this graphics card.";
    loaded_ = true;
    return;
  }
  loader_ = std::thread([this] {
    games::common::WaitForShownPictures(3.0);  // the first time with a pack can take a minute: then they come during the race
    const double start = platform::NowSeconds();
    const online::Content* own = ContentOf(courseId_);
    if (!own) error_ = "The course's game isn't there.";
    {
      const games::common::DetailLater later;  // a whole course's take a while: they show as they come
      ok_ = own && own->LoadCourseFor(courseId_, rules_.kind, course_, &error_);
    }
    if (ok_ && style_ && online::ContentGame(courseId_) != style_->GameId()) style_->AdaptCourse(course_);
    if (ok_ && online::ValidCourse(course_, &error_)) {
      ground_ = online::Ground(course_.ground, course_.solidShapes, course_.solids, course_.motions, course_.paths, course_.rails);
      ground_.SetWind(course_.wind);
      ground_.SetDetails(course_.details);
      log::Info("SSX Online: {} read in {:.0f} ms ({} materials, {} textures, {} light maps, {} pieces of ground, {} solid things of which {} move)", courseId_,
                (platform::NowSeconds() - start) * 1000.0, course_.materials.size(), course_.textures.size(), course_.lightMaps.size(),
                course_.ground.size(), course_.solids.size(), ground_.Moving());
    }
    part_ = 1;
    // What the course sounds like takes about as long as all that follows, and has nothing to do with it.
    std::thread courseSounds;
    if (ok_ && style_ && course_.details && !StyleRunsCourse(*style_, course_.details.get())) {
      courseSounds = std::thread([this] {
        const double courseStart = platform::NowSeconds();
        std::string why;
        courseSounds_ = course_.details->LoadSounds(&why);
        if (courseSounds_) log::Info("SSX Online: the course's sounds read in {:.0f} ms", (platform::NowSeconds() - courseStart) * 1000.0);
        else if (!why.empty()) log::Warn("SSX Online: a silent course: {}", why);
      });
    }
    const double riderStart = platform::NowSeconds();
    std::string why;
    hasCharacter_ = ok_ && LoadCharacter(characterId_, outfit_, character_, &why);
    if (hasCharacter_) {
      log::Info("SSX Online: {} read in {:.0f} ms ({} bones, {} triangles, {} textures)", character_.id, (platform::NowSeconds() - riderStart) * 1000.0,
                character_.figure.intoBones.size(), character_.figure.indices.size() / 3, character_.figure.textures.size());
    } else if (ok_) {
      log::Warn("SSX Online: riding without a figure: {}", why);
    }
    part_ = 2;
    std::vector<std::pair<std::string, std::string>> wanted;
    for (const Other& other : others_) wanted.emplace_back(other.characterId, other.outfit);
    if (rival_) {
      wanted.emplace_back(rival_->run.characterId, rival_->run.outfit);
      for (const Other& other : rival_->others) wanted.emplace_back(other.characterId, other.outfit);
    }
    for (const auto& who : wanted) {
      if (!ok_ || otherCharacters_.contains(who)) continue;
      online::Character& character = otherCharacters_[who];
      if (LoadCharacter(who.first, who.second, character, &why)) continue;
      log::Warn("SSX Online: {} rides without a figure: {}", who.first, why);
      character = {};
    }
    part_ = 3;
    if (ok_) {
      for (size_t p = 0; p <= guests_ && style_; ++p) {
        if (seats_[p].hud = style_->LoadHud(&why); !seats_[p].hud) break;
      }
      if (!seats_[0].hud) log::Warn("SSX Online: a plain race display, as the game's own can't be read: {}", why);
      if (style_ && Freeride() && course_.details) {
        why.clear();
        mapOf_ = course_.details;
        for (size_t p = 0; p <= guests_; ++p) {
          if (seats_[p].map = mapOf_->LoadMap(&why); !seats_[p].map) break;
        }
        if (!seats_[0].map && !why.empty()) log::Warn("SSX Online: the course's map can't be read: {}", why);
      }
      const double soundStart = platform::NowSeconds();
      if (style_) pictures_ = style_->LoadPictures();
      const std::string voice = online::VoiceOf(hasCharacter_ ? character_.id : characterId_, outfit_);
      sounds_ = style_ ? style_->LoadSounds(courseId_, voice, course_.details.get(), &why) : nullptr;
      if (sounds_) log::Info("SSX Online: sounds read in {:.0f} ms", (platform::NowSeconds() - soundStart) * 1000.0);
      else log::Warn("SSX Online: a silent race: {}", why);
      if (sounds_) {
        sounds_->SetPlayers(guests_ + 1);
        std::vector<std::string> riders{voice};
        for (const Other& other : others_) riders.push_back(online::VoiceOf(other.characterId, other.outfit));
        std::vector<bool> voiced(riders.size());
        for (const auto& content : contents_) {
          if (std::string_view(content->GameId()) == style_->GameId()) continue;
          why.clear();
          auto voices = content->LoadVoices(riders, !sounds_->Announces() && content.get() == ContentOf(courseId_) ? std::string_view(courseId_) : std::string_view(), &why);
          if (!why.empty()) log::Warn("SSX Online: riders without a voice: {}", why);
          if (!voices) continue;
          for (size_t i = 0; i < riders.size(); ++i) voiced[i] = voiced[i] || voices->Speaks(i);
          voices_.push_back(std::move(voices));
        }
        sounds_->SetVoiced(std::move(voiced));
      }
    }
    if (courseSounds.joinable()) courseSounds.join();
    part_ = 4;
    loaded_ = true;
  });
}

// A party's race can only be watched once it is left, and while the others load people press all kinds of buttons: it takes a
// second press, which isn't one of a row of quick ones.
void OnlineView::AskToLeave() {
  constexpr double kApart = 0.6, kWithin = 5.0;  // seconds
  const double now = platform::NowSeconds(), since = now - std::exchange(leavePressed_, now);
  if (party_ && !(since >= kApart && since <= kWithin)) {
    leaveAsked_ = leaveAsked_ || since > kWithin;
    return;
  }
  log::Info("SSX Online: this player leaves while it loads");
  leave_ = true;
}

bool OnlineView::DrawLoading(render::Canvas& canvas, Vec2 size, float dt) {
  if (!loading_ || !loading_->Reading()) shownFor_ += std::min(dt, 0.1f);
  if (!loading_) return false;
  constexpr float kLoadParts[] = {0.0f, 0.5f, 0.6f, 0.75f, 1.0f, 1.0f};  // the course, this player, the others, all else, done
  const auto part = static_cast<size_t>(part_.load());
  // It is full once all is ready, not before.
  const float most = Settles() ? static_cast<float>(std::min(shownFor_ / kLoadingShows, 1.0)) : 1.0f;
  return loading_->Draw(canvas, size, dt, std::min(kLoadParts[part], most), std::min(kLoadParts[part + 1], most), Validating() ? "Validating run" : Waiting() ? "Waiting for the others" : "", look_.hud);
}

const online::Content* OnlineView::ContentOf(std::string_view id) const {
  const std::string_view game = online::ContentGame(id);
  const auto found = std::find_if(contents_.begin(), contents_.end(), [&](const auto& c) { return game == c->GameId(); });
  return found != contents_.end() ? found->get() : nullptr;
}

bool OnlineView::LoadCharacter(const std::string& id, const std::string& outfit, online::Character& out, std::string* why) const {
  // Who picked nobody rides as whom the game that is played has for that.
  const std::string game = !id.empty() || !style_ ? std::string(online::ContentGame(id)) : style_->GameId();
  const online::Content* own = ContentOf(id.empty() ? game + "/" : id);
  if (!own) {
    if (why) *why = "their game isn't there";
    return false;
  }
  if (!own->LoadCharacter(id, outfit, out, why)) return false;
  online::RideOtherBoard(*own, out);  // while its bones are its own game's
  if (!(!style_ || game == style_->GameId() || style_->AdaptCharacter(out, why))) return false;
  if (const online::Content* there = ContentOf(courseId_)) {  // for the light there, whoever's rules they ride by
    online::Repaint(out.figure, own->PaintWhite(), there->PaintWhite());
    for (online::Figure& figure : out.simpler) online::Repaint(figure, own->PaintWhite(), there->PaintWhite());
  }
  return true;
}

OnlineView::~OnlineView() {
  if (loader_.joinable()) loader_.join();
  EndTape();
  if (!recordTo_.empty()) {
    const std::vector<u8> wav = EncodeWav({kSoundRate, 2, std::move(recorded_)});
    if (!platform::WriteFile(recordTo_, {reinterpret_cast<const char*>(wav.data()), wav.size()})) log::Error("{} can't be written", recordTo_);
  }
  for (auto* images : {&hudImages_, &mapImages_}) {
    for (render::CanvasImage& image : *images) render::DestroyCanvasImage(device_, image);
  }
}

std::vector<u32> OnlineView::PadsWithoutMenu(size_t player) const {
  std::vector<u32> pads;
  for (size_t i = 0; i < guests_; ++i) {
    if (const u32 pad = padOwners_.Guest(i); pad && i + 1 != player) pads.push_back(pad);
  }
  return pads;
}

OnlineView::Pad& OnlineView::FindPad(u32 id) {
  for (Pad& p : pads_) {
    if (p.id == id) return p;
  }
  pads_.push_back({});
  pads_.back().id = id;
  return pads_.back();
}

void OnlineView::OnEvent(const platform::Event& e) {
  using platform::EventType;
  using platform::GamepadButton;
  if (e.type == EventType::KeyDown && e.repeat) return;
  if (paused_ && (e.type == EventType::KeyDown || e.type == EventType::GamepadButtonDown || e.type == EventType::MouseButtonDown || e.type == EventType::MouseWheel)) return;  // the menu's
  // A guest's controller is nobody else's. It rides, and its Start asks for the menu, as does its going away.
  if (guests_ > 0 &&
      (e.type == EventType::GamepadButtonDown || e.type == EventType::GamepadButtonUp || e.type == EventType::GamepadAxisMotion || e.type == EventType::GamepadConnected || e.type == EventType::GamepadDisconnected)) {
    if (const size_t player = padOwners_.Of(e); player > 0) {
      others_[player - 1].guest->controls.OnEvent(e);
      AskInfo(e, others_[player - 1].guest->controls);
      OnGuestEvent(player, e);
      const bool asks = (e.type == EventType::GamepadButtonDown && e.gamepadButton == GamepadButton::Start) || (e.type == EventType::GamepadDisconnected && !paused_);
      if (asks && state_ == State::Showing && !waiting_) menu_ = true, menuPlayer_ = player;
      return;
    }
  }
  controls_.OnEvent(e);
  AskInfo(e, controls_);
  // At the finish: the buttons that jump, and that are where Back is in the games, or whatever the player has there. The arrows,
  // the d-pad and the usual ones choose there too, whatever they do in a race, so that nobody gets stuck. On a course's map the
  // upper button goes back as well, as it does in the games.
  using platform::PadInput;
  const bool accepts = controls_.Plays(e, PadInput::South), goesBack = controls_.Plays(e, PadInput::East), looksOn = controls_.Plays(e, PadInput::North);
  const bool shows = state_ == State::Showing && !waiting_ && !rehearsing_ && !(readying_ && party_);  // in a party a second press may come then
  switch (e.type) {
    case EventType::KeyDown:
    case EventType::KeyUp:
      if (e.key < platform::Key::Count) keys_[static_cast<size_t>(e.key)] = e.type == EventType::KeyDown;
      if (e.type == EventType::KeyDown && e.key == platform::Key::Escape) shows ? void(menu_ = true) : AskToLeave();
      if (e.type == EventType::KeyDown && e.key == platform::Key::Enter) again_ = true;
      if (e.type == EventType::KeyDown) {
        if (e.key == Key::Up || e.key == Key::W) Press(online::HudKey::Up);
        else if (e.key == Key::Down || e.key == Key::S) Press(online::HudKey::Down);
        else if (e.key == Key::Left) Press(online::HudKey::Left);
        else if (e.key == Key::Right) Press(online::HudKey::Right);
        else if (e.key == Key::Enter || accepts || (e.key == Key::Space && !goesBack)) Press(online::HudKey::Accept);
        else if (e.key == Key::Backspace || goesBack || (looksOn && MapUp())) Press(online::HudKey::Back);
        else if ((e.key == Key::C || looksOn) && seats_[0].watched) NextCamera();
      }
      break;
    case EventType::GamepadDisconnected:
      std::erase_if(pads_, [&](const Pad& p) { return p.id == e.gamepadId; });
      if (usedPad_ == e.gamepadId) usedPad_ = 0;
      break;
    case EventType::GamepadAxisMotion:
      if (constexpr float kMeant = 0.5f; std::abs(e.axisValue) > kMeant) usedPad_ = e.gamepadId;
      switch (e.gamepadAxis) {
        case platform::GamepadAxis::LeftX: FindPad(e.gamepadId).axes[0] = e.axisValue; break;
        case platform::GamepadAxis::LeftY: {
          Pad& pad = FindPad(e.gamepadId);
          pad.axes[1] = e.axisValue;
          const int leans = std::abs(e.axisValue) < (pad.leans ? 0.35f : 0.6f) ? 0 : e.axisValue < 0.0f ? -1 : 1;
          if (leans != pad.leans && leans != 0) Press(leans < 0 ? online::HudKey::Up : online::HudKey::Down);
          pad.leans = leans;
          break;
        }
        case platform::GamepadAxis::RightX: FindPad(e.gamepadId).axes[2] = e.axisValue; break;
        case platform::GamepadAxis::RightY: FindPad(e.gamepadId).axes[3] = e.axisValue; break;
        case platform::GamepadAxis::LeftTrigger: FindPad(e.gamepadId).axes[4] = e.axisValue; break;
        case platform::GamepadAxis::RightTrigger: FindPad(e.gamepadId).axes[5] = e.axisValue; break;
        default: break;
      }
      break;
    case EventType::GamepadButtonDown:
    case EventType::GamepadButtonUp: {
      const bool down = e.type == EventType::GamepadButtonDown;
      if (down) usedPad_ = e.gamepadId;
      if (const size_t button = static_cast<size_t>(e.gamepadButton); button < std::size(FindPad(e.gamepadId).down)) FindPad(e.gamepadId).down[button] = down;
      if (down && e.gamepadButton == GamepadButton::Start && shows) menu_ = true;
      if (down && e.gamepadButton == GamepadButton::East && !shows) AskToLeave();  // Start does nothing yet: it isn't a button to go back with
      if (down && accepts) again_ = true;
      if (down) {
        switch (e.gamepadButton) {
          case GamepadButton::DPadUp: Press(online::HudKey::Up); break;
          case GamepadButton::DPadDown: Press(online::HudKey::Down); break;
          case GamepadButton::DPadLeft: Press(online::HudKey::Left); break;
          case GamepadButton::DPadRight: Press(online::HudKey::Right); break;
          default:
            if (accepts || (e.gamepadButton == GamepadButton::South && !goesBack)) Press(online::HudKey::Accept);
            else if (goesBack || e.gamepadButton == GamepadButton::East || (looksOn && MapUp())) Press(online::HudKey::Back);
            else if (looksOn && seats_[0].watched) NextCamera();
            break;
        }
      }
      break;
    }
    case EventType::MouseButtonDown:
    case EventType::MouseButtonUp:
      if (e.mouseButton == platform::MouseButton::Left) looking_ = e.type == EventType::MouseButtonDown;
      mouse_ = Vec2(e.x, e.y);
      if (accepts) Press(online::HudKey::Accept);
      else if (goesBack) Press(online::HudKey::Back);
      break;
    case EventType::MouseMove:
      if (looking_) mouseMoved_ = mouseMoved_ + (Vec2(e.x, e.y) - mouse_);
      mouse_ = Vec2(e.x, e.y);
      break;
    default: break;
  }
}

std::vector<std::pair<u32, online::Riders::Motors>> OnlineView::Rumble() const {
  const bool goes = state_ == State::Showing && !paused_ && !Halted() && !watching_ && riders_;
  const auto of = [&](size_t player, bool through) { return goes && !through && !seats_[player].watched ? riders_->Rumble(player) : online::Riders::Motors{}; };
  std::vector<std::pair<u32, online::Riders::Motors>> all{{usedPad_, of(0, race_ && Phase() == online::RidePhase::Finished)}};
  for (size_t i = 0; i < guests_; ++i) all.emplace_back(padOwners_.Guest(i), of(i + 1, others_[i].race && others_[i].race->Phase() == online::RidePhase::Finished));
  return all;
}

// Tab and the right stick pressed in, which no game rides with; whoever gave them something else to do has that instead.
void OnlineView::AskInfo(const platform::Event& e, const PadTracker& by) {
  using platform::EventType;
  using platform::PadInput;
  const bool key = (e.type == EventType::KeyDown || e.type == EventType::KeyUp) && e.key == platform::Key::Tab;
  const bool button = (e.type == EventType::GamepadButtonDown || e.type == EventType::GamepadButtonUp) && e.gamepadButton == platform::GamepadButton::RightStick;
  if (!key && !button) return;
  if (e.type == EventType::KeyUp || e.type == EventType::GamepadButtonUp) {
    infoAsked_ = false;
    return;
  }
  for (size_t i = 0; i < static_cast<size_t>(PadInput::Count); ++i) {
    if (const PadInput input = static_cast<PadInput>(i); input != PadInput::RightStickPress && by.Plays(e, input)) return;
  }
  infoAsked_ = true;
}

bool OnlineView::InfoAsked() const {
  return infoAsked_ && state_ == State::Showing && !waiting_ && !rehearsing_ && !paused_ && !resultsUp_ && !MapUp() && race_;
}

launcher::RaceInfo OnlineView::Info() const {
  launcher::RaceInfo info{.gameId = style_->GameId(), .courseId = courseId_, .game = {}, .map = {}, .event = {}, .more = {}, .ranked = !Freeride(), .riders = {}};
  info.event = std::string(rules_.mirrored ? "Mirror " : "") + online::EventKindName(rules_.kind);
  if (rules_.kind == online::EventKind::Knockdown) info.pointsName = "Hits", info.pointsName2 = "Falls";
  if (watching_) info.more.push_back("Replay");
  for (const online::EventOption& o : style_->Options()) {
    if (!o.modifier) continue;
    const auto chosen = std::find_if(rules_.choices.begin(), rules_.choices.end(), [&](const auto& c) { return c.first == o.key; });
    if (chosen != rules_.choices.end() && chosen->second != o.standard) info.more.push_back(o.name);
  }
  if (!online::RidersCollide(rules_)) info.more.push_back("No rider collisions");
  if (!online::SharesCollectables(rules_)) info.more.push_back("Own collectables");
  if (!race_) return info;
  auto all = Standings();
  if (Freeride()) std::sort(all.begin(), all.end(), [](const Placed& a, const Placed& b) { return a.rider < b.rider; });
  for (const Placed& p : all) {
    launcher::RaceInfo::Rider r{.name = p.name, .characterId = p.me ? characterId_ : p.rider > 0 && p.rider <= others_.size() ? others_[p.rider - 1].characterId : std::string{}, .character = {},
                                .points = rules_.kind == online::EventKind::Knockdown ? std::to_string(online::Knocks::Of(p.points).hits) : std::to_string(p.points), .result = {}, .mine = p.me || (guests_ && p.rider <= guests_), .gone = !p.here || p.out};
    if (rules_.kind == online::EventKind::Knockdown) r.points2 = std::to_string(online::Knocks::Of(p.points).falls);
    r.result = !p.here ? "Left" : p.out ? "DNF" : p.time ? TimeText(*p.time) : std::format("{:.0f} m to go", p.left);
    if (const online::PartyMember* m = party_ && !watching_ && p.here && (p.me || (p.rider > 0 && p.rider <= others_.size())) ? party_->Find(p.me ? party_->Me() : others_[p.rider - 1].id) : nullptr; m && !m->computer) {
      r.online = true, r.signal = static_cast<launcher::PartyPlayer::Signal>(m->signal), r.ping = m->ping < 0.0f ? -1 : static_cast<int>(m->ping * 1000.0f + 0.5f);
    }
    info.riders.push_back(std::move(r));
  }
  return info;
}

void OnlineView::SetPaused(bool paused) {
  infoAsked_ = false;
  if (paused == paused_) return;
  paused_ = paused;
  Quieten();
}

void OnlineView::Quieten() {
  if (state_ != State::Showing || quiet_ == Halted()) return;
  quiet_ = Halted();
  if (sounds_) sounds_->Pause(quiet_, stage_);
  if (courseSounds_) courseSounds_->Pause(quiet_, stage_);
  for (const auto& voices : voices_) voices->Pause(quiet_, stage_);
}

std::vector<online::CourseMap::Page> OnlineView::MapPages(size_t player) const {
  if (player > guests_ || !seats_[player].map || state_ != State::Showing || readying_ || waiting_ || !race_ || MapUp(player)) return {};
  return seats_[player].map->Pages();
}

void OnlineView::OpenMap(const std::string& page, size_t player) {
  if (MapPages(player).empty()) return;
  Seat& seat = seats_[player];
  if (!seat.map->Open(page, riders_->State(player).board.offset)) return;
  seat.mapDue = 0.0, seat.mapSteps = 0;
  Quieten();
}

void OnlineView::StepMaps(float dt) {
  for (size_t p = 0; p <= guests_; ++p) StepMap(p, dt);
}

// The course's map, for as long as it is up.
void OnlineView::StepMap(size_t player, float dt) {
  if (!MapUp(player)) return;
  Seat& seat = seats_[player];
  online::CourseMap& map = *seat.map;
  constexpr double kMostAtOnce = 6.0;  // a hitch doesn't make it jump
  seat.mapDue = StepByStep() ? 1.0 : std::min(seat.mapDue + dt * 60.0, kMostAtOnce);
  for (; seat.mapDue >= 1.0 && map.Up(); seat.mapDue -= 1.0, ++seat.mapSteps) {
    for (const Held& h : player ? others_[player - 1].guest->script : script_) {
      if (seat.mapSteps < h.from || seat.mapSteps >= h.to) continue;
      for (const auto& [word, key] : {std::pair{"pick-up", online::HudKey::Up}, {"pick-down", online::HudKey::Down}, {"pick-accept", online::HudKey::Accept}, {"pick-back", online::HudKey::Back}}) {
        if (h.what == word) map.Press(key);
      }
    }
    map.Step();
    std::vector<i32> sounds;
    map.TakeSounds(sounds);
    const bool ofStyle = std::string_view(map.GameId()) == style_->GameId();
    for (const i32 sound : sounds) {
      if (ofStyle && sounds_) sounds_->Play(sound, stage_);
      else if (!ofStyle && courseSounds_) courseSounds_->Play(sound, stage_);
    }
    if (Halted()) RecordSound(1.0 / 60.0);  // no step of the ride does it
  }
  if (const std::optional<online::CourseMap::Place> place = map.TakePlace()) SetOffTo(player, place->at, place->direction);
  Quieten();
}

void OnlineView::Restart() {
  SetPaused(false);
  flying_ = false;
  if (riders_) ReadyRace();
}

online::FreeCameraInput OnlineView::ReadInput() const {
  const auto down = [&](Key key) { return keys_[static_cast<size_t>(key)] ? 1.0f : 0.0f; };
  online::FreeCameraInput in;
  in.forward = down(Key::W) - down(Key::S);
  in.right = down(Key::D) - down(Key::A);
  in.up = down(Key::E) - down(Key::Q);
  in.turnRight = down(Key::Right) - down(Key::Left);
  in.lookUp = down(Key::Up) - down(Key::Down);
  in.faster = down(Key::Space);
  for (const Pad& p : pads_) {
    in.forward -= Stick(p.axes[1]);
    in.right += Stick(p.axes[0]);
    in.up += p.axes[5] - p.axes[4];
    in.turnRight += Stick(p.axes[2]);
    in.lookUp -= Stick(p.axes[3]);
    if (p.down[static_cast<size_t>(platform::GamepadButton::South)] || p.down[static_cast<size_t>(platform::GamepadButton::RightShoulder)]) in.faster = 1.0f;
  }
  return in;
}

// What is held, on all of a player's controllers together and the keyboard, which stands in for one. The style knows what it means.
online::RideInput OnlineView::ReadRiding(const Driver& by) const {
  online::RideInput in;
  if (paused_ || by.onMap) return in;
  if (!by.script.empty()) {
    for (const Held& h : by.script) {
      if (steps_ < h.from || steps_ >= h.to) continue;
      if (h.what == "left") in.left.x -= 1.0f;
      else if (h.what == "right") in.left.x += 1.0f;
      else if (h.what == "up") in.left.y += 1.0f;
      else if (h.what == "down") in.left.y -= 1.0f;
      else if (h.what != "follow" && h.what != "race" && h.what != "fast" && h.what != "clock" && h.what != "again" && !h.what.starts_with("menu-") && !h.what.starts_with("map-") && !h.what.starts_with("pick-") && !h.what.starts_with("watch-") && !style_->Do(h.what, in) && steps_ == h.from) log::Warn("SSX Online: nothing in this game is called {}", h.what);
    }
    if (Scripted(by.script, "follow") && by.line) {
      const online::RiderState& me = by.state;
      const online::Vec3 way = by.line->Ahead(8.0f + online::Length(me.velocity) * 0.5f) - me.board.offset;
      const online::Vec3 going = online::Length(me.velocity) > 2.0f ? me.velocity : me.board.y;
      if (steps_ % 240 == 239 && online::Length(me.board.offset - by.followedFrom) < 5.0f && (!by.race || by.race->Phase() == online::RidePhase::Riding)) (void)style_->Do("reset", in);
      in.left.x = std::clamp(std::remainder(std::atan2(going.y, going.x) - std::atan2(way.y, way.x), 6.2831853f) * 2.5f, -1.0f, 1.0f);
      if (rules_.mirrored) in.left.x = -in.left.x;  // as a player sees it
    }
    return in;
  }
  const SsxPadState pad = by.controls.Together();
  if (style_ && style_->TakesWholeStick()) {
    in.left = WholeStick(pad.left_x, -pad.left_y);
    in.right = WholeStick(pad.right_x, -pad.right_y);
  } else {
    in.left = {Stick(pad.left_x), -Stick(pad.left_y)};
    in.right = {Stick(pad.right_x), -Stick(pad.right_y)};
  }
  in.leftTrigger = pad.left_trigger, in.rightTrigger = pad.right_trigger;
  constexpr std::pair<u32, PadButton> kButtons[] = {
      {SSX_PAD_SOUTH, PadButton::South}, {SSX_PAD_EAST, PadButton::East}, {SSX_PAD_WEST, PadButton::West}, {SSX_PAD_NORTH, PadButton::North},
      {SSX_PAD_LEFT_SHOULDER, PadButton::LeftShoulder}, {SSX_PAD_RIGHT_SHOULDER, PadButton::RightShoulder},
      {SSX_PAD_UP, PadButton::Up}, {SSX_PAD_DOWN, PadButton::Down}, {SSX_PAD_LEFT, PadButton::Left}, {SSX_PAD_RIGHT, PadButton::Right},
      {SSX_PAD_BACK, PadButton::Back}, {SSX_PAD_LEFT_STICK, PadButton::LeftStick}, {SSX_PAD_RIGHT_STICK, PadButton::RightStick}};
  for (const auto& [bit, button] : kButtons) {
    if (pad.buttons & bit) in.Press(button);
  }
  return in;
}

bool OnlineView::Scripted(const std::vector<Held>& script, std::string_view what) const {
  return std::any_of(script.begin(), script.end(), [&](const Held& h) { return h.what == what && steps_ >= h.from && steps_ < h.to; });
}

void OnlineView::SetVolumes(float music, float effects, float voice) {
  stage_.SetVolumes(music, effects, voice);
  musicHeard_ = music > 0.0f;
  if (state_ != State::Showing || (!sounds_ && !courseSounds_) || heard_ || !recordTo_.empty()) return;
  heard_ = true;
  output_ = platform::OpenAudioOutput(
      kSoundRate, 2, [](i16* frames, int count, void* user) { static_cast<audio::Stage*>(user)->Render(frames, count); }, &stage_);
}

void OnlineView::SetLook(const Look& look) {
  look_ = look;
  // Three and four players have a quarter of the screen each, where neither would be seen much, and the course and everybody
  // on it is drawn that many times: so it is always as far, and as fine, as the games have it.
  if (guests_ >= 2) look_.renderDistance = 1.0f, look_.fullRiderDetail = false;
  renderer_.SetRenderDistance(look_.renderDistance);
  for (Seat& seat : seats_) {
    if (seat.hud) seat.hud->SetLook(look.hud);
  }
  for (Seat& seat : seats_) {
    if (seat.map) seat.map->SetLook(look.hud);
  }
  if (riders_) riders_->SetRenderDistance(look_.renderDistance);
  if (sounds_ && state_ == State::Showing) sounds_->SetLook(look.hud);
}

std::vector<i32> OnlineView::AddFigures(const online::Character& character) {
  std::vector<i32> all;
  const auto add = [&](const online::Figure& figure) {
    const i32 number = renderer_.AddFigure(figure);
    if (number >= 0) all.push_back(number);
    return number >= 0;
  };
  if (!add(character.figure)) return all;
  for (const online::Figure& simpler : character.simpler) {
    if (simpler.intoBones.size() != character.figure.intoBones.size() || !add(simpler)) break;
  }
  return all;
}

// What is heard of a step, from where it is seen.
void OnlineView::Sound(const online::RiderState& now, online::RidePhase phase) {
  if (!sounds_ && !courseSounds_) return;
  const double step = style_->StepSeconds();
  othersHeard_.clear();
  for (size_t i = 0; i < others_.size(); ++i) othersHeard_.push_back(others_[i].Here() || !party_ ? &riders_->State(i + 1) : others_[i].known ? &others_[i].now : nullptr);
  i32 place = 0;  // at the finish, which is when it is heard
  i32 standing = 1;
  const bool one = fixedView_ || flying_;  // one picture, from where nobody is
  const online::CameraView ear = one ? View() : now.camera;
  playersHeard_.clear(), ears_.assign(1, ear);
  for (size_t p = 1; p <= guests_; ++p) {
    const auto& race = others_[p - 1].race;
    playersHeard_.push_back({.ear = one ? ear : riders_->State(p).camera, .phase = Phase(p), .done = race ? race->Done() : 0.0f});
    if (!one) ears_.push_back(playersHeard_.back().ear);
  }
  if (!others_.empty() && race_) {
    const auto all = Standings();
    for (size_t i = 0; i < all.size(); ++i) {
      const i32 at = static_cast<i32>(i) + 1;
      if (all[i].me) {
        standing = at;
        if (phase == online::RidePhase::Finished) place = at;
      } else if (all[i].rider > 0 && all[i].rider <= guests_) {
        online::SoundMoment::Player& player = playersHeard_[all[i].rider - 1];
        player.standing = at;
        if (player.phase == online::RidePhase::Finished) player.place = at;
      }
    }
  }
  if (sounds_) {
    online::SoundMoment moment{.rider = now, .ear = ear, .phase = phase, .starts = counted_ && race_,
                                     .clock = race_ ? race_->Clock() : steps_ * step, .step = static_cast<float>(step), .event = rules_.kind, .place = place,
                                     .others = othersHeard_, .players = playersHeard_, .leftAndRight = LeftAndRight(), .standing = standing, .done = race_ ? race_->Done() : 0.0f};
    if (const std::optional<size_t> whom = guests_ || one ? std::nullopt : seats_[0].watched; whom && *whom > 0 && *whom <= others_.size()) {
      const auto all = Standings();
      const auto at = std::find_if(all.begin(), all.end(), [&](const Placed& p) { return p.rider == *whom; });
      moment.watched = {.other = *whom - 1, .rides = StillRiding(*whom), .standing = at != all.end() ? static_cast<i32>(at - all.begin()) + 1 : 1};
    }
    for (const auto& voices : voices_) moment.talkedOver = moment.talkedOver || voices->Talks();
    const bool announcer = moment.talkedOver;
    sounds_->Step(moment, stage_);
    moment.talkedOver = sounds_->Talks();
    if (announcer != std::exchange(announcerTalks_, announcer)) log::Detail("SSX Online: the course's announcer {} at {:.2f} s", announcer ? "talks" : "is done", moment.clock);
    if (moment.talkedOver != std::exchange(djTalks_, moment.talkedOver)) log::Detail("SSX Online: the game's DJ {} at {:.2f} s", moment.talkedOver ? "talks" : "is done", moment.clock);
    const std::vector<online::Remark> remarks = sounds_->TakeRemarks();
    for (const online::Remark& r : remarks) log::Detail("SSX Online: rider {} has something to say ({}, {})", r.rider, static_cast<int>(r.kind), r.other);
    for (const auto& voices : voices_) voices->Step(remarks, moment, stage_);
  }
  if (courseSounds_) courseSounds_->Step(life_ ? life_->TakeNoises() : std::vector<online::LifeNoise>{}, ears_, stage_);
  RecordSound(step);
}

void OnlineView::RecordSound(double seconds) {
  if (recordTo_.empty()) return;
  recordDue_ += seconds * kSoundRate;
  const int frames = static_cast<int>(recordDue_);
  recordDue_ -= frames;
  recorded_.resize(recorded_.size() + static_cast<size_t>(frames) * 2);
  stage_.Render(recorded_.data() + recorded_.size() - static_cast<size_t>(frames) * 2, frames, true);
}

// Puts the riders at the start.
void OnlineView::ReadyRace() {
  EndTape();
  for (Seat& seat : seats_) {
    if (seat.map) seat.map->Close();
  }
  // In an order that is the same for all in a party; computer riders come after the player.
  const auto place = [&](net::PlayerId id) {
    return static_cast<size_t>(std::count_if(others_.begin(), others_.end(), [&](const Other& o) { return o.id < id; })) + (party_->Me() < id ? 1 : 0);
  };
  const online::Ghost::InParty* const was = PartyOfRun();
  const size_t count = was ? (rehearsing_ ? rival_->run : *check_).opponents.size() + 1 : others_.size() + 1;
  const auto [from, way] = StartOf(party_ ? place(party_->Me()) : was ? was->place : 0, count);
  if (party_) place_ = static_cast<u32>(place(party_->Me()));
  if (replay_) RewindTape();
  if (party_) {  // who was taken over on the way is somebody else's again at the start of a replay
    for (Other& other : others_) other.hosted = other.id >= online::Party::kFirstComputer && party_->MovesComputers();
  }
  setups_ = {{moves_, from, way, online::MovedBy::Player}};
  for (const Other& other : others_) {
    const auto [at, along] = StartOf(party_ ? place(other.id) : setups_.size(), count);
    setups_.push_back({other.moves, at, along, other.guest ? online::MovedBy::Player : other.Here() ? online::MovedBy::Computer : online::MovedBy::Elsewhere});
  }
  // Another race each time. A scripted ride is the same every time, and an earlier run has its own.
  if (party_) rules_.seed = party_->Seed();
  else if (!check_ && !rehearsing_ && script_.empty()) rules_.seed = std::random_device{}();
  log::Debug("SSX Online: the race's seed is {}", rules_.seed);
  // The last race goes first, with what was drawn and heard of it: a game may have its course open for one race at a time.
  renderer_.SetPicture(nullptr);
  othersHeard_.clear();
  riders_.reset();
  life_.reset();
  riders_ = style_->NewRiders(ground_, route_, courseId_, setups_, rules_);
  // A game may have room for fewer, and a ghost from somebody else can ask for any number.
  if (const size_t room = std::max<size_t>(riders_->Count(), 1); setups_.size() > room) {
    log::Warn("SSX Online: there is room for {} of {} riders", room, setups_.size());
    setups_.erase(setups_.begin() + static_cast<std::ptrdiff_t>(room), setups_.end());
    others_.erase(others_.begin() + static_cast<std::ptrdiff_t>(room - 1), others_.end());
  }
  // Where the riders' game doesn't, the course's own says what its things do.
  if (const online::CourseDetails* details = ground_.Details(); details && !StyleRunsCourse(*style_, details)) {
    life_ = details->NewLife(ground_, {.kind = rules_.kind, .riders = setups_.size(), .players = guests_ + 1, .courseId = courseId_, .route = &route_, .start = setups_[0].start, .direction = setups_[0].direction, .otherRules = std::string_view(details->GameId()) != style_->GameId(), .sharesCollectables = online::SharesCollectables(rules_)});
    for (size_t p = 0; p <= guests_ && life_; ++p) life_->Look(riders_->State(p).camera, look_.renderDistance, p);
  }
  riders_->SetControlLayout(layout_);
  riders_->Meet(life_.get());
  riders_->SetRenderDistance(look_.renderDistance);
  float metres = 0.0f;  // from the course's own start, whose place is the same on every machine
  if (route_.Known()) {
    online::Race way(route_, style_->StepSeconds());
    way.Start(start_, startDirection_, 0.0);
    metres = way.Whole();
  }
  limit_ = style_->TimeLimit(courseId_, rules_, metres);
  if (const online::CourseDetails* details = ground_.Details(); !limit_ && details && !StyleRunsCourse(*style_, details)) limit_ = details->TimeLimit(courseId_, rules_.kind);
  if (Freeride()) limit_.reset();
  if (party_) party_->SetTimeLimit(limit_);
  if (limit_) log::Info("SSX Online: {:.0f} seconds to ride", *limit_);
  for (Seat& seat : seats_) seat.watched.reset();
  settled_ = resultsUp_ = false;
  doneAt_.reset();
  before_ = shown_ = Me();
  for (size_t i = 0; i < others_.size(); ++i) {
    others_[i].known = others_[i].heardOf = false;
    if (others_[i].Here()) others_[i].before = others_[i].shown = riders_->State(i + 1);
  }
  thingsBefore_ = Things();
  race_.reset();
  stepsDue_ = 0.0;
  if (!Live()) time_ = kBeforeStart;
  ShowRiders();
  readying_ = true;
  waiting_ = false;
  drawn_ = calm_ = 0;
  readiedFor_ = 0.0;
  if (!rehearsing_ && seats_[0].hud) (void)HudImages(*seats_[0].hud);  // the first picture of the race would wait for them
}

// Down the course as time goes by, so that the graphics card has had all that is there before anybody rides past it.
std::optional<online::CameraView> OnlineView::LookAround() const {
  float whole = 0.0f;
  for (const online::RouteLine& way : route_.ways) whole += way.along.empty() ? 0.0f : way.along.back();
  if (!Settles() || drawn_ == 0 || readiedFor_ >= kLooksAround || whole <= 0.0f) return std::nullopt;
  float at = whole * static_cast<float>(readiedFor_ / kLooksAround);
  for (const online::RouteLine& way : route_.ways) {
    if (way.along.empty() || at > way.along.back()) {
      at -= way.along.empty() ? 0.0f : way.along.back();
      continue;
    }
    const size_t next = std::clamp<size_t>(static_cast<size_t>(std::upper_bound(way.along.begin(), way.along.end(), at) - way.along.begin()), 1, way.points.size() - 1);
    const online::Vec3 from = way.points[next - 1], ahead = way.points[next] - from;
    online::CameraView view = View();
    view.position = from + online::Vec3{0.0f, 0.0f, 3.0f};
    view.yaw = std::atan2(ahead.y, ahead.x);
    view.pitch = -0.2f, view.roll = 0.0f;
    return view;
  }
  return std::nullopt;
}

// Sets them off, behind a gate that opens after the countdown.
void OnlineView::StartRace() {
  stepsDue_ = 0.0;
  steps_ = 0;
  // Before the first step, which is all that a ghost counts from: it is the same race with or without. A party's clock has it already.
  settling_ = party_ || replay_ || rehearsing_ || StepByStep() || (check_ && !watching_) ? 0.0 : kSettles;
  bestNow_ = again_ = false;
  checkApart_ = 0.0f, checked_ = {}, ledOff_ = {};
  if (const online::Ghost* const by = rehearsing_ ? &rival_->run : watching_ ? check_.get() : nullptr) {
    led_ = !validating_ && by->riding != riding_;
    if (rehearsing_) rival_->old = led_;
  }
  for (size_t p = 0; p <= guests_ && p < setups_.size(); ++p) seats_[p].backSince = -1.0, seats_[p].offTo = {setups_[p].start, setups_[p].direction};
  counted_ = script_.empty() || party_ || check_ || rehearsing_ || Scripted("race");
  if (coming_ && coming_->ridden) rival_ = std::move(coming_);
  coming_.reset();
  run_.reset();
  if ((!party_ || Live()) && !spectates_ && !guests_ && online::KeepsRuns(rules_.kind) && !from_ && counted_ && !rehearsing_ && !watching_ && others_.size() <= online::kMostOpponentsKept) {
    run_ = std::make_unique<online::Ghost>();
    run_->gameId = style_->GameId(), run_->courseId = courseId_, run_->characterId = characterId_, run_->outfit = outfit_;
    for (const Other& other : others_) run_->opponents.push_back(other.characterId);
    run_->rules = rules_;
    run_->madeBy = kBuildVersion, run_->riding = riding_;
    run_->stepsPerSecond = static_cast<u32>(std::lround(1.0 / style_->StepSeconds()));
    if (!party_ && raceBest_ && look_.ghost && records_) coming_ = std::make_unique<Rival>();
  }
  line_ = std::make_unique<online::RouteFollower>(route_.lines);
  line_->Start(setups_[0].start, setups_[0].direction);
  const online::Ghost::InParty* const was = PartyOfRun();
  startedAt_ = replay_ ? replay_->tape.startedAt : party_ ? party_->Clock().value_or(0.0) : was ? was->startedAt : 0.0;
  if (run_ && party_) run_->party = online::Ghost::InParty{startedAt_, place_};
  clockSeen_ = clockShown_ = startedAt_;
  pace_ = {};
  if (!rehearsing_) {
    if (sounds_) sounds_->SetLook(look_.hud), sounds_->Begin(stage_);
    if (courseSounds_) courseSounds_->Begin(stage_);
    for (const auto& voices : voices_) voices->Begin(stage_);
    for (Seat& seat : seats_) {
      if (seat.hud) seat.hud->Begin();
    }
  }
  race_.reset();
  const double countdown = party_ || was ? -startedAt_ : counted_ ? style_->StartSeconds() : 0.0;
  const auto race = [&](const online::RiderSetup& who) {
    auto made = std::make_unique<online::Race>(route_, style_->StepSeconds());
    made->Start(who.start, who.direction, countdown);
    return made;
  };
  for (size_t i = 0; i < others_.size(); ++i) {
    Other& other = others_[i];
    if (!other.Here()) continue;
    other.race = route_.Known() ? race(setups_[i + 1]) : nullptr;
    if (!other.guest) continue;
    other.guest->leans = 0;
    other.guest->followedFrom = setups_[i + 1].start;
    other.guest->line = std::make_unique<online::RouteFollower>(route_.lines);
    other.guest->line->Start(setups_[i + 1].start, setups_[i + 1].direction);
  }
  if (route_.Known()) race_ = race(setups_[0]);
  checkpoints_ = race_ && limit_ && rules_.kind == online::EventKind::Slopestyle ? online::Checkpoints(route_, race_->Whole()) : online::Checkpoints();
  for (const auto& place : checkpoints_.Places()) log::Debug("SSX Online: a checkpoint {:.0f} m before the finish gives {:.0f} seconds", place.left, place.seconds);
  if (race_) {
    left_.Start(race_->Left());
    for (Other& other : others_) other.left.Start(other.race ? other.race->Left() : race_->Left());
  }
  StartTape();
}

// Whether a computer rider is this machine's from now on, as the player who had them is gone.
bool OnlineView::TakesOver(const Other& other) const {
  if (!party_ || spectates_ || !party_->MovesComputers() || other.Here() || other.id < online::Party::kFirstComputer) return false;
  const online::PartyMember* m = party_->Find(other.id);
  return m && m->here && !m->time;
}

// Before a step, which their machine would have made with them.
void OnlineView::TakeOver(size_t which, const online::RiderState* at) {
  Other& other = others_[which];
  const online::RiderSetup& from = setups_[which + 1];
  const online::PartyMember& m = *party_->Find(other.id);
  const double clock = RaceClock();
  const float left = at ? m.left : 0.0f;
  log::Info("SSX Online: {} rides on here, {:.0f} m before the finish", other.name.empty() ? other.characterId : other.name, left);
  Tape({.kind = online::Tape::Heard::Kind::Took});
  if (route_.Known()) {
    other.race = std::make_unique<online::Race>(route_, style_->StepSeconds());
    other.race->Start(from.start, from.direction, -clock);
    if (at) other.race->GoOn(at->board.offset, online::Length(at->velocity) > 1.0f ? online::Normalised(at->velocity) : at->board.y, clock, left);
  }
  riders_->TakeOver(which + 1, {.at = at, .points = m.points, .laps = online::LapsAfter(route_.laps, other.race ? other.race->Left() : 0.0f)});
  other.hosted = true;
  other.before = other.known && at ? *at : riders_->State(which + 1);
  other.known = false, other.stood.reset();
}

// The replay's party as it was when the race began.
void OnlineView::RewindTape() {
  const online::Ghost& run = replay_->run;
  playedParty_ = online::Party::Replay(replay_->tape, {.playId = run.gameId, .courseId = run.courseId, .choices = online::WriteChoices(run.rules.choices), .kind = run.rules.kind, .mirrored = run.rules.mirrored}, run.rules.seed, launcher::SanitizeUsername(run.player));
  party_ = playedParty_.get();
  played_ = ahead_ = 0;
  for (Other& other : others_) other.ahead = {};
  ownCamera_ = replayOver_ = false;
}

// What was heard before this step was made.
void OnlineView::PlayHeard() {
  using Kind = online::Tape::Heard::Kind;
  party_->SetClock(RaceClock() + style_->StepSeconds());
  const std::vector<online::Tape::Heard>& heard = replay_->tape.heard;
  for (; played_ < heard.size() && heard[played_].step <= static_cast<u32>(steps_); ++played_) {
    const online::Tape::Heard& h = heard[played_];
    if (h.kind == Kind::Watch) {
      if (!ownCamera_ && h.who <= others_.size()) LookAt(0, h.who ? std::optional<size_t>(h.who) : std::nullopt);
    } else if (h.kind == Kind::Camera) {
      if (!ownCamera_) riders_->NextCamera(0);
    } else {
      party_->Play(h);
    }
  }
  constexpr u32 kAhead = 60;  // steps
  for (; ahead_ < heard.size() && heard[ahead_].step <= static_cast<u32>(steps_) + kAhead; ++ahead_) {
    const online::Tape::Heard& h = heard[ahead_];
    if (h.kind != Kind::Word && h.kind != Kind::Links) continue;
    for (Other& other : others_) {
      if (other.Here() || other.id != h.who) continue;
      if (h.kind == Kind::Links) (void)other.ahead.AddLinks(h.data);
      else (void)other.ahead.Add(h.clock, h.clock, h.data);
    }
  }
}

void OnlineView::StartTape() {
  taping_.reset();
  tapeSize_ = 0, tapeDone_ = -1.0;
  if (!Live()) return;
  const bool keeps = keepReplay_ && !spectates_ && race_ && online::KeepsRuns(rules_.kind) && !from_ && !others_.empty() && others_.size() <= online::kMostOpponentsKept;
  if (!keeps) return party_->DropHeard();
  taping_ = std::make_unique<online::Replay>();
  online::Ghost& run = taping_->run;
  run.gameId = style_->GameId(), run.courseId = courseId_, run.characterId = characterId_, run.outfit = outfit_;
  run.rules = rules_;
  run.madeBy = kBuildVersion, run.riding = riding_;
  run.stepsPerSecond = static_cast<u32>(std::lround(1.0 / style_->StepSeconds()));
  run.when = static_cast<i64>(std::time(nullptr));
  if (const online::PartyMember* me = party_->Find(party_->Me())) run.player = me->name;
  online::Tape& tape = taping_->tape;
  tape.me = party_->Me(), tape.host = party_->IsHost(), tape.toFinish = party_->Room().toFinish, tape.startedAt = startedAt_;
  for (const Other& o : others_) {
    const online::PartyMember* m = party_->Find(o.id);  // without what is painted on their outfit, which was for that party alone
    tape.riders.push_back({.id = o.id, .name = o.name, .characterId = o.characterId, .outfit = m ? m->outfit : std::string(), .computer = o.id >= online::Party::kFirstComputer, .hosted = o.hosted});
  }
}

void OnlineView::Tape(online::Tape::Heard heard) {
  if (!taping_) return;
  heard.step = static_cast<u32>(steps_);
  tapeSize_ += heard.data.size() + 40;
  taping_->tape.heard.push_back(std::move(heard));
}

void OnlineView::TapeHeard() {
  for (online::Tape::Heard& h : party_->TakeHeard()) Tape(std::move(h));
}

// After each step. It goes on for a moment after everybody is through.
void OnlineView::TapeStep(const online::RideInput& input, u16 others) {
  constexpr double kRollsOut = 5.0;  // seconds
  if (!taping_) return;
  online::Ghost& run = taping_->run;
  if (run.layouts.empty() || run.layouts.back().second != layout_) run.layouts.emplace_back(static_cast<u32>(run.inputs.size()), layout_);
  run.Note(input, Me(), others);
  if (race_->Phase() != online::RidePhase::Finished || steps_ % 30 != 0) return;
  TapeResults();
  if (tapeSize_ > online::kLongestReplay || run.inputs.size() >= online::kLongestGhost) {
    log::Warn("SSX Online: the race got too long to be kept as a replay");
    taping_.reset();
    return party_->DropHeard();
  }
  if (!party_->AllDone()) return;
  if (tapeDone_ < 0.0) tapeDone_ = race_->Clock();
  if (race_->Clock() - tapeDone_ >= kRollsOut) EndTape();
}

void OnlineView::TapeResults() {
  taping_->results.clear();
  for (const Placed& p : Standings()) {
    if (taping_->results.size() > online::kMostOpponentsKept) break;
    taping_->results.push_back({.name = p.name, .characterId = p.rider ? others_[p.rider - 1].characterId : p.me ? characterId_ : std::string(), .me = p.me, .left = !p.here, .out = p.out, .time = p.time, .points = p.points});
  }
}

// Kept if this player was in it to the end, whether they finished or ran out of time. The party may be gone by now.
void OnlineView::EndTape() {
  const std::unique_ptr<online::Replay> tape = std::move(taping_);
  if (!tape || tape->results.empty() || !keepReplay_) return;
  keepReplay_(std::move(*tape));
}

void OnlineView::NextCamera() {
  ownCamera_ = true;
  Tape({.kind = online::Tape::Heard::Kind::Camera});
  riders_->NextCamera(0);
}

// Whose camera a player at this window has: none for their own.
void OnlineView::LookAt(size_t player, std::optional<size_t> whom) {
  Seat& seat = seats_[player];
  seat.watched = whom;
  seat.watchedSince = race_ ? race_->Clock() : 0.0;
  riders_->Watch(whom.value_or(player), player);
}

// Where the one in this place of so many sets off: where the course has it, with more rows behind (or before) if they don't all fit,
// or beside each other around its start.
std::pair<online::Vec3, online::Vec3> OnlineView::StartOf(size_t place, size_t count) const {
  if (count > 1 && !from_ && !starts_.empty()) {
    constexpr float kRow = 2.5f, kSteepest = 5.0f;  // m; from one row to the next the ground goes up or down no more than that
    const online::Course::Start& at = starts_[place % starts_.size()];
    const online::Vec3 next = online::Normalised({at.direction.x, at.direction.y, 0.0f}) * (startsAhead_ ? kRow : -kRow);
    online::Vec3 stands = at.place;
    for (size_t row = place / starts_.size(); row > 0; --row) stands = ground_.Onto(stands + next, kSteepest);
    return {stands, at.direction};
  }
  constexpr float kBetween = 1.6f, kBehind = 2.5f;  // m
  constexpr size_t kBeside = 6;  // then there are more rows, behind each other
  if (count > kBeside) {
    const size_t row = place / kBeside, last = (count - 1) / kBeside;
    const online::Vec3 forward = online::Normalised({startDirection_.x, startDirection_.y, 0.0f}), right = online::Normalised(online::Cross(startDirection_, {0, 0, 1}));
    online::Vec3 stands = start_ + right * ((static_cast<float>(place % kBeside) - static_cast<float>((row < last ? kBeside : count - last * kBeside) - 1) * 0.5f) * kBetween);
    for (size_t i = 0; i < row; ++i) stands = ground_.Onto(stands - forward * kBehind, 5.0f);
    return {stands, startDirection_};
  }
  const online::Vec3 aside = online::Normalised(online::Cross(startDirection_, {0, 0, 1}));
  return {start_ + aside * ((static_cast<float>(place) - static_cast<float>(count - 1) * 0.5f) * kBetween), startDirection_};
}

bool OnlineView::SetScript(const std::string& script, size_t player) {
  if (player > guests_) return false;
  std::vector<Held>& held = player ? others_[player - 1].guest->script : script_;
  for (size_t at = 0; at < script.size();) {
    const size_t end = std::min(script.find(',', at), script.size());
    const std::string item = script.substr(at, end - at);
    const size_t from = item.find('@'), to = item.find('-', from == std::string::npos ? 0 : from);
    if (from == std::string::npos || to == std::string::npos) return false;
    held.push_back({item.substr(0, from), std::atoi(item.c_str() + from + 1), std::atoi(item.c_str() + to + 1)});
    at = end + 1;
  }
  return !held.empty();
}

// What the course's own game makes of the step that everybody has just made.
void OnlineView::StepLife(online::RidePhase phase, float waits) {
  std::vector<online::LifeRider> all;
  const auto laps = [&](const online::Race* race, float left) { return online::LapsAfter(route_.laps, race ? race->Left() : left); };
  for (size_t i = 0; i <= others_.size(); ++i) {
    const Other* other = i > 0 ? &others_[i - 1] : nullptr;
    const bool elsewhere = other && !other->Here();
    if (elsewhere && !other->known) {
      all.emplace_back();
      continue;
    }
    const online::RiderState& r = elsewhere ? other->now : riders_->State(i);
    all.push_back({.known = true, .here = !elsewhere, .computer = other && other->Here() && !other->guest, .board = r.board, .bones = r.bones, .velocity = r.velocity, .inAir = r.inAir, .fallen = r.fallen, .gettingUp = r.gettingUp, .onRail = r.onRail, .flight = r.flight, .points = static_cast<u32>(r.points),
                   .lapsLeft = other ? laps(other->race.get(), other->left.Left()) : laps(race_.get(), 0.0f)});
  }
  // From where the last step has them: what a picture between two steps shows is another in every run.
  life_->Look(!rehearsing_ && (fixedView_ || flying_) ? View() : Me().camera, look_.renderDistance);
  for (size_t p = 1; p <= guests_; ++p) life_->Look(riders_->State(p).camera, look_.renderDistance, p);
  life_->Step(all, phase, waits);
  for (const online::LifeGift& gift : life_->TakeGifts()) {
    if (gift.kind != online::LifeGift::Kind::Push && gift.kind != online::LifeGift::Kind::Shift) {
      log::Detail("SSX Online: the course gives rider {} {} (kind {})", gift.rider, gift.amount, static_cast<int>(gift.kind));
    }
    if (gift.kind == online::LifeGift::Kind::Time) {  // every machine gets it at the same step of the course
      if (limit_ && gift.amount > 0.0f) *limit_ += gift.amount;
      if (limit_ && party_) party_->SetTimeLimit(limit_);
      if (!limit_) continue;  // whoever took it hears of it as well
    }
    riders_->Take(gift);
  }
}

// Whoever is the first of all at a checkpoint has its seconds for everybody. Each machine works that out for itself, from
// where it knows everybody to be.
void OnlineView::PassCheckpoints() {
  const auto at = [&](size_t rider, float left) {
    const float seconds = checkpoints_.Pass(left);
    if (seconds <= 0.0f) return;
    *limit_ += seconds;
    if (party_) party_->SetTimeLimit(limit_);
    if (!rehearsing_) log::Info("SSX Online: {} is the first at a checkpoint: {:.0f} seconds more, {:.0f} in all", rider == 0 ? std::string("the player") : others_[rider - 1].name, seconds, *limit_);
    riders_->Take({.kind = online::LifeGift::Kind::Checkpoint, .rider = rider, .amount = seconds});
  };
  const bool computers = style_->ComputersTakeCheckpoints();
  if (race_->Phase() == online::RidePhase::Riding) at(0, race_->Left());
  for (size_t i = 0; i < others_.size(); ++i) {
    const Other& other = others_[i];
    if (other.race) {
      if ((computers || other.guest) && other.race->Phase() != online::RidePhase::Waiting && !other.race->Out()) at(i + 1, other.race->Left());
    } else if (const online::PartyMember* m = party_ ? party_->Find(other.id) : nullptr; m && (computers || !m->computer) && m->races && (m->left > 0.0f || m->time)) {
      at(i + 1, m->left);  // 0 until there is word of them
    }
  }
}

// The rider moves in steps of the style's length, whatever the frame rate; what is drawn lies between two of them.
void OnlineView::Ride(float dt) {
  const double step = style_->StepSeconds();
  constexpr double kMostBehind = 0.1;  // seconds: after a hitch the ride goes on from there
  if (Live()) {  // by the clock they share, whatever happens here
    constexpr double kMostAtOnce = 60.0;
    const double clock = party_->Clock().value_or(0.0);
    clockShown_ += pace_.Step(clock - clockSeen_);
    clockSeen_ = clock;
    stepsDue_ = std::min((clockShown_ - RaceClock()) / step, kMostAtOnce);
    time_ = clockShown_ + kBeforeStart - dt;
  } else {
    if (settling_ > 0.0) settling_ -= std::min(dt, 0.1f), stepsDue_ = 0.0;
    else stepsDue_ = !StepByStep() ? std::min(stepsDue_ + dt / step, kMostBehind / step) : Scripted("fast") ? 20.0 : 1.0;
    if ((check_ && !watching_) || rehearsing_) stepsDue_ = 20.0;
    // By the steps and not the clock: what moves on the course is then where it was in every other run at the same step, however
    // long the course has shown and whatever pictures took.
    time_ = kBeforeStart + startedAt_ + (steps_ + stepsDue_) * step - dt;
  }
  const online::Ghost* const by = rehearsing_ ? &rival_->run : check_.get();  // whose input it is, if not the player's
  const auto mine = [&] { return online::Quantised(ReadRiding({script_, controls_, line_.get(), followedFrom_, Me(), race_.get(), MapUp()})); };
  online::RideInput input = flying_ ? online::RideInput{} : mine();
  for (; stepsDue_ >= 1.0; stepsDue_ -= 1.0, ++steps_) {
    before_ = Me();
    thingsBefore_ = Things();
    // In a party by the steps alone, to the last bit, so that a replay has the same.
    ground_.MoveTo(party_ || PartyOfRun() ? kBeforeStart + RaceClock() + step : time_ + dt - (stepsDue_ - 1.0) * step, step);
    if (taping_) TapeHeard();
    if (replay_) PlayHeard();
    if (replay_ && Scripted("watch-next")) WatchNext(0, 1);
    // Who only looks on has a rider as well, whom nobody sees: at the gate until it opens, and through from then on.
    const online::RidePhase phase = !spectates_ ? Phase() : steps_ == 0 || RaceClock() < 0.0 ? online::RidePhase::Waiting : online::RidePhase::Finished;
    if (spectates_ && race_ && phase == online::RidePhase::Finished && !race_->Out()) race_->Stop();
    if (!script_.empty()) input = mine();
    if (by) {
      input = by->InputAt(static_cast<size_t>(steps_));
      riders_->SetControlLayout(by->LayoutAt(static_cast<size_t>(steps_)));
    }
    input.phase = phase;
    input.waits = race_ ? static_cast<float>(race_->Countdown()) : 0.0f;
    std::vector<online::RideInput> inputs{input};
    for (size_t i = 0; i < others_.size(); ++i) {
      Other& other = others_[i];
      online::RideInput& in = inputs.emplace_back();
      if (const Other::Guest* const g = other.guest.get(); g && !flying_) in = online::Quantised(ReadRiding({g->script, g->controls, g->line.get(), g->followedFrom, riders_->State(i + 1), other.race.get(), MapUp(i + 1)}));
      in.phase = other.guest && Freeride() ? online::RidePhase::Riding : other.race ? other.race->Phase() : phase;
      in.waits = input.waits;
      if (other.Here()) {
        other.before = riders_->State(i + 1);
        continue;
      }
      const online::RiderState* const there = party_->RiderOf(other.id, &ground_, RaceClock() + step, phase == online::RidePhase::Finished);  // after this step, however many a picture takes; whole once this player only watches
      if (TakesOver(other)) {
        TakeOver(i, there ? there : other.heardOf ? &other.now : nullptr);
        in.phase = other.race ? other.race->Phase() : phase;
        continue;
      }
      riders_->Place(i + 1, there);
      if (there) {
        other.heardOf = true;
        other.before = other.known ? other.now : *there;
        other.now = *there;
        // A replay knows how they stood just then, which this player couldn't. Where they are stays as it was, as that is part of the race,
        // and so is how they stood for this player to all but the pictures: the course hears of it (StepLife) before it is put in.
        other.stood.reset();
        if (online::RiderState stood; replay_ && phase != online::RidePhase::Finished && other.ahead.Then(RaceClock() + step, stood)) {
          const online::Vec3 by = there->board.offset - stood.board.offset;
          stood.board.offset = there->board.offset;
          for (online::Placement& bone : stood.bones) bone.offset = bone.offset + by;
          if (stood.bones.size() == there->bones.size()) other.stood = std::move(stood);
        }
      }
      other.known = there != nullptr;
    }
    const auto numberOf = [&](net::PlayerId id) { return static_cast<size_t>(std::find_if(others_.begin(), others_.end(), [&](const Other& o) { return o.id == id; }) - others_.begin()) + 1; };
    if (party_) {
      for (online::Party::TakenBlow& blow : party_->TakeBlows()) {
        const size_t from = numberOf(blow.from), to = blow.to == party_->Me() ? 0 : numberOf(blow.to);
        if (from > others_.size() || to > others_.size()) continue;
        log::Detail("SSX Online: {} hit by {}", to ? others_[to - 1].name : "you", others_[from - 1].name);
        if (online::RidersCollide(rules_)) riders_->Receive({from, to, std::move(blow.what)});
      }
    }
    if (led_ && by) Lead(*by);
    riders_->Step(inputs);
    if (led_ && by) SeeLed(*by);
    if (wire_ && !rehearsing_ && race_ && race_->Clock() > 0.0 && race_->Phase() == online::RidePhase::Riding) {
      wire_->Step(0, Me(), race_->Clock(), ground_);
      for (size_t i = 0; i < others_.size(); ++i) {
        if (others_[i].Here() && others_[i].race && others_[i].race->Phase() == online::RidePhase::Riding) wire_->Step(i + 1, riders_->State(i + 1), race_->Clock(), ground_);
      }
    }
    u16 others = 0;
    if (run_ || rehearsing_ || check_ || taping_) {
      for (size_t i = 0; i < others_.size(); ++i) others = online::Ghost::SumOf(riders_->State(i + 1), others);
    }
    if (run_ && run_->inputs.size() < online::kLongestGhost) {
      if (run_->layouts.empty() || run_->layouts.back().second != layout_) run_->layouts.emplace_back(static_cast<u32>(run_->inputs.size()), layout_);
      run_->Note(inputs[0], Me(), others);
    } else {
      run_.reset();
    }
    if (rehearsing_) {
      Compare(rival_->run, rival_->compared, others);
      if (const auto apart = rival_->run.Apart(static_cast<size_t>(steps_), Me())) {
        rival_->apart = std::max(rival_->apart, *apart);
        if (*apart > kStillTheirs && !rival_->partedAt) rival_->partedAt = race_ ? std::max(race_->Clock(), 0.0) : 0.0;
        if (*apart > kStillTheirs && !validating_) rival_->old = led_ = true;
      }
      rival_->track.Keep(Me());
    } else if (coming_ && (run_ || coming_->ridden)) {
      constexpr float kRollsOut = 2.0f;  // seconds beyond the finish
      if (!race_ || race_->Clock() < race_->Time() + kRollsOut) coming_->track.Keep(Me());
    }
    if (!rehearsing_ && check_) {
      Compare(*check_, checked_, others);
      if (const auto apart = check_->Apart(static_cast<size_t>(steps_), Me()); apart && *apart > checkApart_) {
        if (checkApart_ == 0.0f) log::Detail("SSX Online: the ghost's replay first goes another way at step {}", steps_);
        checkApart_ = *apart;
        if (watching_ && checkApart_ > kStillTheirs) led_ = true;
      }
    }
    if (life_) StepLife(phase, input.waits);
    for (Other& other : others_) {
      if (other.stood) other.now.board = other.stood->board, other.now.bones = std::move(other.stood->bones), other.now.shapes = std::move(other.stood->shapes);
      other.stood.reset();
    }
    for (size_t i = 0; i < others_.size(); ++i) {
      if (others_[i].known) others_[i].now.details = riders_->State(i + 1).details;  // what there is to hear of them
    }
    for (const online::Blow& blow : riders_->TakeBlows()) {
      // Those of this machine's riders, on another's: the player's, and the computer riders it hosts.
      if (!party_ || blow.to < 1 || blow.to > others_.size() || others_[blow.to - 1].Here()) continue;
      if (blow.from != 0 && (blow.from > others_.size() || !others_[blow.from - 1].hosted)) continue;
      log::Detail("SSX Online: hit {}", others_[blow.to - 1].name);
      party_->SendBlow(others_[blow.to - 1].id, blow.what, blow.from ? others_[blow.from - 1].id : net::kNobody);
    }
    for (size_t i = 0; i < others_.size(); ++i) {
      if (!others_[i].race) continue;
      const online::RiderState& at = riders_->State(i + 1);
      const bool rode = others_[i].race->Phase() == online::RidePhase::Riding;
      others_[i].race->Step(at.board.offset, at.velocity, at.through);
      if (Other::Guest* const guest = others_[i].guest.get()) {
        if (steps_ % 240 == 0) guest->followedFrom = at.board.offset;
        if (!guest->script.empty()) guest->line->Step(at.board.offset, at.velocity, steps_ % 60 == 0);
        if (Freeride()) RideOn(i + 1);
      }
      if (!rode || others_[i].race->Phase() != online::RidePhase::Finished || others_[i].race->Out()) continue;
      if (rehearsing_ || Freeride()) continue;
      log::Info("SSX Online: {} finished in {}{}", others_[i].name, TimeText(others_[i].race->Time()), online::GoesByPoints(rules_.kind) ? " with " + online::PointsText(rules_.kind, at.points + at.pointsToCome) : "");
      if (others_[i].hosted) party_->Finish(others_[i].race->Time(), at.points + at.pointsToCome, others_[i].id);
    }
    if (race_ && limit_ && !checkpoints_.Places().empty()) PassCheckpoints();
    // Out of time: who hasn't finished a minute after the first is done, or within the event's limit.
    if (const std::optional<double> ends = EndsAt(); race_ && ((ends && race_->Clock() >= *ends) || (limit_ && race_->Clock() >= *limit_))) {
      for (Other& other : others_) {
        if (other.race) other.race->Stop();
      }
      if (race_->Phase() == online::RidePhase::Riding && !rehearsing_) log::Info("SSX Online: out of time");
      race_->Stop();
      if (race_->Out()) run_.reset();  // it isn't one of their runs then, as in Records
    }
    const online::RiderState& now = Me();
    if (race_) {
      if (race_->Phase() != online::RidePhase::Finished) toBeat_ = NowToBeat();
      race_->Step(now.board.offset, now.velocity, now.through);
      // A run of 0.0.7 or earlier has the points without those that came at the finish.
      const online::Ghost* const again = rehearsing_ ? &rival_->run : check_.get();
      const u32 points = now.points + (again && again->points == now.points ? 0 : now.pointsToCome);
      if (rehearsing_ && !rival_->finish && race_->Phase() == online::RidePhase::Finished && !race_->Out()) rival_->finish = {race_->Time(), points};
      if (spectates_) {}
      else if (Freeride()) RideOn(0);
      else if (phase == online::RidePhase::Riding && race_->Phase() == online::RidePhase::Finished && !race_->Out() && !rehearsing_) {
        if (others_.size() <= online::kMostOpponentsKept) {  // else it doesn't count as a best
          bestNow_ = best_ > 0.0 && race_->Time() < best_;
          if (bestNow_ || best_ == 0.0) best_ = race_->Time();
        }
        log::Info("SSX Online: finished in {} with {}", TimeText(race_->Time()), online::PointsText(rules_.kind, points));
        FinishRun(race_->Time(), points);
        if (records_ && !characterId_.empty() && others_.size() <= online::kMostOpponentsKept) {
          const online::BestRun run{courseId_, characterId_, rules_.kind, race_->Time(), points, std::string(style_->GameId()), run_ ? run_->when : static_cast<i64>(std::time(nullptr)), rules_.mirrored, riding_};
          const std::vector<online::BestRun> before = records_->Best(courseId_, rules_.kind, style_->GameId(), rules_.mirrored);
          if (const auto place = records_->Add(run)) {
            log::Info("SSX Online: your {} best on this course", *place + 1);
            KeepGhost(run, before);
            if (std::none_of(before.begin(), before.end(), [&](const online::BestRun& r) { return r.characterId == run.characterId && !online::Records::Better(run, r); })) {
              newBest_ = NewBest{online::GhostFileName(run), characterId_, *place == 0, run.kind, run.time, run.points};
            }
            if (!records_->Save()) log::Warn("SSX Online: the best runs can't be saved");
          }
        }
        run_.reset();
        if (party_) party_->Finish(race_->Time(), points);
      }
    }
    if (Rival* const kept = rehearsing_ ? rival_.get() : run_ || (coming_ && coming_->ridden) ? coming_.get() : nullptr; kept && race_ && kept->left.size() < kept->track.Steps()) {
      kept->left.push_back(race_->Left());
      const std::optional<online::RiderState> then = led_ && rehearsing_ ? rival_->run.At(static_cast<size_t>(steps_)) : std::nullopt;
      kept->points.push_back(then && !rival_->run.conditions.empty() ? then->points : now.points);
    }
    TapeStep(inputs[0], others);
    if (rehearsing_) continue;  // nobody sees or hears it
    if (race_) StepShownLeft();
    Sound(now, spectates_ && phase == online::RidePhase::Finished ? online::RidePhase::Riding : Phase());  // the race isn't over for who looks on
    hudSoundsHeard_.clear();
    if (online::Hud* const hud = seats_[0].hud.get(); hud && race_) {
      for (const auto& [word, key] : {std::pair{"menu-up", online::HudKey::Up}, {"menu-down", online::HudKey::Down}, {"menu-accept", online::HudKey::Accept}, {"menu-back", online::HudKey::Back}}) {
        if (Scripted(word)) Press(key);
      }
      if (seats_[0].watched && Scripted("camera")) NextCamera();
      hud->Step(Told(0, now));
      hudSounds_.clear();
      hud->TakeSounds(hudSounds_);
      if (sounds_) std::for_each(hudSounds_.begin(), hudSounds_.end(), [&](i32 sound) { sounds_->Play(sound, stage_); });
      hudSoundsHeard_ = hudSounds_;
    }
    for (size_t p = 1; p <= guests_ && !resultsUp_; ++p) {
      online::Hud* const hud = seats_[p].hud.get();
      if (!hud || !RaceOf(p)) continue;
      if (settled_ && !seats_[p].watched) continue;  // the first player's has the results: their finish stays up until then
      hud->Step(Told(p, riders_->State(p)));
      hudSounds_.clear();
      hud->TakeSounds(hudSounds_);
      for (const i32 sound : hudSounds_) {  // once for what all of them say, such as the countdown
        if (sounds_ && std::find(hudSoundsHeard_.begin(), hudSoundsHeard_.end(), sound) == hudSoundsHeard_.end()) sounds_->Play(sound, stage_);
      }
      hudSoundsHeard_.insert(hudSoundsHeard_.end(), hudSounds_.begin(), hudSounds_.end());
    }
    if (party_) party_->SendRider(now, RaceClock() + step, race_ ? race_->Left() : 0.0f);
    for (size_t i = 0; party_ && i < others_.size(); ++i) {
      if (others_[i].hosted) party_->SendRider(riders_->State(i + 1), RaceClock() + step, others_[i].race ? others_[i].race->Left() : 0.0f, others_[i].id);
    }
    if (steps_ % 240 == 0) followedFrom_ = now.board.offset;
    if (!script_.empty()) line_->Step(now.board.offset, now.velocity, steps_ % 60 == 0);
    if (!script_.empty() && steps_ % 60 == 0) {
      log::Info("SSX Online: step {}: at {:.2f} {:.2f} {:.2f}, {:.1f} km/h, {:.0f} m left{}", steps_, now.board.offset.x, now.board.offset.y,
                now.board.offset.z, online::Length(now.velocity) * 3.6f, race_ ? race_->Left() : 0.0f, now.onRail ? ", on a rail" : now.inAir ? ", in the air" : "");
      for (size_t i = 0; i < others_.size(); ++i) {
        if (!others_[i].race) continue;
        const online::RiderState& o = riders_->State(i + 1);
        log::Info("SSX Online:   {}: {:.1f} km/h, {:.0f} m left, at {:.0f} {:.0f} {:.0f}", others_[i].name, online::Length(o.velocity) * 3.6f, others_[i].race->Left(), o.board.offset.x, o.board.offset.y, o.board.offset.z);
      }
    }
  }
  if (rehearsing_) return;
  if (Live()) {
    if (!party_->AllDone()) doneAt_.reset();
    else if (!doneAt_) doneAt_ = RaceClock();
  }
  if (spectates_) LookOn();
  else if (!replay_) Spectate();
  else EndReplay();
  const auto between = [&](const online::RiderState& before, const online::RiderState& now) {
    online::RiderState out = !StepByStep() ? online::Between(before, now, static_cast<float>(std::clamp(stepsDue_, 0.0, 1.0))) : now;
    // Only of the pictures: what the riders' steps see stays as their game has it.
    if (look_.fieldOfView != 1.0f) out.camera.fieldOfView = 2.0f * std::atan(std::tan(out.camera.fieldOfView * 0.5f) * look_.fieldOfView);
    return out;
  };
  shown_ = between(before_, Me());
  for (size_t i = 0; i < others_.size(); ++i) {
    if (others_[i].Here()) others_[i].shown = between(others_[i].before, riders_->State(i + 1));
    else if (others_[i].known) others_[i].shown = between(others_[i].before, others_[i].now);
  }
  ShowRiders();
}

// A scripted ride makes one step a picture and is the same each time, unless it is told to go by the clock, as a player's does
// (`clock`): for how smooth that is.
bool OnlineView::StepByStep() const {
  return !script_.empty() && !Live() && std::none_of(script_.begin(), script_.end(), [this](const Held& h) { return h.what == "clock" && steps_ >= h.from; });
}

// How far what is drawn lies between the last two steps, 0 to 1. A scripted ride shows every step as it is.
float OnlineView::BetweenSteps() const {
  return StepByStep() ? 1.0f : static_cast<float>(std::clamp(stepsDue_, 0.0, 1.0));
}

// Gives the renderer everybody as this player is to see them.
void OnlineView::ShowRiders(size_t player) {
  const online::CameraView& eye = View(player);
  // On another game's course that knows best how its light gets to them.
  const auto lit = [&](size_t rider, const online::RiderState& r) {
    const online::RiderLit* there = life_ ? life_->Lit(rider) : nullptr;
    return there ? *there : online::RiderLit{r.sun, r.inside};
  };
  // Whether they may be in the picture, which is never wider than this for its height. What the snow covers of a rider takes a
  // while to find out, and there can be a hundred of them.
  const online::Vec3 ahead = eye.Forward(), right = eye.Right(), over = online::Cross(right, ahead);
  const float high = std::tan(eye.fieldOfView * 0.5f), wide = high * (Players() > 1 ? 8.0f : 4.0f);
  const auto inPicture = [&](const online::RiderState& r) {
    constexpr float kAround = 3.0f;  // m
    const online::Vec3 to = r.board.offset - eye.position;
    const float away = online::Dot(to, ahead);
    return around_ || (away > -kAround && std::abs(online::Dot(to, right)) < (away + kAround) * wide + kAround * 2.0f && std::abs(online::Dot(to, over)) < (away + kAround) * high + kAround * 2.0f);
  };
  const auto looks = [&](const std::vector<i32>& figures, const online::RiderState& r, size_t rider) {
    const online::RiderLit light = lit(rider, r);
    const size_t detail = look_.fullRiderDetail ? 0 : riders_->Detail(r.board.offset, eye);
    const i32 figure = figures.empty() ? -1 : figures[std::min(detail, figures.size() - 1)];
    return online::CourseFigure{.figure = figure, .bones = r.bones, .shapes = r.shapes, .sun = light.sun, .inside = light.inside, .seen = r.seen, .boardShadow = r.boardShadow.value_or(r.inAir ? 1.0f : 0.0f), .board = r.board, .covered = !r.onRail && inPicture(r) ? ground_.Covers(r.board) : std::nullopt};
  };
  // What riders throw up is worked out here for everybody, also for those whom another machine moves.
  const float back = !StepByStep() ? 1.0f - static_cast<float>(std::clamp(stepsDue_, 0.0, 1.0)) : 0.0f;
  const auto throws = [&](online::CourseFigure figure, size_t rider) {
    figure.spray = riders_->State(rider).spray;
    figure.sprayBack = back;
    figure.viewer = spectates_ || seats_[player].watched ? -1 : static_cast<i32>(player);
    figure.glow = riders_->State(rider).glow;
    return figure;
  };
  std::vector<online::CourseFigure> figures{throws(looks(figures_, shown_, 0), 0)};
  if (spectates_ || (player && online::FillsTheView(shown_, eye.position))) figures[0].shown = false;
  for (const Other& other : others_) {
    const online::RiderState* r = Seen(other);
    figures.push_back(r ? throws(looks(r->bones.size() == other.bones ? other.figures : std::vector<i32>{}, *r, figures.size()), figures.size()) : online::CourseFigure{.shown = false});
    if (r && figures.size() != player + 1 && online::FillsTheView(*r, eye.position)) figures.back().shown = false;
  }
  ShowRival(figures);
  renderer_.SetFigures(figures);
  renderer_.SetInside(lit(player, player ? others_[player - 1].shown : shown_).inside);
  if (!StepByStep()) online::Between(thingsBefore_, Things(), static_cast<float>(std::clamp(stepsDue_, 0.0, 1.0)), thingsShown_);
  renderer_.SetThings(!StepByStep() ? thingsShown_ : Things());
}

bool OnlineView::Verdict::Holds() const {
  return time && std::abs(*time - run.time) < 0.005 && points == run.points && !partedAt;
}

void OnlineView::Compare(const online::Ghost& run, Compared& to, u16 others) const {
  const bool had = to.check.Parted().has_value(), othersHad = to.check.OthersParted().has_value();
  to.check.Step(run, static_cast<size_t>(steps_), Me(), others);
  const double now = race_ ? std::max(race_->Clock(), 0.0) : 0.0;
  if (!had && to.check.Parted()) to.at = now;
  if (!othersHad && to.check.OthersParted()) to.othersAt = now;
}

void OnlineView::LogWhyOtherwise(const online::Ghost& run, const Compared& it) const {
  using Condition = online::Ghost::Condition;
  std::vector<std::string> lines;
  if (run.sums.empty()) return log::Detail("SSX Online: the run is from before they kept what is needed to say why");
  const auto parted = it.check.Parted(), othersParted = it.check.OthersParted();
  if (!parted && !othersParted) return;
  const auto in = [](const Condition& c) {
    return c.is & Condition::kPutBack ? "being put back" : c.is & Condition::kFallen ? "fallen" : c.is & Condition::kOnRail ? "on a rail" : c.is & Condition::kInAir ? "in the air" : "on the ground";
  };
  // How far their fronts or tops point apart, whichever is more.
  const auto turned = [](const online::Placement& a, const online::Placement& b) { return std::acos(std::clamp(std::min(Dot(a.y, b.y), Dot(a.z, b.z)), -1.0f, 1.0f)) * 57.29578f; };
  if (othersParted && (!parted || *othersParted <= *parted + online::Ghost::kMarkEvery)) lines.push_back(std::format("The computer riders were the first to go another way, by {}.", TimeText(it.othersAt)));
  if (parted) {
    // The first that can be seen to be otherwise, not only by the sum.
    const auto& all = it.check.Differences();
    const auto differs = [&](const online::GhostCheck::Difference& d) { return d.step >= *parted && (d.was.offset != d.is.offset || d.wasIn.velocity != d.isIn.velocity || d.wasIn.is != d.isIn.is || d.wasIn.points != d.isIn.points); };
    const auto first = std::find_if(all.begin(), all.end(), differs);
    std::string text = std::format("It is otherwise from {} on (step {})", TimeText(it.at), *parted);
    if (first != all.end()) {
      const float speed = Length(first->isIn.velocity - first->wasIn.velocity) * 3.6f;
      text += std::format(": {:.3f} m, {:.2f} km/h and {:.1f} degrees off", Length(first->is.offset - first->was.offset), speed, turned(first->was, first->is));
      text += first->wasIn.is != first->isIn.is ? std::format(", {} and not {} as it was", in(first->isIn), in(first->wasIn)) : std::format(", {}", in(first->isIn));
    }
    lines.push_back(text + ".");
  }
  if (run.party && !replay_) lines.push_back("It was ridden in a party, whose others aren't in the file.");
  if (!run.madeBy.empty() && run.madeBy != kBuildVersion) lines.push_back(std::format("It was ridden in version {}, and this is {}.", run.madeBy, std::string(kBuildVersion)));
  for (const std::string& line : lines) log::Detail("SSX Online: {}", line);
  for (const auto& d : it.check.Differences()) {
    const auto row = [&](const char* which, const online::Placement& at, const Condition& c) {
      log::Detail("SSX Online:   step {} {}: at {:.3f} {:.3f} {:.3f}, front {:.3f} {:.3f} {:.3f}, top {:.3f} {:.3f} {:.3f}, {:.3f} {:.3f} {:.3f} m/s, {}, {} points, doing {:x}, others {:04x}", d.step, which, at.offset.x, at.offset.y, at.offset.z,
                at.y.x, at.y.y, at.y.z, at.z.x, at.z.y, at.z.z, c.velocity.x, c.velocity.y, c.velocity.z, in(c), c.points, c.doing, c.others);
    };
    row("was", d.was, d.wasIn), row("is ", d.is, d.isIn);
  }
}

void OnlineView::Watch(online::Ghost run) {
  best_ = run.time;  // it is no new record
  check_ = std::make_unique<online::Ghost>(std::move(run));
  watching_ = true;
}

// Where the run was before this step; what they do in it is its input's. Not while either is being put back on the course.
void OnlineView::Lead(const online::Ghost& run) {
  std::optional<online::RiderState> was = steps_ > 0 ? run.At(static_cast<size_t>(steps_ - 1)) : std::nullopt;
  if (!was || !race_ || race_->Clock() <= 0.0 || was->fade > 0.0f || Me().fade > 0.0f) return;
  if (run.conditions.empty()) was->inAir = Me().inAir, was->onRail = Me().onRail;  // one from before that was kept
  riders_->Correct(0, online::CorrectionTo(Me(), *was));
}

// How well that goes, for the log.
void OnlineView::SeeLed(const online::Ghost& run) {
  const std::optional<online::RiderState> is = run.At(static_cast<size_t>(steps_));
  if (!is || is->fade > 0.0f) return;
  const float off = online::Length(Me().board.offset - is->board.offset);
  ledOff_.sum += off, ledOff_.most = std::max(ledOff_.most, off), ++ledOff_.steps;
  if (off <= 1.0f) return;
  if (ledOff_.far++ < 40) {
    log::Detail("SSX Online: led {:.2f} m off at step {}: {}{}{}{}, was {}{}{}", off, steps_, Me().fallen ? "fallen " : "", Me().inAir ? "in the air " : "", Me().onRail ? "on a rail " : "", Me().fade > 0.0f ? "put back" : "",
                is->fallen ? "fallen " : "", is->inAir ? "in the air " : "", is->onRail ? "on a rail" : "");
  }
}

void OnlineView::LogLed() const {
  if (ledOff_.steps) log::Detail("SSX Online: led for {} steps, {:.3f} m off on average, {:.2f} m at most, {} steps more than a metre", ledOff_.steps, ledOff_.sum / ledOff_.steps, ledOff_.most, ledOff_.far);
}

void OnlineView::SwapRival() {
  std::swap(others_, rival_->others);
  std::swap(rules_, rival_->run.rules);
  std::swap(moves_, rival_->moves);
  std::swap(party_, rival_->party);
}

// In short pieces, so that the window goes on being drawn.
void OnlineView::Rehearse() {
  constexpr double kAtOnce = 0.025, kRollsOut = 2.0;  // seconds: of each picture's time; and seen beyond the finish
  const size_t steps = rival_->run.inputs.size() + static_cast<size_t>(kRollsOut * rival_->run.stepsPerSecond);
  const double start = platform::NowSeconds();
  const auto done = [&] { return static_cast<size_t>(steps_) >= steps; };
  while (!done() && platform::NowSeconds() - start < kAtOnce) Ride(0.0f);
  rival_->took += platform::NowSeconds() - start;
  if (!done()) return;
  if (validating_) {
    verdict_ = Verdict{rival_->run, {}, 0, rival_->partedAt};
    LogWhyOtherwise(rival_->run, rival_->compared);
    if (rival_->finish) verdict_->time = rival_->finish->first, verdict_->points = rival_->finish->second;
    log::Info("SSX Online: the run of {} with {} points {}", TimeText(verdict_->run.time), verdict_->run.points, verdict_->Holds() ? "is valid" : "isn't valid");
    log::Detail("SSX Online: the run of {} with {} points {}: ridden again it {}{}", TimeText(verdict_->run.time), verdict_->run.points, verdict_->Holds() ? "is valid" : "isn't valid",
              verdict_->time ? std::format("finishes in {} with {}", TimeText(*verdict_->time), verdict_->points) : "doesn't finish",
              verdict_->partedAt ? std::format(", and goes another way after {:.1f} s", *verdict_->partedAt) : "");
    return;
  }
  const bool same = !rival_->old;
  if (same && race_ && race_->Phase() == online::RidePhase::Finished && !race_->Out()) rival_->run.time = race_->Time();  // whatever a file from somebody says
  if (!same && rival_->run.conditions.empty()) rival_->points.clear();  // not known on the way
  rival_->ridden = true;
  LogLed();
  log::Info("SSX Online: the ghost's run of {} was ridden again in {:.1f} s: {}", TimeText(rival_->run.time), rival_->took,
            same ? "it is the same" : std::format("it goes another way by itself, so it was led where it was (at most {:.2f} m off)", rival_->apart));
  SwapRival();
  rehearsing_ = led_ = false;
  ReadyRace();
}

double OnlineView::NowToBeat() const {
  if (rules_.kind != online::EventKind::TimeChallenge || watching_ || rehearsing_) return 0.0;
  return rival_ && rival_->ridden && look_.ghost ? rival_->run.time : best_;
}

// By where this player is on the course: when the ghost was there, or how many points it had.
OnlineView::Gap OnlineView::ToRival() const {
  constexpr double kFrom = 1.0;  // seconds: before that both have hardly moved
  if (!rival_ || !rival_->ridden || !look_.ghost || !race_ || seats_[0].watched || race_->Out() || race_->Clock() < kFrom || rival_->left.empty()) return {};
  const std::vector<float>& left = rival_->left;
  const size_t there = static_cast<size_t>(std::partition_point(left.begin(), left.end(), [&](float l) { return l > race_->Left(); }) - left.begin());
  if (there == left.size()) return {};
  const bool finished = race_->Phase() == online::RidePhase::Finished;
  if (rules_.kind == online::EventKind::Slopestyle) {
    if (there >= rival_->points.size()) return {};
    const i64 gap = static_cast<i64>(Me().points) - (finished ? rival_->run.points : rival_->points[there]);
    return {std::format("{:+}", gap), gap >= 0};
  }
  const double started = rival_->run.party ? -rival_->run.party->startedAt : counted_ ? style_->StartSeconds() : 0.0;
  const double then = std::max(static_cast<double>(there + 1) * style_->StepSeconds() - started, 0.0);
  const double gap = finished ? race_->Time() - rival_->run.time : race_->Clock() - then;
  if (finished) return {std::format("{:+.2f}", std::abs(gap) < 0.005 ? 0.0 : gap), gap <= 0.0, gap};
  return {std::abs(gap) < 0.05 ? "0.0" : std::format("{:+.1f}", gap), gap < 0.05, gap};
}

std::optional<online::RiderState> OnlineView::RivalNow() const {
  if (!rival_ || !rival_->ridden || readying_ || !look_.ghost || seats_[0].watched) return std::nullopt;
  // A party's race may begin a little into the countdown, and that of the run may have.
  const double now = party_ ? startedAt_ : -style_->StartSeconds(), then = rival_->run.party ? rival_->run.party->startedAt : -style_->StartSeconds();
  const double late = (now - then) / style_->StepSeconds();
  return rival_->track.At(static_cast<double>(steps_) - 2.0 + BetweenSteps() + late);
}

// Fainter where it is in the way of this player: 0 to 1.
float OnlineView::RivalSeen(const online::RiderState& ghost) const {
  constexpr float kNear = 1.0f, kFar = 4.0f;  // m from this player: gone, and as solid as it gets
  return std::clamp((online::Length(ghost.board.offset - shown_.board.offset) - kNear) / (kFar - kNear), 0.0f, 1.0f) * ghost.seen;
}

void OnlineView::ShowRival(std::vector<online::CourseFigure>& figures) const {
  constexpr float kSolid = 0.55f;
  const std::optional<online::RiderState> at = RivalNow();
  if (!at) return;
  const float seen = kSolid * RivalSeen(*at);
  if (seen <= 0.0f || online::FillsTheView(*at, View().position)) return;
  const size_t detail = look_.fullRiderDetail ? 0 : riders_->Detail(at->board.offset, View());
  const i32 figure = rival_->figures.empty() ? -1 : rival_->figures[std::min(detail, rival_->figures.size() - 1)];
  online::LightAround cold;  // the same from all sides, so that it is taken for nobody who is there
  cold.terms[0] = {0.45f, 0.8f, 1.0f};
  figures.push_back({.figure = figure, .bones = at->bones, .shapes = at->shapes, .seen = seen, .shadow = false, .board = at->board, .light = cold, .covered = !at->onRail ? ground_.Covers(at->board) : std::nullopt});
}

OnlineView::State OnlineView::Update(float dt) {
  controls_.Update(dt);
  for (size_t i = 0; i < guests_; ++i) others_[i].guest->controls.Update(dt);
  dt_ = !StepByStep() && !Live() ? static_cast<float>(pace_.Step(dt)) : dt;
  if (state_ == State::Loading && loaded_ && !(heldStill_ && party_)) {
    if (loader_.joinable()) loader_.join();
    if (ok_ && renderer_.SetCourse(course_)) {
      state_ = State::Showing;
      camera_.LookFrom(course_.start, course_.startDirection, course_.world);
      if (style_ && ground_.Count() > 0) {
        renderer_.SetSprayPictures(pictures_);
        pictures_.clear();
        figures_ = hasCharacter_ ? AddFigures(character_) : std::vector<i32>{};
        moves_ = !figures_.empty() ? character_.moves : nullptr;
        route_ = std::move(rules_.kind == online::EventKind::Slopestyle && course_.pointsRoute.Known() ? course_.pointsRoute : course_.route);
        start_ = course_.start;
        startDirection_ = course_.startDirection;
        starts_ = std::move(course_.starts), startsAhead_ = course_.startsAhead;
        if (from_) std::tie(start_, startDirection_) = *from_;
        for (const online::Course::Start& at : starts_) log::Detail("SSX Online: somebody sets off at {:.2f},{:.2f},{:.2f}", at.place.x, at.place.y, at.place.z);
        log::Debug("SSX Online: the start is at {:.2f},{:.2f},{:.2f}, towards {:.3f},{:.3f}", start_.x, start_.y, start_.z, startDirection_.x, startDirection_.y);
        if (!route_.Known()) log::Warn("SSX Online: {} has no way to its finish", courseId_);
        std::map<std::pair<std::string, std::string>, std::vector<i32>> figures;  // one for everybody who looks the same
        for (Other& other : others_) {
          const online::Character& character = otherCharacters_[{other.characterId, other.outfit}];
          const auto [at, added] = figures.try_emplace({other.characterId, other.outfit});
          if (added && !character.figure.vertices.empty()) at->second = AddFigures(character);
          other.figures = at->second;
          other.bones = character.figure.intoBones.size();
          other.moves = character.moves;
          if (other.name.empty()) other.name = character.name.empty() ? "Computer" : character.name;
        }
        if (rival_ && !from_) {
          const std::pair who{rival_->run.characterId, rival_->run.outfit};
          const online::Character& character = otherCharacters_[who];
          const auto [at, added] = figures.try_emplace(who);
          if (added && !character.figure.vertices.empty()) at->second = AddFigures(character);
          rival_->figures = at->second;
          rival_->moves = character.moves;
          for (Other& other : rival_->others) other.moves = otherCharacters_[{other.characterId, other.outfit}].moves;
          if (!replay_) SwapRival();  // else its race is this one, only to be validated
          rehearsing_ = true;
        } else {
          rival_.reset();
        }
        if (validating_ && !rehearsing_) {
          state_ = State::Failed;
          error_ = "This run can't be ridden here.";
          return state_;
        }
        ReadyRace();
        if (rehearsing_) readying_ = false, StartRace();
      } else {
        flying_ = true;
      }
    } else {
      state_ = State::Failed;
      if (error_.empty()) error_ = "The course can't be drawn.";
      log::Error("SSX Online: {}", error_);
    }
    courseName_ = course_.name, myName_ = !calledHere_.empty() ? calledHere_ : character_.name;
    if (hasCharacter_) characterId_ = character_.id;  // whom the event's game had for none
    course_ = {};  // the graphics card has it now
    character_ = {};
    otherCharacters_.clear();
  }
  if (rehearsing_) {
    Rehearse();
    return State::Loading;
  }
  if (Readying()) {
    // The first pictures have been seen to take from a third of a second to several. A race that had begun meanwhile would be
    // heard and, in a party, go on without being seen. So first some are made, until one takes no longer than it should.
    // Where the course is new the loading screen stays a while, for all that it takes: some are made from further down the
    // course, and then a number in a row have to be quick.
    constexpr int kFewest = 2, kMost = 20, kInARow = 15;
    constexpr float kQuick = 0.04f;    // seconds
    constexpr double kLongest = 8.0;  // seconds, for a computer that is never quick
    readiedFor_ += std::min(dt, 0.1f);
    around_ = LookAround();
    calm_ = dt > kQuick || around_ ? 0 : calm_ + 1;
    const bool slow = Settles() ? shownFor_ < kLoadingShows || around_ || (calm_ < kInARow && readiedFor_ < kLongest) || (!renderer_.HasAllDetail() && shownFor_ < kDetailWaits) : dt > kQuick && drawn_ < kMost;
    if (drawn_ < kFewest || slow || (held_ && Live())) return State::Loading;
    if (Settles()) log::Debug("SSX Online: ready after {:.1f} s of the loading screen, {:.1f} of them for the first pictures", shownFor_, readiedFor_);
    readying_ = settles_ = false;
    waiting_ = Live();
    if (spectates_) party_->LookOn();
    else if (Live()) party_->Loaded(style_->StartSeconds() + kSettles);
    else StartRace();
  }
  if (state_ == State::Showing && waiting_) {
    // The wait at the start is for the one whose game has the longest; until this one's begins there is nothing to see.
    if (const auto clock = party_->Clock(); !clock || *clock < -(style_->StartSeconds() + kSettles)) return State::Loading;
    waiting_ = false;
    StartRace();
  }
  if (state_ == State::Showing && (!paused_ || Live())) {
    if (!riders_) flying_ = true;
    if (again_ && !paused_ && !AtResults() && race_ && AllThrough() && race_->Clock() - race_->Time() > 1.0) RaceAgain();
    else if (Scripted("again") && race_ && AllThrough()) RaceAgain();
    again_ = false;
    if (seats_[0].hud) {
      switch (seats_[0].hud->TakeChoice()) {
        case online::HudChoice::None: break;
        case online::HudChoice::Again: RaceAgain(); break;
        case online::HudChoice::Lobby: lobby_ = true; break;
        case online::HudChoice::Leave: quit_ = true; break;
      }
    }
    if (readying_) return State::Loading;  // again
    StepMaps(dt);
    if (riders_ && !Halted()) Ride(dt_);
    if (flying_) {
      camera_.Update(ReadInput(), dt);
      camera_.Turn(mouseMoved_.x * kLookPerPixel, -mouseMoved_.y * kLookPerPixel);
    }
  }
  mouseMoved_ = {};
  return state_;
}

// Two have a half each, three and four a quarter.
Rect OnlineView::PartOf(size_t player, Vec2 size) const {
  if (Players() < 2) return Rect(0, 0, size.x, size.y);
  const bool wide = LeftAndRight(), high = Players() > 2 || !look_.sideBySide;
  const size_t column = wide ? player % 2 : 0, row = wide ? player / 2 : player;
  const float w = wide ? std::floor(size.x * 0.5f) : size.x, h = high ? std::floor(size.y * 0.5f) : size.y;
  return Rect(column ? w : 0.0f, row ? h : 0.0f, column ? size.x - w : w, row ? size.y - h : h);
}

// The quarter that three players leave: how everybody is doing.
void OnlineView::DrawBoard(render::Canvas& canvas, const ui::Theme& theme, const Rect& part) const {
  canvas.FillRect(part, Color(0.03f, 0.05f, 0.12f, 1));
  if (!race_) return;
  auto all = Standings();
  if (Freeride()) std::sort(all.begin(), all.end(), [](const Placed& a, const Placed& b) { return a.rider < b.rider; });
  const float s = part.h / 540.0f, left = part.x + 48.0f * s, right = part.x + part.w - 48.0f * s;
  const auto text = [&](render::FontId font, float px, float x, float y, float align, const std::string& what, Color colour) {
    canvas.DrawTextBaseline(font, px * s, Vec2(x - canvas.MeasureText(font, px * s, what) * align, y), colour, what);
  };
  const Color white(1, 1, 1, 1), dim(0.62f, 0.68f, 0.8f, 1), gold(1.0f, 0.82f, 0.25f, 1);
  text(theme.fontBold, 40, left, part.y + 64.0f * s, 0.0f, Freeride() ? "Riders" : "Standings", white);
  if (!Freeride()) text(theme.fontBold, 40, right, part.y + 64.0f * s, 1.0f, TimeText(race_->Clock()), white);
  // As many as there are, in the room there is.
  constexpr size_t kMost = 16;
  const size_t mine = static_cast<size_t>(std::find_if(all.begin(), all.end(), [](const Placed& p) { return p.me; }) - all.begin());
  const float row = std::min(52.0f, 400.0f / static_cast<float>(std::clamp<size_t>(all.size(), 1, kMost))), px = row * 0.6f;
  float top = 100.0f - row;
  for (const size_t i : launcher::RaceRows(all.size(), mine, kMost)) {
    top += row;
    const float y = part.y + (top + row * 0.7f) * s;
    const Color colour = all[i].rider < Players() ? gold : dim;  // those at this machine stand out
    if (!Freeride()) text(theme.fontBold, px, left, y, 0.0f, std::to_string(i + 1), colour);
    text(theme.fontSemiBold, px, left + (Freeride() ? 0.0f : 52.0f * s), y, 0.0f, all[i].name, colour);
    if (!Freeride()) text(theme.fontSemiBold, px, right, y, 1.0f, ResultOf(all[i]), colour);
  }
}

// A plain race display, until each part has the game's own (docs/plans/split-screen.md, step 5).
void OnlineView::DrawGuest(render::Canvas& canvas, const ui::Theme& theme, size_t player, const Rect& part) const {
  const Other& other = others_[player - 1];
  const float s = std::min(part.h / 540.0f, part.w / 960.0f);
  const auto text = [&](float px, Vec2 at, float align, const std::string& what) {
    at.x -= canvas.MeasureText(theme.fontBold, px * s, what) * align;
    canvas.DrawTextBaseline(theme.fontBold, px * s, at + Vec2(2.0f * s, 2.0f * s), Color(0, 0, 0, 0.55f), what);
    canvas.DrawTextBaseline(theme.fontBold, px * s, at, Color(1, 1, 1, 1), what);
  };
  const auto all = Standings();
  size_t place = 0;
  while (place < all.size() && all[place].rider != player) ++place;
  const bool points = online::GoesByPoints(rules_.kind);
  if (!Freeride() && place < all.size()) text(48, Vec2(part.x + 40.0f * s, part.y + 64.0f * s), 0.0f, std::format("{} / {}", place + 1, all.size()));
  if (points) text(34, Vec2(part.x + 40.0f * s, part.y + 104.0f * s), 0.0f, rules_.kind == online::EventKind::Slopestyle ? std::to_string(riders_->State(player).points) : online::PointsText(rules_.kind, riders_->State(player).points));
  if (other.race && other.race->Phase() == online::RidePhase::Finished && !Freeride()) {
    text(60, Vec2(part.x + part.w * 0.5f, part.y + part.h * 0.45f), 0.5f, other.race->Out() ? "Out of time" : "Finish  " + TimeText(other.race->Time()));
    return;
  }
  if (other.race) text(40, Vec2(part.x + part.w - 40.0f * s, part.y + 60.0f * s), 1.0f, TimeText(other.race->Time()));
  text(44, Vec2(part.x + part.w - 40.0f * s, part.y + part.h - 36.0f * s), 1.0f,
       std::format("{:.0f} {}", online::Length(other.shown.velocity) * (look_.metricSpeed ? 3.6f : 2.236936f), look_.metricSpeed ? "km/h" : "mph"));
}

void OnlineView::DrawOverlay(render::Canvas& canvas, const ui::Theme& theme, Vec2 size) {
  if (state_ != State::Showing) return;
  const Vec2 whole = size;
  if (Players() > 1) {  // the first player's part is the first one, so that all below fits into it
    for (size_t p = 1; p < Players(); ++p) {
      const Rect part = PartOf(p, whole);
      if (const float fade = others_[p - 1].shown.fade; style_ && fade > 0.0f) {
        const online::Vec3 colour = style_->FadesTo().colour;
        canvas.FillRect(part, Color(colour.x, colour.y, colour.z, fade));
      }
      if (resultsUp_ || !race_) continue;
      if (MapUp(p)) DrawMap(canvas, p, part);
      else if (seats_[p].hud) DrawHud(canvas, p, part, {});
      else DrawGuest(canvas, theme, p, part);
    }
    if (Players() == 3) DrawBoard(canvas, theme, PartOf(3, whole));
    const Rect first = PartOf(0, whole);
    if (first.h < whole.y) canvas.FillRect(Rect(0, first.h - 1.0f, whole.x, 2.0f), Color(0, 0, 0, 1));
    if (first.w < whole.x) canvas.FillRect(Rect(first.w - 1.0f, 0, 2.0f, whole.y), Color(0, 0, 0, 1));
    if (!resultsUp_) size = Vec2(first.w, first.h);
  }
  const online::Style::Fade fade = style_ ? style_->FadesTo() : online::Style::Fade{};
  const auto fades = [&](bool overHud) {
    if (overHud == fade.overHud && !flying_ && !fixedView_ && shown_.fade > 0.0f) canvas.FillRect(Rect(0, 0, size.x, size.y), Color(fade.colour.x, fade.colour.y, fade.colour.z, shown_.fade));
  };
  fades(false);
  const bool racing = !flying_ && !fixedView_ && race_;
  if (MapUp()) {
    DrawMap(canvas, 0, Rect(0, 0, size.x, size.y));
    fades(true);
    return;
  }
  DrawNames(canvas, theme, size);
  const Seat& mine = seats_[0];
  if (racing && mine.hud) {
    std::vector<std::string> lines;
    if (spectates_) {
      constexpr double kSaid = 10.0;  // seconds
      // Whom, the display says itself, but for a freeride.
      if (doneAt_) lines = {WhatNow()};
      else if (mine.watched && Freeride()) lines = {"Watching " + others_[*mine.watched - 1].name};
      if (!doneAt_ && others_.size() > 1 && (RaceClock() - startedAt_) < kSaid) lines.push_back(pads_.empty() ? "Left and Right: next rider" : "D-pad left and right: next rider");
    } else if (mine.watched) {
      if (!mine.hud->ShowsResults() || Phase() != online::RidePhase::Finished) lines = {std::format("{}Watching {}", replay_ ? "Replay - " : "", others_[*mine.watched - 1].name)};
    } else if (Phase() == online::RidePhase::Finished && !mine.hud->ShowsResults()) lines = {WhatNow()};
    else if (const std::string number = watching_ ? online::VersionNumber(check_->madeBy) : ""; watching_ && Phase() != online::RidePhase::Finished) lines = {(check_->player.empty() ? "Replay" : "Replay of " + check_->player) + (check_->riding != riding_ ? std::format(" - {}, from its saved positions", number.empty() ? "Old version" : "Version " + number) : std::string(led_ ? " - From its saved positions" : ""))};
    constexpr double kSaid = 10.0;  // seconds
    if (replay_ && race_->Clock() < kSaid && !others_.empty()) lines.push_back(pads_.empty() ? "Left and Right arrows: watch somebody else" : "D-pad left and right: watch somebody else");
    DrawHud(canvas, 0, Rect(0, 0, size.x, size.y), std::move(lines));
  } else if (racing) {
    DrawRace(canvas, theme, size);
  }
  fades(true);
  if (racing && !others_.empty() && Players() != 3 && !spectates_ && !(mine.hud && mine.hud->ShowsResults()) && Phase() == online::RidePhase::Finished) DrawStandings(canvas, theme, size);
}

void OnlineView::SetRecords(online::Records* records) {
  // A game with modifiers is another game: its runs are neither held against the best nor kept.
  records_ = online::Modified(style_->Options(), rules_.choices) ? nullptr : records;
  if (!records_ || (rules_.kind != online::EventKind::Race && rules_.kind != online::EventKind::TimeChallenge)) return;
  for (const online::BestRun& run : records_->Best(courseId_, rules_.kind, style_->GameId(), rules_.mirrored)) best_ = best_ > 0.0 ? std::min(best_, run.time) : run.time;
}

bool OnlineView::NextRound() {
  if (!party_ || spectates_ || state_ != State::Showing || !riders_ || party_->Event().courseId != courseId_) return false;
  size_t found = 0;
  for (const online::PartyMember& m : party_->Members()) {
    if (!m.races || m.id == party_->Me()) continue;
    ++found;
    if (std::none_of(others_.begin(), others_.end(), [&](const Other& o) { return o.id == m.id && o.characterId == m.characterId && o.outfit == m.shown; })) return false;
  }
  if (found != others_.size()) return false;
  again_ = false;
  if (loading_) loading_->Hide();  // up again, until everybody is ready
  settles_ = true, shownFor_ = 0.0;
  ReadyRace();
  return true;
}

void OnlineView::RaceAgain() {
  if (spectates_) return;
  if (!Live()) ReadyRace();
  else if (WaitsFor().empty()) party_->Start(online::Party::Who::Ready);  // who came in meanwhile and isn't ready is in the next one
}

// The winner or a vote decides what comes next, rather than the host with another go at the same.
bool OnlineView::NextInLobby() const {
  if (party_ && party_->Room().server) return true;  // which sends everybody there
  return party_ && (party_->Room().nextPlay != online::NextPick::Host || party_->Room().nextCourse != online::NextPick::Host) && std::count_if(party_->Members().begin(), party_->Members().end(), [](const online::PartyMember& m) { return !m.computer; }) > 1;
}

std::string OnlineView::WaitsFor() const {
  if (replay_) return {};
  if (party_ ? !party_->AllDone() : guests_ && !AllThrough()) return "The others are still riding";
  if (party_ && party_->Room().server) return std::format("Back to the lobby in {:.0f} s", std::clamp(std::ceil(online::Party::kRoomShows - (RaceClock() - doneAt_.value_or(RaceClock()))), 0.0, online::Party::kRoomShows));
  if (spectates_) return "Back to the lobby in a moment";
  if (NextInLobby()) return party_->IsHost() ? "The next map is chosen in the lobby" : "On to the lobby once the host goes there";
  if (party_ && !party_->IsHost()) return "Waiting for the host";
  if (party_ && !party_->CanStart(online::Party::Who::Ready)) return "It can't be started now";
  return {};
}

std::string OnlineView::WhatNow() const {
  const bool pad = !pads_.empty();
  if (watching_) return (pad ? "A to watch again  \xC2\xB7  Start for the menu" : "Enter to watch again  \xC2\xB7  Esc for the menu");
  const std::string menu = pad ? "Start for the menu" : "Esc for the menu";
  if (const std::string waits = WaitsFor(); !waits.empty()) return waits + "  \xC2\xB7  " + menu;
  return (pad ? "A to race again  \xC2\xB7  " : "Enter to race again  \xC2\xB7  ") + menu;
}

// Who is who, over the others' heads: smaller the further away, and nothing for those who are far off, or behind something
// if the player wants it so.
void OnlineView::DrawNames(render::Canvas& canvas, const ui::Theme& theme, Vec2 size) {
  if (!party_ && !rival_) return;
  const online::CameraView& view = View();
  const online::Vec3 right = view.Right(), forward = view.Forward(), up = online::Cross(right, forward);
  const float away = size.y * 0.5f / std::tan(view.fieldOfView * 0.5f);  // pixels for a metre a metre off
  const online::Hud* const hud = seats_[0].hud.get();  // in the letters of the game that is played
  const HudFit fit(size);
  // `nameSeen` is 0 while they are behind something, if names don't show through.
  const auto tag = [&](const std::string& name, const online::RiderState* r, float& nameSeen, float strength, float smaller = 1.0f) {
    constexpr float kOverHead = 0.45f, kTall = 1.8f, kFar = 150.0f;  // m
    // Over whatever of them is highest, crouched or upside down.
    online::Vec3 top = r->board.offset + online::Vec3{0, 0, kTall};
    if (!r->bones.empty()) {
      top = {0, 0, r->bones[0].offset.z};
      for (const online::Placement& bone : r->bones) {
        top.x += bone.offset.x / static_cast<float>(r->bones.size());
        top.y += bone.offset.y / static_cast<float>(r->bones.size());
        top.z = std::max(top.z, bone.offset.z);
      }
    }
    const online::Vec3 to = top + online::Vec3{0, 0, kOverHead} - view.position;
    const float depth = online::Dot(to, forward);
    if (depth < 1.0f || depth > kFar) return;
    if (look_.namesShowThrough) {
      nameSeen = 1.0f;
    } else {
      // To their head rather than the name above it, which would be seen over a ridge before they are.
      constexpr float kFades = 0.15f;  // s
      const float change = dt_ / kFades;
      nameSeen = std::clamp(nameSeen + (Hidden(view.position, top) ? -change : change), 0.0f, 1.0f);
      if (nameSeen <= 0.0f) return;
    }
    const Vec2 at(size.x * 0.5f + online::Dot(to, right) * (rules_.mirrored ? -away : away) / depth, size.y * 0.5f - online::Dot(to, up) * away / depth);
    const float px = std::clamp(30.0f * 12.0f / depth, 17.0f, 34.0f) * smaller * size.y / 1080.0f, seen = std::clamp((kFar - depth) / 40.0f, 0.0f, 1.0f) * nameSeen * strength;
    hudQuads_.clear();
    if (hud && hud->Name(name, Vec2((at.x - fit.left) / fit.scale, (at.y - fit.top) / fit.scale), px / fit.scale, hudQuads_)) {
      for (online::HudQuad& q : hudQuads_) q.colour.a *= seen;
      return DrawHudQuads(canvas, fit, hudQuads_, HudImages(*hud), buttons_);
    }
    const float x = at.x - canvas.MeasureText(theme.fontBold, px, name) * 0.5f;
    canvas.DrawTextBaseline(theme.fontBold, px, Vec2(x + px * 0.07f, at.y + px * 0.07f), Color(0, 0, 0, 0.6f * seen), name);
    canvas.DrawTextBaseline(theme.fontBold, px, Vec2(x, at.y), Color(1, 1, 1, seen), name);
  };
  for (Other& other : others_) {
    // As they are drawn. Asking the party anew would change what it guesses next, which a replay couldn't repeat.
    if (const online::RiderState* r = party_ ? Seen(other) : nullptr) {
      tag(other.name, r, other.nameSeen, 1.0f);
    }
  }
  if (const std::optional<online::RiderState> ghost = RivalNow(); ghost && race_) {
    const std::string result = rules_.kind == online::EventKind::Slopestyle ? std::to_string(rival_->run.points) : TimeText(rival_->run.time);
    const bool aged = rival_->old && (!rival_->run.party || rival_->run.riding != riding_);  // one from a party is led for want of the others
    const std::string number = online::VersionNumber(rival_->run.madeBy);
    constexpr float kGhost = 0.7f;  // more words than a name, and less to look at than those who are there
    tag((aged ? number.empty() || rival_->run.riding == riding_ ? "Old ghost  " : "Version " + number + " ghost  " : rival_->run.player.empty() ? "Ghost  " : rival_->run.player + "'s ghost  ") + result, &*ghost, rival_->nameSeen, RivalSeen(*ghost), kGhost);
  }
}

// This player is through: their run is complete.
void OnlineView::FinishRun(double time, u32 points) {
  LogLed();
  if (wire_) wire_->Log();
  if (check_) {
    const bool same = time == check_->time && points == check_->points && checkApart_ == 0.0f;
    if (!watching_) log::Info("SSX Online: the ghost's replay {}: {} with {} points, the run {} with {}; at most {:.4f} m apart", same ? "is the same" : "is another", TimeText(time), points,
              TimeText(check_->time), check_->points, checkApart_);
    LogWhyOtherwise(*check_, checked_);
  }
  if (!run_) return;
  run_->time = time, run_->points = points, run_->when = static_cast<i64>(std::time(nullptr));
  if (!ghostTo_.empty()) {
    const std::vector<u8> file = online::WriteGhost(*run_);
    if (platform::WriteFile(ghostTo_, {reinterpret_cast<const char*>(file.data()), file.size()})) log::Info("SSX Online: the ghost, {} steps in {} bytes, is in {}", run_->inputs.size(), file.size(), ghostTo_);
    else log::Warn("SSX Online: the ghost can't be written to {}", ghostTo_);
  }
}

// What it takes to ride a party's run again just as it was, for the leaderboards.
void OnlineView::KeepRace(const std::string& path) const {
  if (!keepsRaces_ || !taping_ || !run_ || tapeSize_ > online::kLongestRace) return;
  online::Replay race{.run = *run_, .tape = taping_->tape, .results = {}};
  for (online::Tape::Rider& r : race.tape.riders) r.name.clear();
  const std::vector<u8> file = online::WriteReplay(race);
  if (file.size() > online::kLongestRace) return;
  if (!platform::WriteFile(path, {reinterpret_cast<const char*>(file.data()), file.size()})) return log::Warn("SSX Online: the race can't be written to {}", path);
  log::Info("SSX Online: its race is kept beside it until it is sent, {} bytes", file.size());
}

// Its ghost beside those of the other runs that are kept, without that of the one it has pushed out.
void OnlineView::KeepGhost(const online::BestRun& run, const std::vector<online::BestRun>& before) {
  if (!run_ || ghostFolder_.empty()) return;
  const std::vector<online::BestRun> now = records_->Best(run.courseId, run.kind, run.gameId, run.mirrored);
  const std::string name = online::GhostFileName(run), path = platform::JoinPath(ghostFolder_, name);
  const std::vector<u8> file = online::WriteGhost(*run_);
  platform::CreateDirectories(ghostFolder_);
  if (!platform::WriteFile(path, {reinterpret_cast<const char*>(file.data()), file.size()})) return log::Warn("SSX Online: the ghost can't be written to {}", path);
  log::Info("SSX Online: the run is kept as {}, {} bytes", name, file.size());
  if (run_->party) KeepRace(online::RaceFileName(path));
  for (const online::BestRun& r : before) {
    const std::string old = online::GhostFileName(r);
    if (old == name || std::any_of(now.begin(), now.end(), [&](const online::BestRun& n) { return online::GhostFileName(n) == old; })) continue;
    if (const std::string gone = platform::JoinPath(ghostFolder_, old); platform::PathExists(gone)) platform::RemovePath(gone);
    if (const std::string gone = online::RaceFileName(platform::JoinPath(ghostFolder_, old)); platform::PathExists(gone)) platform::RemovePath(gone);
  }
  // The next race is against it if it is better than the one of this race.
  if (!coming_) return;
  const auto asRun = [&](const online::Ghost& g) { return online::BestRun{g.courseId, g.characterId, g.rules.kind, g.time, g.points}; };
  if (rival_ && !online::Records::Better(asRun(*run_), asRun(rival_->run))) return coming_.reset();
  coming_->run = *run_;
  coming_->figures = figures_;
  coming_->ridden = true;
  log::Info("SSX Online: it is the ghost of the next race");
}

// Whether the ground or something solid is between the two.
bool OnlineView::Hidden(online::Vec3 eye, online::Vec3 place) {
  blocks_.clear();
  ground_.Hits(eye, place, blocks_);
  if (blocks_.empty()) ground_.HitsThings(eye, place, blocks_);
  return !blocks_.empty();
}

void OnlineView::Press(online::HudKey key) {
  if (MapUp()) seats_[0].map->Press(key);
  else if (AtResults()) seats_[0].hud->Press(key);
  else if ((seats_[0].watched || (replay_ && !replayOver_ && riders_ && !readying_)) && (key == online::HudKey::Left || key == online::HudKey::Right)) WatchNext(0, key == online::HudKey::Left ? -1 : 1);
}

bool OnlineView::StillRiding(size_t rider) const {
  if (rider == 0) return race_ && race_->Phase() == online::RidePhase::Riding;
  if (rider > others_.size()) return false;
  const Other& other = others_[rider - 1];
  if (other.Here()) return other.race && other.race->Phase() == online::RidePhase::Riding;
  const online::PartyMember* m = party_ ? party_->Find(other.id) : nullptr;
  return m && m->races && m->here && !m->time && !party_->Out(*m);
}

// There is no finish in a freeride: whoever gets to the end is back at the start a moment later, or picks a place on the map.
online::RidePhase OnlineView::Phase(size_t player) const {
  const online::Race* const race = RaceOf(player);
  if (!race) return online::RidePhase::Riding;
  return Freeride() && race->Phase() == online::RidePhase::Finished ? online::RidePhase::Riding : race->Phase();
}

bool OnlineView::AllThrough() const {
  for (size_t p = 0; p <= guests_; ++p) {
    if (Phase(p) != online::RidePhase::Finished) return false;
  }
  return true;
}

// What a guest picks on their map, and whom they watch after their finish, and from where: the buttons that player 1 has for it.
void OnlineView::OnGuestEvent(size_t player, const platform::Event& e) {
  using platform::GamepadButton;
  using platform::PadInput;
  Other::Guest& guest = *others_[player - 1].guest;
  if (e.type == platform::EventType::GamepadAxisMotion && e.gamepadAxis == platform::GamepadAxis::LeftY) {
    const int leans = std::abs(e.axisValue) < (guest.leans ? 0.35f : 0.6f) ? 0 : e.axisValue < 0.0f ? -1 : 1;
    if (std::exchange(guest.leans, leans) != leans && leans && !paused_ && MapUp(player)) seats_[player].map->Press(leans < 0 ? online::HudKey::Up : online::HudKey::Down);
    return;
  }
  if (e.type == platform::EventType::GamepadButtonDown && !paused_ && MapUp(player)) {
    online::CourseMap& map = *seats_[player].map;
    const bool goesBack = guest.controls.Plays(e, PadInput::East);
    if (e.gamepadButton == GamepadButton::DPadUp) map.Press(online::HudKey::Up);
    else if (e.gamepadButton == GamepadButton::DPadDown) map.Press(online::HudKey::Down);
    else if (e.gamepadButton == GamepadButton::DPadLeft) map.Press(online::HudKey::Left);
    else if (e.gamepadButton == GamepadButton::DPadRight) map.Press(online::HudKey::Right);
    else if (guest.controls.Plays(e, PadInput::South) || (e.gamepadButton == GamepadButton::South && !goesBack)) map.Press(online::HudKey::Accept);
    else if (goesBack || e.gamepadButton == GamepadButton::East || guest.controls.Plays(e, PadInput::North)) map.Press(online::HudKey::Back);
    return;
  }
  if (e.type != platform::EventType::GamepadButtonDown || !seats_[player].watched || paused_ || !riders_) return;
  if (e.gamepadButton == platform::GamepadButton::DPadLeft) WatchNext(player, -1);
  else if (e.gamepadButton == platform::GamepadButton::DPadRight) WatchNext(player, 1);
  else if (others_[player - 1].guest->controls.Plays(e, platform::PadInput::North)) riders_->NextCamera(player);
}

// How a freeride goes on for a player at this window: off again once they are where they were sent, and where to from the end.
void OnlineView::RideOn(size_t player) {
  constexpr double kRollsOut = 1.0, kLongest = 5.0;  // seconds: past the end before they are put back, and until it is asked for again
  constexpr float kThere = 10.0f;                    // m from where they are to set off
  Other* const guest = player ? &others_[player - 1] : nullptr;
  const std::vector<Held>& script = guest ? guest->guest->script : script_;
  online::Race& race = guest ? *guest->race : *race_;
  const online::RiderState& now = riders_->State(player);
  const std::string who = guest ? guest->name + " is " : "";
  Seat& seat = seats_[player];
  for (const online::CourseMap::Page& page : MapPages(player)) {
    if (Scripted(script, page.key)) return OpenMap(page.key, player);
  }
  if (seat.backSince >= 0.0) {
    if (online::Length(now.board.offset - seat.offTo.first) < kThere) {
      log::Info("SSX Online: {}off again, at {:.0f} {:.0f} {:.0f}", who, seat.offTo.first.x, seat.offTo.first.y, seat.offTo.first.z);
      seat.backSince = -1.0;
      race.Start(seat.offTo.first, seat.offTo.second, 0.0);
      (guest ? guest->left : left_).Start(race.Left());
      if (!script.empty()) (guest ? guest->guest->line : line_)->Start(seat.offTo.first, seat.offTo.second);
    } else if (race.Clock() - seat.backSince >= kLongest) {
      SetOffTo(player, seat.offTo.first, seat.offTo.second);
    }
    return;
  }
  if (race.Phase() != online::RidePhase::Finished || race.Clock() - race.Time() < kRollsOut) return;
  if (seat.map && !MapUp(player) && seat.map->OpenAtTheEnd(now.board.offset)) {
    log::Info("SSX Online: {}at the end after {}; where to next?", who, TimeText(race.Time()));
    seat.mapDue = 0.0, seat.mapSteps = 0;
    Quieten();
  } else if (!seat.map) {
    log::Info("SSX Online: {}at the end after {}; back to the start", who, TimeText(race.Time()));
    SetOffTo(player, setups_[player].start, setups_[player].direction);
  }
}

void OnlineView::SetOffTo(size_t player, online::Vec3 place, online::Vec3 direction) {
  const online::Race* const race = RaceOf(player);
  seats_[player].offTo = {place, direction};
  seats_[player].backSince = race ? race->Clock() : 0.0;
  riders_->SetOff(player, place, direction);
}

// Once a player is through in a party, or with others at this window, their camera goes on to who is still riding, until no
// player is. Against computer riders alone the results come at once, and fill in as those arrive.
void OnlineView::Spectate() {
  if ((!party_ && !guests_) || Freeride()) return;
  if (guests_ && !resultsUp_ && race_ && AllThrough()) {
    double last = 0.0;
    for (size_t p = 0; p <= guests_; ++p) last = std::max(last, RaceOf(p)->Time());
    settled_ = race_->Clock() - last >= kFinishShows;
    const online::Hud* const hud = seats_[0].hud.get();
    resultsUp_ = settled_ && (!hud || !hud->ShowsResults() || hud->ResultsUp());
  }
  for (size_t p = 0; p <= guests_; ++p) SpectateFrom(p);
}

// Past the last of it: back to whose replay it is, for the results.
void OnlineView::EndReplay() {
  if (steps_ < static_cast<i32>(replay_->run.inputs.size())) return;
  if (std::exchange(replayOver_, true)) return;
  LogWhyOtherwise(*check_, checked_);
  const auto mine = checked_.check.Parted(), others = checked_.check.OthersParted();
  log::Info("SSX Online: the replay is over after {} steps: this player {}, the others {}; at most {:.3f} m off{}", steps_, mine ? std::format("went another way from step {}", *mine) : std::string("rode the same"),
            others ? std::format("went another way from step {}", *others) : std::string("rode the same"), checkApart_, led_ ? ", led along" : "");
  if (seats_[0].watched) LookAt(0, std::nullopt);
}

// Who isn't in the race has somebody's camera from the start: whoever is in front, until they pick another.
void OnlineView::LookOn() {
  constexpr double kStays = 3.0, kResults = 8.0;  // seconds: on somebody who has just finished, and at how it ended
  if (!race_ || !riders_) return;
  if (doneAt_ && RaceClock() - *doneAt_ > kResults && RaceClock() - startedAt_ > kResults) lobby_ = true;
  Seat& seat = seats_[0];
  const double now = RaceClock();
  if (seat.watched && StillRiding(*seat.watched)) seat.watchedSince = now;
  if (seat.watched && now - seat.watchedSince < kStays) return;
  for (const Placed& p : Standings()) {
    if (p.rider == 0 || p.rider > others_.size() || seat.watched == p.rider || !Seen(others_[p.rider - 1])) continue;
    if (seat.watched && !StillRiding(p.rider)) continue;  // anybody is better than nobody
    LookAt(0, p.rider);
    party_->Watch(others_[p.rider - 1].id);
    log::Info("SSX Online: watching {}", others_[p.rider - 1].name);
    return;
  }
}

void OnlineView::SpectateFrom(size_t player) {
  constexpr double kFirst = 4.0, kStays = 3.0;  // seconds: after the finish, and on somebody who has just finished
  Seat& seat = seats_[player];
  if (!race_ || !riders_ || Phase(player) != online::RidePhase::Finished || resultsUp_ || (settled_ && player == 0)) {
    if (seat.watched) riders_->Watch(player, player);
    if (seat.watched && player == 0) Tape({.kind = online::Tape::Heard::Kind::Watch, .who = 0});
    if (seat.watched && party_) party_->Watch(net::kNobody);
    seat.watched.reset();
    return;
  }
  const double now = race_->Clock();
  if (now - RaceOf(player)->Time() < (guests_ ? kFinishShows : kFirst)) return;
  if (!seat.watched && seat.hud && seat.hud->FinishUp()) return;
  if (seat.watched && StillRiding(*seat.watched)) seat.watchedSince = now;  // they are seen to their finish
  if (seat.watched && (now - seat.watchedSince < kStays || (guests_ && AllThrough()))) return;
  WatchNext(player, 1);
}

void OnlineView::WatchNext(size_t player, int way) {
  Seat& seat = seats_[player];
  const size_t from = seat.watched.value_or(player);
  std::optional<size_t> next;
  // By place, from the front to the back, as things stand now.
  std::vector<size_t> places;
  for (const Placed& p : Standings()) {
    if (p.rider <= others_.size() && (p.me || p.rider > 0)) places.push_back(p.rider);
  }
  if (std::find(places.begin(), places.end(), from) == places.end()) places.insert(way > 0 ? places.begin() : places.end(), from);
  const size_t count = places.size(), stands = static_cast<size_t>(std::find(places.begin(), places.end(), from) - places.begin());
  const auto after = [&](size_t i) { return places[(stands + (way > 0 ? i : count - i)) % count]; };
  if (replay_) {  // anybody whom there is word of, and its player again
    ownCamera_ = true;
    size_t at = from;
    for (size_t i = 1; i < count && at == from; ++i) {
      if (const size_t who = after(i); who == player || Seen(others_[who - 1])) at = who;
    }
    if (at == from) return;
    LookAt(player, at == player ? std::nullopt : std::optional(at));
    log::Info("SSX Online: the replay follows {}, in place {} of {}", at == player ? "its player" : others_[at - 1].name, std::find(places.begin(), places.end(), at) - places.begin() + 1, count);
    return;
  }
  for (size_t i = 1; i < count && !next; ++i) {
    const size_t at = after(i);
    if (at != player && StillRiding(at) && (!spectates_ || Seen(others_[at - 1]))) next = at;
  }
  if (!next && (spectates_ || StillRiding(from))) return;  // the only one
  if (next == seat.watched) return;
  LookAt(player, next);
  if (player == 0) Tape({.kind = online::Tape::Heard::Kind::Watch, .who = static_cast<u8>(next.value_or(0))});
  if (party_) party_->Watch(next && *next ? others_[*next - 1].id : net::kNobody);
  if (next) log::Info("SSX Online: {}watching {}", player ? std::format("player {} is ", player + 1) : "", *next ? others_[*next - 1].name : "Player 1");
}

std::optional<double> OnlineView::EndsAt() const {
  if (Freeride()) return {};
  if (party_) return party_->EndsAt();
  if (online::GoesByPoints(rules_.kind) && limit_) return {};  // which counts down to its end anyway
  std::optional<double> first;
  const auto add = [&](const online::Race* race) {
    if (race && race->Phase() == online::RidePhase::Finished && !race->Out() && (!first || race->Time() < *first)) first = race->Time();
  };
  add(race_.get());
  for (const Other& other : others_) add(other.race.get());
  return first && !others_.empty() ? std::optional(*first + online::Party::kToFinish) : std::nullopt;
}

// Where everybody's mark on the race display goes on to, a step at a time.
void OnlineView::StepShownLeft() {
  const float step = static_cast<float>(style_->StepSeconds());
  const bool going = race_->Clock() > 0.0;
  const auto speed = [&](const online::RiderState* rider) { return going && rider ? online::Length(rider->velocity) : 0.0f; };
  left_.Step(race_->Left(), speed(&riders_->State(0)), step);
  for (size_t i = 0; i < others_.size(); ++i) {
    float said = others_[i].race ? others_[i].race->Left() : others_[i].left.Left();
    if (party_) {
      for (const online::PartyMember* m : party_->Standings()) {
        if (m->id == others_[i].id && (m->left > 0.0f || m->time)) said = m->left;  // 0 until there is word of them
      }
    }
    others_[i].left.Step(said, speed(others_[i].Here() ? &riders_->State(i + 1) : others_[i].known ? &others_[i].now : nullptr), step);
  }
}

std::vector<OnlineView::Placed> OnlineView::Standings() const {
  std::vector<Placed> all;
  if (party_) {  // which everybody sees the same
    for (const online::PartyMember* m : party_->Standings()) {
      std::string name = m->name;
      size_t rider = 0;
      for (size_t i = 0; i < others_.size(); ++i) {
        if (others_[i].id != m->id) continue;
        rider = i + 1;
        if (name.empty()) name = others_[i].name;  // computer riders go by their characters' names
      }
      all.push_back({std::move(name), m->id == party_->Me(), m->Counts(), m->time, m->left, m->points, party_->Out(*m) && !online::TimeUpCounts(rules_.kind), rider});
      if (replay_ && led_ && check_ && all.back().me && m->time && check_->time > 0.0) all.back().time = check_->time, all.back().points = check_->points;  // the run's own result
    }
    return all;
  }
  const auto add = [&](std::string name, bool me, const online::Race& race, size_t rider) {
    const bool finished = race.Phase() == online::RidePhase::Finished;
    all.push_back({std::move(name), me, true, finished && !race.Out() ? std::optional(race.Time()) : std::nullopt, race.Left(), riders_ ? riders_->State(rider).points : 0, race.Out() && !online::TimeUpCounts(rules_.kind), rider});
  };
  add(guests_ ? "Player 1" : "You", true, *race_, 0);
  if (led_ && check_ && all[0].time) all[0].time = check_->time, all[0].points = check_->points;  // the run's own result
  for (size_t i = 0; i < others_.size(); ++i) {
    if (others_[i].race) add(others_[i].name, false, *others_[i].race, i + 1);
  }
  std::stable_sort(all.begin(), all.end(), [kind = rules_.kind](const Placed& a, const Placed& b) {
    if (online::GoesByPoints(kind)) {
      if (a.out != b.out) return b.out;  // whoever ran out of time comes last, whatever they scored
      const i64 worth = online::WorthOf(kind, a.points), other = online::WorthOf(kind, b.points);
      if (worth != other || kind == online::EventKind::Slopestyle) return worth > other;  // as Party::Standings
    }
    if (a.time.has_value() != b.time.has_value()) return a.time.has_value();
    return a.time ? *a.time < *b.time : a.left < b.left;
  });
  return all;
}

std::string OnlineView::ResultOf(const Placed& m) const {
  return !m.here ? "Left" : m.out ? "DNF" : online::GoesByPoints(rules_.kind) ? online::PointsText(rules_.kind, m.points) : m.time ? TimeText(*m.time) : std::format("{:.0f} m to go", m.left);
}

// How it went for everybody, down the left side, from this player's finish on.
void OnlineView::DrawStandings(render::Canvas& canvas, const ui::Theme& theme, Vec2 size) const {
  const float s = size.y / 1080.0f, in = static_cast<float>(std::clamp((race_->Clock() - race_->Time() - 1.0) * 3.0, 0.0, 1.0));
  const auto all = Standings();
  const std::vector<size_t> rows = launcher::RaceRows(all.size(), static_cast<size_t>(std::find_if(all.begin(), all.end(), [](const Placed& p) { return p.me; }) - all.begin()), 16);
  const float row = 58.0f * s, width = 540.0f * s, left = 64.0f * s;
  float top = size.y * 0.5f - row * static_cast<float>(rows.size()) * 0.5f;
  canvas.FillRect(Rect(left, top - 16.0f * s, width, row * static_cast<float>(rows.size()) + 32.0f * s), Color(0.03f, 0.05f, 0.12f, 0.72f * in), 16.0f * s);
  top -= row;
  for (const size_t i : rows) {
    top += row;
    const Placed& m = all[i];
    const float y = top + row * 0.5f + 12.0f * s, px = 34.0f * s;
    const Color colour = m.me ? Color(1.0f, 0.82f, 0.25f, in) : Color(1, 1, 1, in);
    const std::string result = ResultOf(m);
    canvas.DrawTextBaseline(theme.fontBold, px, Vec2(left + 28.0f * s, y), colour, std::to_string(i + 1));
    canvas.DrawTextBaseline(theme.fontSemiBold, px, Vec2(left + 80.0f * s, y), colour, m.name);
    canvas.DrawTextBaseline(theme.fontSemiBold, px, Vec2(left + width - 28.0f * s - canvas.MeasureText(theme.fontSemiBold, px, result), y), colour, result);
  }
}

online::HudView OnlineView::Told(size_t player, const online::RiderState& rider) const {
  online::HudView view;
  const Seat& seat = seats_[player];
  const online::Race& race = *RaceOf(player);
  view.width = seat.hudWidth;
  view.phase = spectates_ && !seat.watched && Phase(player) == online::RidePhase::Finished ? online::RidePhase::Riding : Phase(player);  // nobody to look at yet
  view.looksOn = spectates_;
  view.starts = counted_;
  view.event = rules_.kind;
  view.limit = limit_ ? *limit_ : -1.0;
  for (const auto& place : checkpoints_.Places()) view.checkpoints.push_back(race.Whole() - place.left);
  view.watching = seat.watched.has_value();
  view.lines = seat.lines;
  view.clock = race.Clock();
  if (const std::optional<double> ends = EndsAt(); ends && *ends > view.clock && (!party_ || !party_->AllDone())) view.endsIn = *ends - view.clock;
  view.time = race.Time();
  view.best = best_;
  view.bestNow = player == 0 && bestNow_;
  view.length = race.Whole();
  view.distance = view.length - (race.Left() > 0.0f ? LeftOf(player).Left() : 0.0f);
  view.speed = online::Length(rider.velocity);
  view.metric = look_.metricSpeed;
  view.flakes = renderer_.Snowfall().Thickness();
  view.details = rider.details;
  if (riders_) view.own = riders_->State(player).details;
  float mine = view.distance;  // how far down this player is, whoever the rest is about
  if (seat.watched) {
    const size_t whom = *seat.watched;
    const online::RiderState& them = riders_->State(whom);
    const Other* const other = whom ? &others_[whom - 1] : nullptr;
    view.speed = online::Length(!other || other->Here() || !other->known ? them.velocity : other->now.velocity);  // another machine says how fast
    view.details = them.details;
    view.through = !StillRiding(whom);
    view.camera = riders_->CameraName(player);
    view.distance = view.length - std::clamp(LeftOf(whom).Left(), 0.0f, view.length);
    view.time = std::min(view.clock, doneAt_.value_or(view.clock));  // it doesn't go on once the race is over
  }
  if (route_.laps.rounds > 0) {
    view.laps = route_.laps.rounds;
    view.lap = std::clamp(view.laps - online::LapsAfter(route_.laps, view.length - view.distance) + 1, 1, view.laps);
  }
  // For who looks on it is whom they watch.
  const auto isMe = [&](const Placed& p) { return spectates_ ? seat.watched == p.rider : player ? p.rider == player : p.me; };
  if (!others_.empty()) {
    const auto all = Standings();
    for (size_t i = 0; i < all.size(); ++i) {
      if (seat.watched ? all[i].rider == *seat.watched : isMe(all[i])) {
        view.place = static_cast<i32>(i) + 1;
        if (seat.watched && all[i].time) view.time = *all[i].time, view.distance = view.length;
        else if (seat.watched && all[i].out) view.time = std::min(view.time, std::min(EndsAt().value_or(view.time), limit_.value_or(view.time)));
      } else if (isMe(all[i])) view.others.push_back(mine);
      else if (all[i].here) view.others.push_back(view.length - std::min((all[i].rider || !party_) && !all[i].time ? LeftOf(all[i].rider).Left() : all[i].left, view.length));
    }
  }
  view.toBeat = toBeat_;
  Gap gap = player ? Gap{} : ToRival();
  if (gap.text.empty() && toBeat_ > 0.0 && race.Phase() == online::RidePhase::Finished && !race.Out() && !seat.watched) {
    const double late = race.Time() - toBeat_;
    gap = {std::format("{:+.2f}", std::abs(late) < 0.005 ? 0.0 : late), late <= 0.0};
  }
  view.gap = gap.text, view.ahead = gap.ahead, view.behind = gap.seconds;
  view.course = courseName_;
  const auto tellAll = [&] {
    for (Placed& p : Standings()) {
      const bool me = isMe(p);
      view.standings.push_back({me && !party_ && !guests_ && !myName_.empty() ? myName_ : std::move(p.name), me, p.here, p.time, p.points, p.out, p.left, seat.watched == p.rider, static_cast<i32>(p.rider), !party_ && guests_ && p.rider <= guests_});
    }
  };
  if (view.phase != online::RidePhase::Finished && online::GoesByPoints(rules_.kind) && !others_.empty()) {  // who is best so far
    tellAll();
  }
  if (view.phase == online::RidePhase::Finished) {
    tellAll();
    view.party = Live();
    view.status = WaitsFor();
    view.offersAgain = player == 0 && (!Live() || party_->IsHost()) && !NextInLobby();
    view.canAgain = view.status.empty();
  }
  if (player == 0 && sounds_ && musicHeard_) view.song = sounds_->Playing();
  return view;
}

void OnlineView::DrawMap(render::Canvas& canvas, size_t player, const Rect& part) {
  const online::CourseMap& map = *seats_[player].map;
  if (mapImages_.empty()) {  // the same for all of them
    for (const Image& picture : map.Pictures()) mapImages_.push_back(render::MakeCanvasImage(device_, picture));
  }
  const HudFit fit(part);
  hudQuads_.clear();
  map.Draw(fit.width, hudQuads_);
  if (Players() > 1) canvas.PushClip(part);
  DrawHudQuads(canvas, fit, hudQuads_, mapImages_, buttons_);
  if (Players() > 1) canvas.PopClip();
}

// The race as the game itself shows it.
// The same for every player's display.
std::span<const render::CanvasImage> OnlineView::HudImages(const online::Hud& hud) {
  if (hudImages_.empty()) {
    for (const Image& picture : hud.Pictures()) hudImages_.push_back(render::MakeCanvasImage(device_, picture));
  }
  return hudImages_;
}

void OnlineView::DrawHud(render::Canvas& canvas, size_t player, const Rect& part, std::vector<std::string> lines) {
  if (settling_ > 0.0) return;  // it has seen nothing of this race yet, and would show the last one's
  Seat& seat = seats_[player];
  const HudFit fit(part);
  seat.hudWidth = fit.width;
  online::HudView view = Told(player, player ? others_[player - 1].shown : shown_);
  view.lines = seat.lines = std::move(lines);
  hudQuads_.clear();
  seat.hud->Draw(view, hudQuads_);
  if (Players() > 1) canvas.PushClip(part);  // what reaches past the screen would be on another player's
  DrawHudQuads(canvas, fit, hudQuads_, HudImages(*seat.hud), buttons_);
  if (Players() > 1) canvas.PopClip();
}

// The countdown, the clock, how far down the course the rider is, how fast, and the time at the finish: a plain one, for
// when the game's own can't be read.
void OnlineView::DrawRace(render::Canvas& canvas, const ui::Theme& theme, Vec2 size) const {
  const float s = size.y / 1080.0f;
  const auto text = [&](render::FontId font, float px, Vec2 at, float align, const std::string& what, Color colour) {
    at.x -= canvas.MeasureText(font, px * s, what) * align;
    canvas.DrawTextBaseline(font, px * s, at + Vec2(3.0f * s, 3.0f * s), Color(0, 0, 0, 0.55f * colour.a), what);
    canvas.DrawTextBaseline(font, px * s, at, colour, what);
  };
  const Color white(1, 1, 1, 1), gold(1.0f, 0.82f, 0.25f, 1);
  const float right = size.x - 64.0f * s;
  if (const Gap gap = ToRival(); !gap.text.empty()) text(theme.fontBold, 48, Vec2(size.x * 0.5f, 90.0f * s), 0.5f, gap.text, gap.ahead ? Color(0.35f, 1, 0.45f, 1) : Color(1, 0.4f, 0.35f, 1));
  const double clock = race_->Clock();
  if (Phase() == online::RidePhase::Finished) {
    const float in = static_cast<float>(std::clamp((clock - race_->Time()) * 3.0, 0.0, 1.0));
    const Rect plate(size.x * 0.5f - 420.0f * s, 110.0f * s, 840.0f * s, 400.0f * s);
    canvas.FillRect(plate, Color(0.03f, 0.05f, 0.12f, 0.72f * in), 24.0f * s);
    const float x = size.x * 0.5f;
    text(theme.fontBold, 52, Vec2(x, 190.0f * s), 0.5f, "Finish", Color(1, 1, 1, in));
    text(theme.fontBold, 130, Vec2(x, 330.0f * s), 0.5f, TimeText(race_->Time()), Color(gold.r, gold.g, gold.b, in));
    text(theme.fontSemiBold, 34, Vec2(x, 400.0f * s), 0.5f, bestNow_ ? "Best time so far" : "Best " + TimeText(best_), Color(1, 1, 1, in));
    text(theme.fontSemiBold, 30, Vec2(x, 470.0f * s), 0.5f,
         WhatNow(), Color(1, 1, 1, 0.8f * in));
    return;
  }
  text(theme.fontBold, 64, Vec2(right, 110.0f * s), 1.0f, TimeText(race_->Time()), white);
  if (toBeat_ > 0.0) text(theme.fontSemiBold, 34, Vec2(right, 60.0f * s), 1.0f, "To beat " + TimeText(toBeat_), gold);
  const float speed = online::Length(shown_.velocity) * (look_.metricSpeed ? 3.6f : 2.236936f);
  const std::string_view unit = look_.metricSpeed ? "km/h" : "mph";
  text(theme.fontBold, 84, Vec2(right - canvas.MeasureText(theme.fontSemiBold, 32 * s, unit) - 14.0f * s, 1000.0f * s), 1.0f, std::format("{:.0f}", speed), white);
  text(theme.fontSemiBold, 32, Vec2(right, 1000.0f * s), 1.0f, std::string(unit), white);
  const Rect track(right - 10.0f * s, 170.0f * s, 10.0f * s, 560.0f * s);
  canvas.FillRect(track, Color(0, 0, 0, 0.45f), 5.0f * s);
  canvas.FillRect(Rect(track.x, track.y, track.w, track.h * race_->Done()), gold, 5.0f * s);
  canvas.FillCircle(Vec2(track.x + track.w * 0.5f, track.y + track.h * race_->Done()), 12.0f * s, white);
  const Vec2 middle(size.x * 0.5f, 420.0f * s);
  if (clock < 0.0 && clock >= -kCountdown) {
    const double left = std::ceil(-clock), part = left + clock;  // 0 to 1 within each second
    text(theme.fontBold, 260.0f - 60.0f * static_cast<float>(part), middle, 0.5f, std::format("{:.0f}", left), Color(1, 1, 1, static_cast<float>(1.0 - part * 0.6)));
  } else if (clock >= 0.0 && clock < kGoShows && counted_) {
    text(theme.fontBold, 260, middle, 0.5f, "GO", Color(gold.r, gold.g, gold.b, static_cast<float>(1.0 - clock / kGoShows)));
  }
}

void OnlineView::Prepare(rhi::CommandList& cl, const Rect& area, float dt) {
  if (Readying()) ++drawn_;
  dt = readying_ || Halted() ? 0.0f : dt_;
  time_ += dt;
  // Where the riders' game draws the course itself, that is what is seen of it.
  online::CoursePicture* picture = riders_ ? riders_->Picture(device_) : nullptr;
  if (!picture && life_) picture = life_->Picture(device_);
  renderer_.SetPicture(picture, BetweenSteps());
  const float last = riders_ && Players() == 1 && dt > 0.0f ? riders_->LastPicture() : 0.0f;
  renderer_.SetLastPicture(last > 0.0f ? std::pow(last, dt * 60.0f) : 0.0f);
  if (Players() > 1 && riders_) ShowRiders();  // the last picture ended with another player's
  renderer_.Prepare(cl, around_ ? *around_ : View(), Moved(PartOf(0, Vec2(area.w, area.h)), area), time_, dt);
}

void OnlineView::Draw(rhi::CommandList& cl, const Rect& area) {
  const Vec2 size(area.w, area.h);
  renderer_.Draw(cl, around_ ? *around_ : View(), Moved(PartOf(0, size), area));
  for (size_t p = 1; p < Players() && riders_; ++p) {
    const Rect part = Moved(PartOf(p, size), area);
    ShowRiders(p);
    renderer_.Prepare(cl, View(p), part, time_, readying_ || Halted() ? 0.0f : dt_, p);
    renderer_.Draw(cl, View(p), part);
  }
}

}  // namespace ssx::app
