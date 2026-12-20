#include "online_view.h"

#include "ssx/core/log.h"
#include "ssx/platform/time.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace ssx::app {
namespace {

constexpr float kDeadZone = 0.15f;
constexpr float kLookPerPixel = 0.0025f;  // radians
constexpr float kHintSeconds = 8.0f;
constexpr double kCountdown = 3.0;       // seconds that are counted
constexpr double kBeforeCountdown = 1.5;  // and to look around before that
constexpr double kGoShows = 1.0;

float Stick(float value) {
  const float size = std::abs(value);
  return size < kDeadZone ? 0.0f : std::copysign((size - kDeadZone) / (1.0f - kDeadZone), value);
}

std::string TimeText(double seconds) {
  const i64 hundredths = static_cast<i64>(seconds * 100.0);
  return std::format("{}:{:02}.{:02}", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
}

}  // namespace

OnlineView::OnlineView(rhi::Device& device, std::unique_ptr<online::Content> content, std::unique_ptr<online::Style> style, std::string courseId,
                       std::string characterId)
    : device_(device), content_(std::move(content)), style_(std::move(style)), courseId_(std::move(courseId)), characterId_(std::move(characterId)), renderer_(device) {
  if (!renderer_.Init()) {
    error_ = "The course can't be drawn on this graphics card.";
    loaded_ = true;
    return;
  }
  loader_ = std::thread([this] {
    const double start = platform::NowSeconds();
    ok_ = content_->LoadCourse(courseId_, course_, &error_);
    if (ok_ && online::ValidCourse(course_, &error_)) {
      ground_ = online::Ground(course_.ground, course_.solidShapes, course_.solids, course_.motions, course_.paths, course_.rails);
      log::Info("SSX Online: {} read in {:.0f} ms ({} materials, {} textures, {} light maps, {} pieces of ground, {} solid things of which {} move)", courseId_,
                (platform::NowSeconds() - start) * 1000.0, course_.materials.size(), course_.textures.size(), course_.lightMaps.size(),
                course_.ground.size(), course_.solids.size(), ground_.Moving());
    }
    const double riderStart = platform::NowSeconds();
    std::string why;
    hasCharacter_ = ok_ && content_->LoadCharacter(characterId_, character_, &why);
    if (hasCharacter_) {
      log::Info("SSX Online: {} read in {:.0f} ms ({} bones, {} triangles, {} textures)", character_.id, (platform::NowSeconds() - riderStart) * 1000.0,
                character_.figure.intoBones.size(), character_.figure.indices.size() / 3, character_.figure.textures.size());
    } else if (ok_) {
      log::Warn("SSX Online: riding without a figure: {}", why);
    }
    if (ok_) {
      hud_ = content_->LoadHud(&why);
      if (!hud_) log::Warn("SSX Online: a plain race display, as the game's own can't be read: {}", why);
    }
    loaded_ = true;
  });
}

OnlineView::~OnlineView() {
  if (loader_.joinable()) loader_.join();
  for (render::CanvasImage& image : hudImages_) render::DestroyCanvasImage(device_, image);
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
  switch (e.type) {
    case EventType::KeyDown:
    case EventType::KeyUp:
      if (e.key < platform::Key::Count) keys_[static_cast<size_t>(e.key)] = e.type == EventType::KeyDown;
      if (e.type == EventType::KeyDown && !e.repeat && e.key == platform::Key::Escape) leave_ = true;
      if (e.type == EventType::KeyDown && !e.repeat && e.key == platform::Key::C) flying_ = !flying_;
      if (e.type == EventType::KeyDown && !e.repeat && e.key == platform::Key::Enter) again_ = true;
      break;
    case EventType::GamepadDisconnected:
      std::erase_if(pads_, [&](const Pad& p) { return p.id == e.gamepadId; });
      break;
    case EventType::GamepadAxisMotion:
      switch (e.gamepadAxis) {
        case platform::GamepadAxis::LeftX: FindPad(e.gamepadId).axes[0] = e.axisValue; break;
        case platform::GamepadAxis::LeftY: FindPad(e.gamepadId).axes[1] = e.axisValue; break;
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
      if (const size_t button = static_cast<size_t>(e.gamepadButton); button < std::size(FindPad(e.gamepadId).down)) FindPad(e.gamepadId).down[button] = down;
      if (down && e.gamepadButton == GamepadButton::Start) leave_ = true;
      if (down && e.gamepadButton == GamepadButton::North) flying_ = !flying_;
      if (down && e.gamepadButton == GamepadButton::South) again_ = true;
      break;
    }
    case EventType::MouseButtonDown:
    case EventType::MouseButtonUp:
      if (e.mouseButton == platform::MouseButton::Left) looking_ = e.type == EventType::MouseButtonDown;
      mouse_ = Vec2(e.x, e.y);
      break;
    case EventType::MouseMove:
      if (looking_) mouseMoved_ = mouseMoved_ + (Vec2(e.x, e.y) - mouse_);
      mouse_ = Vec2(e.x, e.y);
      break;
    default: break;
  }
}

online::FreeCameraInput OnlineView::ReadInput() const {
  using platform::Key;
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

online::RideInput OnlineView::ReadRiding() const {
  using platform::GamepadButton;
  using platform::Key;
  online::RideInput in;
  const auto held = [&](Key key) { return keys_[static_cast<size_t>(key)]; };
  const auto steer = [&in](bool left, bool right, bool up, bool down) {
    in.x += (right ? 1.0f : 0.0f) - (left ? 1.0f : 0.0f);
    in.y += (up ? 1.0f : 0.0f) - (down ? 1.0f : 0.0f);
  };
  if (!script_.empty()) {
    const auto now = [&](std::string_view what) { return Scripted(what); };
    steer(now("left"), now("right"), now("up"), now("down"));
    in.jump = now("jump");
    in.boost = now("boost");
    in.trickX = (now("spin-right") ? 1.0f : 0.0f) - (now("spin-left") ? 1.0f : 0.0f);
    in.trickY = (now("flip-forward") ? 1.0f : 0.0f) - (now("flip-back") ? 1.0f : 0.0f);
    for (u8 i = 0; i < 4; ++i) in.grips |= now(std::format("grab{}", i + 1)) ? static_cast<u8>(1 << i) : u8{0};
    in.reset = now("reset");
    if (now("follow") && line_) {
      const online::RiderState& me = rider_->State();
      const online::Vec3 way = line_->Ahead(8.0f + online::Length(me.velocity) * 0.5f) - me.board.offset;
      const online::Vec3 going = online::Length(me.velocity) > 2.0f ? me.velocity : me.board.y;
      if (steps_ % 240 == 239 && online::Length(me.board.offset - followedFrom_) < 5.0f && (!race_ || race_->Phase() == online::RidePhase::Riding)) in.reset = true;
      in.x = std::clamp(std::remainder(std::atan2(going.y, going.x) - std::atan2(way.y, way.x), 6.2831853f) * 2.5f, -1.0f, 1.0f);
    }
    return in;
  }
  const auto trick = [&in](bool left, bool right, bool up, bool down) {
    in.trickX += (right ? 1.0f : 0.0f) - (left ? 1.0f : 0.0f);
    in.trickY += (up ? 1.0f : 0.0f) - (down ? 1.0f : 0.0f);
  };
  steer(held(Key::A), held(Key::D), held(Key::W), held(Key::S));
  trick(held(Key::Left), held(Key::Right), held(Key::Up), held(Key::Down));
  const auto grip = [&in](bool held, u8 which) { in.grips |= held ? which : u8{0}; };
  grip(held(Key::I), 1), grip(held(Key::K), 2), grip(held(Key::O), 4), grip(held(Key::L), 8);
  in.jump = held(Key::Space);
  in.boost = held(Key::E);
  in.reset = held(Key::R);
  for (const Pad& p : pads_) {
    const auto down = [&](GamepadButton b) { return p.down[static_cast<size_t>(b)]; };
    in.x += Stick(p.axes[0]);
    in.y -= Stick(p.axes[1]);
    trick(down(GamepadButton::DPadLeft), down(GamepadButton::DPadRight), down(GamepadButton::DPadUp), down(GamepadButton::DPadDown));
    constexpr float kPulled = 0.4f;  // of a trigger
    grip(down(GamepadButton::LeftShoulder), 1), grip(p.axes[4] > kPulled, 2), grip(down(GamepadButton::RightShoulder), 4), grip(p.axes[5] > kPulled, 8);
    in.jump |= down(GamepadButton::South);
    in.boost |= down(GamepadButton::West);
    in.reset |= down(GamepadButton::Back);
  }
  in.x = std::clamp(in.x, -1.0f, 1.0f);
  in.y = std::clamp(in.y, -1.0f, 1.0f);
  in.trickX = std::clamp(in.trickX, -1.0f, 1.0f);
  in.trickY = std::clamp(in.trickY, -1.0f, 1.0f);
  return in;
}

bool OnlineView::Scripted(std::string_view what) const {
  return std::any_of(script_.begin(), script_.end(), [&](const Held& h) { return h.what == what && steps_ >= h.from && steps_ < h.to; });
}

// Puts the rider at the start, behind a gate that opens after the countdown.
void OnlineView::StartRace() {
  rider_ = style_->NewRider(ground_, route_, moves_, start_, startDirection_);
  before_ = shown_ = rider_->State();
  stepsDue_ = 0.0;
  steps_ = 0;
  bestNow_ = again_ = false;
  counted_ = script_.empty() || Scripted("race");
  line_ = std::make_unique<online::RouteFollower>(route_.lines);
  line_->Start(start_, startDirection_);
  race_.reset();
  if (!route_.Known()) return;
  race_ = std::make_unique<online::Race>(route_, style_->StepSeconds());
  race_->Start(start_, startDirection_, counted_ ? kCountdown + kBeforeCountdown : 0.0);
}

bool OnlineView::SetScript(const std::string& script) {
  for (size_t at = 0; at < script.size();) {
    const size_t end = std::min(script.find(',', at), script.size());
    const std::string item = script.substr(at, end - at);
    const size_t from = item.find('@'), to = item.find('-', from == std::string::npos ? 0 : from);
    if (from == std::string::npos || to == std::string::npos) return false;
    script_.push_back({item.substr(0, from), std::atoi(item.c_str() + from + 1), std::atoi(item.c_str() + to + 1)});
    at = end + 1;
  }
  return !script_.empty();
}

// The rider moves in steps of the style's length, whatever the frame rate; what is drawn lies between two of them.
void OnlineView::Ride(float dt) {
  const double step = style_->StepSeconds();
  constexpr double kMostBehind = 0.1;  // seconds: after a hitch the ride goes on from there
  stepsDue_ = script_.empty() ? std::min(stepsDue_ + dt / step, kMostBehind / step) : Scripted("fast") ? 20.0 : 1.0;
  online::RideInput input = flying_ ? online::RideInput{} : ReadRiding();
  for (; stepsDue_ >= 1.0; stepsDue_ -= 1.0, ++steps_) {
    before_ = rider_->State();
    ground_.MoveTo(time_ + dt - (stepsDue_ - 1.0) * step, step);
    const online::RidePhase phase = race_ ? race_->Phase() : online::RidePhase::Riding;
    if (!script_.empty()) input = ReadRiding();
    input.phase = phase;
    rider_->Step(input);
    const online::RiderState& now = rider_->State();
    if (race_) {
      race_->Step(now.board.offset, now.velocity);
      if (phase == online::RidePhase::Riding && race_->Phase() == online::RidePhase::Finished) {
        bestNow_ = best_ == 0.0 || race_->Time() < best_;
        if (bestNow_) best_ = race_->Time();
        log::Info("SSX Online: finished in {}", TimeText(race_->Time()));
      }
    }
    if (steps_ % 240 == 0) followedFrom_ = now.board.offset;
    if (!script_.empty()) line_->Step(now.board.offset, now.velocity, steps_ % 60 == 0);
    if (!script_.empty() && steps_ % 60 == 0) {
      log::Info("SSX Online: step {}: at {:.2f} {:.2f} {:.2f}, {:.1f} km/h, {:.0f} m left, boost {:.2f}{}{}", steps_, now.board.offset.x, now.board.offset.y,
                now.board.offset.z, online::Length(now.velocity) * 3.6f, race_ ? race_->Left() : 0.0f, now.boost, now.onRail ? ", on a rail" : now.inAir ? ", in the air" : "",
                now.down > 0.0f ? ", down" : "");
    }
  }
  shown_ = script_.empty() ? online::Between(before_, rider_->State(), static_cast<float>(stepsDue_)) : rider_->State();
  const online::CourseFigure figure{figure_, shown_.bones, shown_.shapes, ground_.Sun(shown_.bones.empty() ? shown_.board.offset : shown_.bones[0].offset),
                                    shown_.bones.empty() ? online::Standing(shown_) : shown_.board, shown_.crouch};
  renderer_.SetFigures({&figure, 1});
}

OnlineView::State OnlineView::Update(float dt) {
  if (state_ == State::Loading && loaded_) {
    if (loader_.joinable()) loader_.join();
    if (ok_ && renderer_.SetCourse(course_)) {
      state_ = State::Showing;
      courseName_ = course_.name;
      camera_.LookFrom(course_.start, course_.startDirection, course_.world);
      if (style_ && ground_.Count() > 0) {
        figure_ = hasCharacter_ ? renderer_.AddFigure(character_.figure) : -1;
        moves_ = figure_ >= 0 ? character_.moves : nullptr;
        route_ = std::move(course_.route);
        start_ = course_.start;
        startDirection_ = course_.startDirection;
        if (from_) std::tie(start_, startDirection_) = *from_;
        if (!route_.Known()) log::Warn("SSX Online: {} has no way to its finish", courseId_);
        StartRace();
      } else {
        flying_ = true;
      }
    } else {
      state_ = State::Failed;
      if (error_.empty()) error_ = "The course can't be drawn.";
      log::Error("SSX Online: {}", error_);
    }
    course_ = {};  // the graphics card has it now
    character_ = {};
  }
  if (state_ == State::Showing) {
    shownFor_ += dt;
    if (!rider_) flying_ = true;
    if (again_ && race_ && race_->Phase() == online::RidePhase::Finished && race_->Clock() - race_->Time() > 1.0) StartRace();
    again_ = false;
    if (rider_) Ride(dt);
    if (flying_) {
      camera_.Update(ReadInput(), dt);
      camera_.Turn(mouseMoved_.x * kLookPerPixel, -mouseMoved_.y * kLookPerPixel);
    }
  }
  mouseMoved_ = {};
  return state_;
}

void OnlineView::DrawOverlay(render::Canvas& canvas, const ui::Theme& theme, Vec2 size) {
  const float s = size.y / 1080.0f;
  const auto line = [&](render::FontId font, float px, float y, const std::string& text, float alpha) {
    const Vec2 at(64.0f * s, y * s);
    const float room = size.x - 2.0f * at.x, width = canvas.MeasureText(font, px * s, text);
    if (width > room && room > 0.0f) px *= room / width;  // a narrow picture
    canvas.DrawTextBaseline(font, px * s, at + Vec2(2.0f * s, 2.0f * s), Color(0, 0, 0, 0.6f * alpha), text);
    canvas.DrawTextBaseline(font, px * s, at, Color(1, 1, 1, alpha), text);
  };
  if (state_ != State::Showing) return;
  if (!flying_ && !fixedView_ && shown_.fade > 0.0f) canvas.FillRect(Rect(0, 0, size.x, size.y), Color(1, 1, 1, shown_.fade));
  const float alpha = std::clamp(kHintSeconds - shownFor_, 0.0f, 1.0f);
  const bool pad = !pads_.empty(), racing = !flying_ && !fixedView_ && race_;
  std::vector<std::string> hints{
      courseName_,
      pad ? "Left stick steers \xC2\xB7 hold and let go A to jump \xC2\xB7 X boosts" : "W A S D steers \xC2\xB7 hold and let go Space to jump \xC2\xB7 E boosts",
      pad ? "D-pad spins and flips in the air \xC2\xB7 shoulders and triggers grab" : "Arrows spin and flip in the air \xC2\xB7 I K O L grab",
      pad ? "Land on rails to slide \xC2\xB7 Back resets \xC2\xB7 Y flies around" : "Land on rails to slide \xC2\xB7 R resets \xC2\xB7 C flies around"};
  if (racing && hud_) {
    const bool finished = race_->Phase() == online::RidePhase::Finished;
    if (finished) hints = {pad ? "A to race again  \xC2\xB7  Start to leave" : "Enter to race again  \xC2\xB7  Esc to leave"};
    DrawHud(canvas, size, hints, finished ? 1.0f : alpha);
    return;
  }
  if (racing) DrawRace(canvas, theme, size);
  if (alpha <= 0.0f) return;
  line(theme.fontBold, 56, 865, hints[0], alpha);
  for (size_t i = 1; i < hints.size(); ++i) line(theme.fontSemiBold, 30, 870.0f + 40.0f * static_cast<float>(i), hints[i], alpha);
}

// The race as the game itself shows it.
void OnlineView::DrawHud(render::Canvas& canvas, Vec2 size, std::vector<std::string> lines, float lineFade) {
  if (hudImages_.empty()) {
    for (const Image& picture : hud_->Pictures()) hudImages_.push_back(render::MakeCanvasImage(device_, picture));
  }
  const float scale = std::min(size.y / 480.0f, size.x / 640.0f), top = (size.y - 480.0f * scale) * 0.5f;  // a tall window has bars of its own
  online::HudView view;
  view.width = size.x / scale;
  view.phase = race_->Phase();
  view.starts = counted_;
  view.clock = race_->Clock();
  view.time = race_->Time();
  view.best = best_;
  view.bestNow = bestNow_;
  view.length = race_->Whole();
  view.distance = view.length - race_->Left();
  view.speed = online::Length(shown_.velocity);
  view.boost = shown_.boost;
  view.boostComing = shown_.boostComing;
  view.backwards = shown_.backwards;
  view.lines = std::move(lines);
  view.lineFade = lineFade;
  hudQuads_.clear();
  hud_->Draw(view, hudQuads_);
  for (const online::HudQuad& q : hudQuads_) {
    const Rect at(q.at.x * scale, top + q.at.y * scale, q.size.x * scale, q.size.y * scale);
    if (q.picture < 0) canvas.FillRect(at, q.colour);
    else if (static_cast<size_t>(q.picture) < hudImages_.size()) canvas.DrawImagePart(hudImages_[static_cast<size_t>(q.picture)], Rect(q.from.x, q.from.y, q.to.x - q.from.x, q.to.y - q.from.y), at, q.colour);
  }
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
  const double clock = race_->Clock();
  if (race_->Phase() == online::RidePhase::Finished) {
    const float in = static_cast<float>(std::clamp((clock - race_->Time()) * 3.0, 0.0, 1.0));
    const Rect plate(size.x * 0.5f - 420.0f * s, 110.0f * s, 840.0f * s, 400.0f * s);
    canvas.FillRect(plate, Color(0.03f, 0.05f, 0.12f, 0.72f * in), 24.0f * s);
    const float x = size.x * 0.5f;
    text(theme.fontBold, 52, Vec2(x, 190.0f * s), 0.5f, "Finish", Color(1, 1, 1, in));
    text(theme.fontBold, 130, Vec2(x, 330.0f * s), 0.5f, TimeText(race_->Time()), Color(gold.r, gold.g, gold.b, in));
    text(theme.fontSemiBold, 34, Vec2(x, 400.0f * s), 0.5f, bestNow_ ? "Best time so far" : "Best " + TimeText(best_), Color(1, 1, 1, in));
    text(theme.fontSemiBold, 30, Vec2(x, 470.0f * s), 0.5f,
         pads_.empty() ? "Enter to race again  \xC2\xB7  Esc to leave" : "A to race again  \xC2\xB7  Start to leave", Color(1, 1, 1, 0.8f * in));
    return;
  }
  text(theme.fontBold, 64, Vec2(right, 110.0f * s), 1.0f, TimeText(race_->Time()), white);
  const float speed = online::Length(shown_.velocity) * 3.6f;
  text(theme.fontBold, 84, Vec2(right - canvas.MeasureText(theme.fontSemiBold, 32 * s, "km/h") - 14.0f * s, 1000.0f * s), 1.0f, std::format("{:.0f}", speed), white);
  text(theme.fontSemiBold, 32, Vec2(right, 1000.0f * s), 1.0f, "km/h", white);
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
  time_ += dt;
  renderer_.Prepare(cl, View(), area, time_, dt);
}
void OnlineView::Draw(rhi::CommandList& cl, const Rect& area) { renderer_.Draw(cl, View(), area); }

}  // namespace ssx::app
