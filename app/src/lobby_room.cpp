#include "lobby_room.h"

#include "frame_times.h"

#include "ssx/core/log.h"
#include "ssx/online/course_build.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/ui/context.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace ssx::app {
namespace {

constexpr float kUsualHead = 1.7f;  // m, of who can't be seen
constexpr float kOverHead = 0.3f;   // m from the middle of the head, for a name

online::Placement PlaceOf(online::Vec3 at, float facing) {
  const float c = std::cos(facing), s = std::sin(facing);
  return {{c, s, 0.0f}, {-s, c, 0.0f}, {0.0f, 0.0f, 1.0f}, at};
}

}  // namespace

LobbyRoom::LobbyRoom(rhi::Device& device, std::vector<std::string> games, MakeContent makeContent)
    : device_(device), games_(std::move(games)), makeContent_(std::move(makeContent)), renderer_(device) {
  failed_ = !renderer_.Init();
  if (failed_) log::Error("The lobby's riders can't be drawn");
}

LobbyRoom::~LobbyRoom() {
  if (loader_.joinable()) loader_.join();
}

online::Content* LobbyRoom::ContentOf(const std::string& characterId) {
  const std::string game(online::ContentGame(characterId));
  const auto [at, added] = contents_.try_emplace(game);
  if (added && !game.empty()) at->second = makeContent_(game);
  return at->second.get();
}

void LobbyRoom::LoadNext() {
  if (failed_ || loader_.joinable()) return;
  if (std::exchange(renew_, false)) contents_.clear();
  loaded_ = false;
  error_.clear();
  if (!ready_ || courseId_ != shownCourse_) {
    online::Content* content = ContentOf(game_ < games_.size() ? games_[game_] + "/" : "");
    if (!content) {
      NoRoom("its game isn't there");
      return;
    }
    loadsRoom_ = true;
    loadingCourse_ = courseId_, loadingPicture_ = coursePicture_;
    // Over a course of another game the room hangs in that game's sky, if that is on this machine.
    const online::Content* outside = online::ContentGame(courseId_) == games_[game_] ? nullptr : ContentOf(courseId_);
    loader_ = std::thread([this, content, outside] {
      if (!content->LoadWaitingRoom(loadingCourse_, nextRoom_, &error_)) nextRoom_ = {};
      if (const online::WaitingRoom::Screen& screen = nextRoom_.screen; screen.texture >= 0 && static_cast<size_t>(screen.texture) < nextRoom_.course.textures.size()) {
        std::vector<u8> file;
        Image picture;
        if (!loadingPicture_.empty() && platform::ReadFile(loadingPicture_, file) && DecodeTga(file, picture)) nextRoom_.course.textures[static_cast<size_t>(screen.texture)] = online::OnScreen(picture, screen.aspect);
      }
      online::Course sky;
      std::string why;
      if (outside && nextRoom_.underCourseSky && !nextRoom_.places.empty()) {
        if (outside->LoadSky(loadingCourse_, sky, &why)) online::HangIn(nextRoom_.course, sky);
        else log::Warn("The lobby can't be shown at {}: {}", loadingCourse_, why);
      }
      loaded_ = true;
    });
    return;
  }
  for (Person& p : people_) {
    const Look wanted{p.member.characterId, p.member.outfit};
    if (wanted.first.empty() || p.shown == wanted || p.tried == wanted) continue;
    p.tried = wanted;
    online::Content* content = ContentOf(wanted.first);
    if (!content) continue;  // their game isn't on this machine
    loadsRoom_ = false;
    loading_ = wanted;
    loader_ = std::thread([this, content] {
      nextStanding_ = online::LoadStanding(*content, loading_.first, loading_.second, nextCharacter_, &error_);
      loaded_ = true;
    });
    return;
  }
}

void LobbyRoom::AddFigure(Person& person) {
  const MenuStep step("getting a rider ready to draw");
  const online::Content* own = ContentOf(person.shown.first);
  const online::Content* room = ContentOf(game_ < games_.size() ? games_[game_] + "/" : "");
  if (own && room && own->PaintWhite() != room->PaintWhite()) {
    online::Figure painted = *person.kept;
    online::Repaint(painted, own->PaintWhite(), room->PaintWhite());
    person.figure = renderer_.AddFigure(painted);
  } else {
    person.figure = renderer_.AddFigure(*person.kept);
  }
  ++figures_;
}

bool LobbyRoom::Refresh() {
  const MenuStep step("getting the lobby's room ready to draw");
  figures_ = 0;
  if (!renderer_.SetCourse(room_.course)) return false;
  if (!thrown_.empty()) renderer_.SetSprayPictures(thrown_);
  for (Person& p : people_) {
    if (p.kept) AddFigure(p);
  }
  return true;
}

void LobbyRoom::NoRoom(const std::string& why) {
  log::Debug("The lobby can't be in a room of {}: {}", game_ < games_.size() ? games_[game_] : "no game", why);
  if (++game_ < games_.size()) return;
  failed_ = true;
  log::Warn("The lobby has no room to show the party in");
}

void LobbyRoom::TakeLoaded() {
  if (!loader_.joinable() || !loaded_) return;
  loader_.join();
  if (loadsRoom_) {
    shownCourse_ = loadingCourse_;
    if (ready_ && nextRoom_.places.empty()) {  // then it stays as it was
      log::Warn("The lobby's room can't be shown at {}: {}", loadingCourse_, error_);
      return;
    }
    if (ready_ && nextRoom_.course.id == room_.course.id) return;
    swing_ = ready_ && nextRoom_.middle == room_.middle ? std::remainder(room_.camera.yaw + Swing() - nextRoom_.camera.yaw, 6.2831853f) : 0.0f;
    swingLeft_ = swing_ != 0.0f ? 1.0f : 0.0f;
    room_ = std::move(nextRoom_);
    nextRoom_ = {};
    for (Person& p : people_) {
      if (p.placed && p.way < 0 && p.place < room_.places.size()) p.at = room_.places[p.place].at, p.facing = room_.places[p.place].facing;
      else p.placed = p.placed && p.way >= 0;
    }
    ready_ = !room_.places.empty() && Refresh();
    if (!ready_) NoRoom(error_);
    return;
  }
  // Whoever still wants to look like that; with several, the others load it for themselves.
  const auto person = std::find_if(people_.begin(), people_.end(), [&](const Person& p) { return Look{p.member.characterId, p.member.outfit} == loading_ && p.shown != loading_; });
  if (person != people_.end()) {
    if (!nextStanding_) {
      log::Warn("{} can't be shown in the lobby: {}", loading_.first, error_);
    } else {
      if (person->standing && person->shown.first == loading_.first) nextStanding_->Follow(*person->standing);
      else person->placed = false;  // someone else needs another place
      person->standing = std::move(nextStanding_);
      person->shown = loading_;
      person->kept = std::make_shared<online::Figure>(std::move(nextCharacter_.figure));
      if (thrown_.empty() && !person->standing->Pictures().empty()) {
        thrownGame_ = online::ContentGame(loading_.first);
        thrown_ = person->standing->Pictures();
        renderer_.SetSprayPictures(thrown_);
      }
      // The renderer keeps every figure until its next course, so now and then it starts afresh.
      constexpr int kMostUnused = 8;
      if (figures_ >= static_cast<int>(people_.size()) + kMostUnused) {
        Refresh();
      } else {
        AddFigure(*person);
      }
    }
  }
  nextStanding_.reset();
  nextCharacter_ = {};
}

// The room somebody takes, from the room's origin.
online::Standing::Way LobbyRoom::Takes(const Person& p) const {
  if (p.way >= 0) return p.standing->Ways()[static_cast<size_t>(p.way)];
  constexpr float kHalf = 0.3f;  // m, of who just stands
  const online::Vec3 at = room_.places[p.place].at - room_.origin;
  return {{at.x - kHalf, at.y - kHalf, at.z}, {at.x + kHalf, at.y + kHalf, at.z + kUsualHead}};
}

// Where they wait: in the way that suits them best and leaves everybody else room, or else just standing there.
void LobbyRoom::FindPlace(Person& person) {
  using Way = online::Standing::Way;
  constexpr float kSqueeze = 0.12f;  // m two may be in each other's way
  const auto takes = [&](const Person& p) { return Takes(p); };
  const auto fits = [&](const Way& w, i32 way) {
    return std::none_of(people_.begin(), people_.end(), [&](const Person& other) {
      if (&other == &person || !other.placed) return false;
      const Way o = takes(other);
      if (w.outside || o.outside) return other.way == way && other.shown.first == person.shown.first;
      return std::min(w.high.x, o.high.x) - std::max(w.low.x, o.low.x) > kSqueeze && std::min(w.high.y, o.high.y) - std::max(w.low.y, o.low.y) > kSqueeze;
    });
  };
  person.placed = false;
  if (person.standing && online::ContentGame(person.shown.first) == games_[game_]) {
    // Which part of the picture's width something takes, as angles.
    const auto across = [&](const Way& w) {
      const online::Vec3 eye = room_.camera.position - room_.origin, forward = room_.camera.Forward(), right = room_.camera.Right();
      Vec2 range{10.0f, -10.0f};
      for (const online::Vec3 corner : {w.low, w.high, online::Vec3{w.low.x, w.high.y, w.low.z}, online::Vec3{w.high.x, w.low.y, w.low.z}}) {
        const float at = online::Dot(corner - eye, right) / std::max(online::Dot(corner - eye, forward), 0.1f);
        range = {std::min(range.x, at), std::max(range.y, at)};
      }
      return range;
    };
    // The first ways suit them best, but nobody should hide the others, and this machine's player stands in front.
    constexpr float kLessSuited = 0.2f, kBehind = 0.25f;  // against being hidden altogether; for each way, and each metre
    const std::span<const Way> ways = person.standing->Ways();
    float least = 0.0f;
    for (size_t i = 0; i < ways.size(); ++i) {
      if (!fits(ways[i], static_cast<i32>(i))) continue;
      const Vec2 mine = across(ways[i]);
      float cost = kLessSuited * static_cast<float>(i);
      if (person.member.me) cost += kBehind * online::Dot((ways[i].low + ways[i].high) * 0.5f, room_.camera.Forward());
      for (const Person& other : people_) {
        if (&other == &person || !other.placed || ways[i].outside || takes(other).outside) continue;
        const Vec2 theirs = across(takes(other));
        cost += std::max(std::min(mine.y, theirs.y) - std::max(mine.x, theirs.x), 0.0f) / std::max(std::min(mine.y - mine.x, theirs.y - theirs.x), 0.01f);
      }
      if (person.placed && cost >= least) continue;
      least = cost, person.way = static_cast<i32>(i), person.placed = true;
    }
    if (person.placed) return;
  }
  person.way = -1;
  for (const bool squeezed : {false, true}) {
    for (size_t i = 0; i < room_.places.size() && !person.placed; ++i) {
      const bool taken = std::any_of(people_.begin(), people_.end(), [&](const Person& other) { return &other != &person && other.placed && other.way < 0 && other.place == i; });
      person.place = i;
      person.placed = !taken && (squeezed || fits(takes(person), -1));
    }
  }
  if (!person.placed) return;  // more than the room holds: they aren't shown
  person.at = room_.places[person.place].at;
  person.facing = room_.places[person.place].facing;
}

void LobbyRoom::SetVolume(float volume) {
  stage_.SetVolumes(0.0f, volume, 0.0f);
  if (output_ || !ready_ || room_.ride.sounds.empty()) return;
  output_ = platform::OpenAudioOutput(
      kSoundRate, 2, [](i16* frames, int count, void* user) { static_cast<audio::Stage*>(user)->Render(frames, count); }, &stage_);
}

// Plays what is heard of the ride at this moment, and nothing else.
void LobbyRoom::Ride(float dt) {
  rode_ += dt;
  const online::WaitingRoom::Ride& ride = room_.ride;
  if (!output_ || ride.seconds <= 0.0f) return;
  const float at = static_cast<float>(std::fmod(rode_, double{ride.seconds}));
  heard_.resize(ride.sounds.size());
  for (size_t i = 0; i < heard_.size(); ++i) {
    const auto& sound = ride.sounds[i];
    constexpr float kEnough = 0.05f;  // seconds short of the whole round
    const bool on = (at >= sound.from && at < sound.to) || sound.to - sound.from > ride.seconds - kEnough;
    if (on && heard_[i] == 0) heard_[i] = stage_.Play(sound.patch, {.volume = sound.volume});
    if (on || heard_[i] == 0) continue;
    stage_.Stop(heard_[i]);
    heard_[i] = 0;
  }
}

void LobbyRoom::Turn(float turn, float tilt) {
  if (!ready_ || !(room_.highest > room_.lowest)) return;
  turn_ = std::remainder(turn_ + turn, 6.2831853f);
  // The camera's pitch is below 0 where it looks down.
  tilt_ = std::clamp(tilt_ + tilt, room_.lowest + room_.camera.pitch, room_.highest + room_.camera.pitch);
  turned_ = true;
}

void LobbyRoom::OnEvent(const platform::Event& e, float width, bool usable) {
  using platform::EventType;
  switch (e.type) {
    case EventType::MouseMove: {
      constexpr float kAcross = 6.2831853f;  // radians, for the whole width of the window
      if (dragging_ && width > 0.0f) Turn(-(e.x - mouse_.x) / width * kAcross, (e.y - mouse_.y) / width * kAcross);
      mouse_ = {e.x, e.y};
      break;
    }
    case EventType::MouseButtonDown:
    case EventType::MouseButtonUp:
      if (e.mouseButton != platform::MouseButton::Right) break;
      mouse_ = {e.x, e.y};
      dragging_ = usable && e.type == EventType::MouseButtonDown;
      break;
    case EventType::GamepadDisconnected: sticks_.erase(e.gamepadId); break;
    case EventType::GamepadAxisMotion: {
      constexpr float kDeadZone = 0.2f;
      const float value = !usable || std::abs(e.axisValue) < kDeadZone ? 0.0f : e.axisValue;
      if (e.gamepadAxis == platform::GamepadAxis::RightX) sticks_[e.gamepadId].x = value;
      if (e.gamepadAxis == platform::GamepadAxis::RightY) sticks_[e.gamepadId].y = value;
      break;
    }
    default: break;
  }
}

// Walls between the camera and the room fade away, and come back once they aren't.
void LobbyRoom::HideWalls(const online::CameraView& view, float dt) {
  constexpr float kFade = 0.25f;  // seconds
  const bool first = walls_.size() != room_.walls.size();
  walls_.resize(room_.walls.size());
  online::ThingsNow now = room_.things;
  for (const online::CourseThing& thing : std::span(room_.course.things).subspan(std::min(now.things.size(), room_.course.things.size()))) now.things.push_back({thing.shown, 1.0f, thing.pieces});
  for (size_t i = 0; i < walls_.size(); ++i) {
    Wall& w = walls_[i];
    w.away = room_.walls[i].InTheWay(view.position, w.away);
    const float to = w.away ? 0.0f : 1.0f;
    w.strength = first ? to : std::clamp(w.strength + (w.away ? -dt : dt) / kFade, 0.0f, 1.0f);
    const i32 thing = room_.walls[i].thing;
    if (thing < 0 || static_cast<size_t>(thing) >= now.things.size()) continue;
    now.things[static_cast<size_t>(thing)].strength = w.strength;
    if (w.strength <= 0.0f) now.things[static_cast<size_t>(thing)].shown = false;
  }
  renderer_.SetThings(now);
}

online::Placement LobbyRoom::Stands(const Person& p) const {
  online::Placement place = PlaceOf(p.way >= 0 ? room_.origin : p.at, p.way >= 0 ? 0.0f : p.facing);
  if (swingLeft_ > 0.0f) place = online::Combine(place, PlaceOf(room_.middle - PlaceOf({}, Swing()).Point(room_.middle), Swing()));
  return place;
}

void LobbyRoom::Update(const std::vector<Member>& members, float dt) {
  constexpr float kSwings = 0.8f;  // seconds
  time_ += dt;
  swingLeft_ = std::max(swingLeft_ - dt / kSwings, 0.0f);
  Vec2 stick;
  for (const auto& [id, at] : sticks_) stick = stick + at;
  constexpr float kTurnPace = 2.2f;  // radians a second
  if (stick.x != 0.0f || stick.y != 0.0f) Turn(-std::clamp(stick.x, -1.0f, 1.0f) * kTurnPace * dt, std::clamp(stick.y, -1.0f, 1.0f) * kTurnPace * 0.6f * dt);
  std::vector<Person> people;
  for (const Member& m : members) {
    const auto known = std::find_if(people_.begin(), people_.end(), [&](const Person& p) { return p.member.id == m.id; });
    people.emplace_back(known == people_.end() ? Person{} : std::move(*known)).member = m;
    if (known != people_.end()) people_.erase(known);
  }
  people_ = std::move(people);
  TakeLoaded();
  LoadNext();
  if (ready_) {
    Ride(dt);
    for (Person& p : people_) {
      if (!p.placed) FindPlace(p);
      if (!p.placed) continue;
      const online::Placement stands = Stands(p);
      p.head = stands.offset + online::Vec3{0.0f, 0.0f, kUsualHead};
      if (!p.standing) continue;
      p.standing->Step({.waits = true, .way = p.way}, dt);
      p.head = stands.Point(p.standing->Now().head);
    }
  }

  std::vector<online::CourseFigure> figures;
  for (const Person& p : people_) {
    online::CourseFigure& figure = figures.emplace_back();
    figure.shown = p.standing && p.figure >= 0 && p.placed;
    if (!figure.shown) continue;
    const online::Standing::State& now = p.standing->Now();
    const online::Placement place = Stands(p);
    figure.figure = p.figure;
    for (const online::Placement& bone : now.bones) figure.bones.push_back(online::Combine(bone, place));
    figure.shapes = now.shapes;
    figure.board = place;
    if (now.spray && online::ContentGame(p.shown.first) == thrownGame_) {
      auto spray = std::make_shared<online::RiderSpray>(*now.spray);
      for (auto& puff : spray->puffs) puff.place = place.Point(puff.place), puff.moved = place.Direction(puff.moved);
      figure.spray = std::move(spray);
    }
  }
  renderer_.SetFigures(figures);
}

online::CameraView LobbyRoom::Camera(Vec2 size) const {
  online::CameraView view = online::TurnedAround(room_.camera, room_.middle, turn_ + Swing(), tilt_);
  // On a narrower screen, or with larger menus, the lobby's rows take more of the picture: everybody is shown smaller and
  // further to the right, beside them.
  constexpr float kWide = 16.0f / 9.0f, kMostNarrow = 1.8f;
  const float aspect = size.y > 0.0f ? std::max(size.x / size.y, 0.1f) : kWide;
  if (const float narrow = std::min(1920.0f * ui::ScreenScale(size) * uiScale_ / std::max(size.x, 1.0f), kMostNarrow); narrow > 1.0f) {
    view.fieldOfView = 2.0f * std::atan(std::tan(view.fieldOfView * 0.5f) * std::max(kWide / aspect, 1.0f) * (0.5f + 0.5f * narrow));
    view.position = view.position - view.Right() * (1.7f * (narrow - 1.0f));
  }
  if (const auto& ride = room_.ride; ride.seconds > 0.0f && !ride.moments.empty()) {
    const double at = std::fmod(rode_, double{ride.seconds}) / ride.seconds * static_cast<double>(ride.moments.size());
    const size_t now = std::min(static_cast<size_t>(at), ride.moments.size() - 1);
    const auto &a = ride.moments[now], &b = ride.moments[(now + 1) % ride.moments.size()];
    const float between = static_cast<float>(at - static_cast<double>(now));
    view.position.z += a.up + (b.up - a.up) * between;
    view.roll += a.roll + (b.roll - a.roll) * between;
  }
  return view;
}

launcher::LobbyScene LobbyRoom::Scene(Vec2 size) const {
  launcher::LobbyScene scene;
  scene.shown = ready_;
  scene.turns = turned_;
  if (!ready_) return scene;
  const online::CameraView view = Camera(size);
  const online::Vec3 forward = view.Forward(), right = view.Right(), up = online::Cross(right, forward);
  const float fy = 1.0f / std::tan(view.fieldOfView * 0.5f), fx = fy * size.y / std::max(size.x, 1.0f);
  for (const Person& p : people_) {
    launcher::LobbyScene::Person& to = scene.people.emplace_back();
    const online::Vec3 head = p.head + online::Vec3{0.0f, 0.0f, kOverHead} - view.position;
    const float ahead = online::Dot(head, forward);
    if (!p.placed || !(ahead > 0.1f)) continue;
    to.placed = true;
    to.shown = p.standing != nullptr;
    to.away = ahead;
    const auto shown = [&](online::Vec3 at) {
      const online::Vec3 there = at - view.position;
      const float before = std::max(online::Dot(there, forward), 0.1f);
      return Vec2{0.5f + 0.5f * fx * online::Dot(there, right) / before, 0.5f - 0.5f * fy * online::Dot(there, up) / before};
    };
    to.head = shown(p.head + online::Vec3{0.0f, 0.0f, kOverHead});
    // As a board as wide and high as what they do takes, through its middle and facing the eye.
    auto takes = Takes(p);
    if (takes.outside) {  // about where they are now
      const online::Vec3 at = p.head - room_.origin;
      takes.low = at - online::Vec3{0.3f, 0.3f, 1.0f}, takes.high = at + online::Vec3{0.3f, 0.3f, 0.1f};
    }
    const online::Vec3 low = room_.origin + takes.low, high = room_.origin + takes.high;
    const online::Vec3 middle = room_.middle + PlaceOf({}, takes.outside ? 0.0f : Swing()).Point((low + high) * 0.5f - room_.middle);
    const float half = 0.5f * (std::abs((high.x - low.x) * right.x) + std::abs((high.y - low.y) * right.y));
    const Vec2 a = shown(online::Vec3{middle.x, middle.y, high.z} - right * half), b = shown(online::Vec3{middle.x, middle.y, low.z} + right * half);
    to.body = {std::min(a.x, b.x), std::min(a.y, b.y), std::abs(b.x - a.x), std::abs(b.y - a.y)};
  }
  return scene;
}

void LobbyRoom::Draw(rhi::CommandList& cl, const Rect& area, float dt) {
  const online::CameraView view = Camera({area.w, area.h});
  turned_ = false;
  HideWalls(view, dt);
  renderer_.Prepare(cl, view, area, time_, dt);
  renderer_.Draw(cl, view, area);
}

}  // namespace ssx::app
