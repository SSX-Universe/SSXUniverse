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

float Stick(float value) {
  const float size = std::abs(value);
  return size < kDeadZone ? 0.0f : std::copysign((size - kDeadZone) / (1.0f - kDeadZone), value);
}

}  // namespace

OnlineView::OnlineView(rhi::Device& device, std::unique_ptr<online::Content> content, std::unique_ptr<online::Style> style, std::string courseId,
                       std::string characterId)
    : content_(std::move(content)), style_(std::move(style)), courseId_(std::move(courseId)), characterId_(std::move(characterId)), renderer_(device) {
  if (!renderer_.Init()) {
    error_ = "The course can't be drawn on this graphics card.";
    loaded_ = true;
    return;
  }
  loader_ = std::thread([this] {
    const double start = platform::NowSeconds();
    ok_ = content_->LoadCourse(courseId_, course_, &error_);
    if (ok_ && online::ValidCourse(course_, &error_)) {
      ground_ = online::Ground(course_.ground, course_.solidShapes, course_.solids, course_.motions, course_.paths);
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
    loaded_ = true;
  });
}

OnlineView::~OnlineView() {
  if (loader_.joinable()) loader_.join();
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
    const auto now = [&](std::string_view what) {
      return std::any_of(script_.begin(), script_.end(), [&](const Held& h) { return h.what == what && steps_ >= h.from && steps_ < h.to; });
    };
    steer(now("left"), now("right"), now("up"), now("down"));
    in.jump = now("jump");
    in.boost = now("boost");
    in.reset = now("reset");
    return in;
  }
  steer(held(Key::A) || held(Key::Left), held(Key::D) || held(Key::Right), held(Key::W) || held(Key::Up), held(Key::S) || held(Key::Down));
  in.jump = held(Key::Space);
  in.boost = held(Key::E);
  in.reset = held(Key::R);
  for (const Pad& p : pads_) {
    const auto down = [&](GamepadButton b) { return p.down[static_cast<size_t>(b)]; };
    in.x += Stick(p.axes[0]);
    in.y -= Stick(p.axes[1]);
    steer(down(GamepadButton::DPadLeft), down(GamepadButton::DPadRight), down(GamepadButton::DPadUp), down(GamepadButton::DPadDown));
    in.jump |= down(GamepadButton::South);
    in.boost |= down(GamepadButton::West);
    in.reset |= down(GamepadButton::Back);
  }
  in.x = std::clamp(in.x, -1.0f, 1.0f);
  in.y = std::clamp(in.y, -1.0f, 1.0f);
  return in;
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
  stepsDue_ = script_.empty() ? std::min(stepsDue_ + dt / step, kMostBehind / step) : 1.0;
  const online::RideInput input = flying_ ? online::RideInput{} : ReadRiding();
  for (; stepsDue_ >= 1.0; stepsDue_ -= 1.0, ++steps_) {
    before_ = rider_->State();
    ground_.MoveTo(time_ + dt - (stepsDue_ - 1.0) * step, step);
    rider_->Step(input);
    if (!script_.empty() && steps_ % 60 == 0) {
      const online::RiderState& now = rider_->State();
      log::Info("SSX Online: step {}: at {:.2f} {:.2f} {:.2f}, {:.1f} km/h{}{}", steps_, now.board.offset.x, now.board.offset.y, now.board.offset.z,
                online::Length(now.velocity) * 3.6f, now.inAir ? ", in the air" : "", now.down > 0.0f ? ", down" : "");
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
        rider_ = style_->NewRider(ground_, figure_ >= 0 ? character_.moves : nullptr, course_.start, course_.startDirection);
        before_ = shown_ = rider_->State();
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
    if (rider_) Ride(dt);
    if (flying_) {
      camera_.Update(ReadInput(), dt);
      camera_.Turn(mouseMoved_.x * kLookPerPixel, -mouseMoved_.y * kLookPerPixel);
    }
  }
  mouseMoved_ = {};
  return state_;
}

void OnlineView::DrawOverlay(render::Canvas& canvas, const ui::Theme& theme, Vec2 size) const {
  const float s = size.y / 1080.0f;
  const auto line = [&](render::FontId font, float px, float y, const std::string& text, float alpha) {
    const Vec2 at(64.0f * s, y * s);
    const float room = size.x - 2.0f * at.x, width = canvas.MeasureText(font, px * s, text);
    if (width > room && room > 0.0f) px *= room / width;  // a narrow picture
    canvas.DrawTextBaseline(font, px * s, at + Vec2(2.0f * s, 2.0f * s), Color(0, 0, 0, 0.6f * alpha), text);
    canvas.DrawTextBaseline(font, px * s, at, Color(1, 1, 1, alpha), text);
  };
  if (state_ == State::Loading) {
    line(theme.fontBold, 56, 980, "Loading course", 1.0f);
    return;
  }
  if (!flying_ && !fixedView_ && shown_.fade > 0.0f) canvas.FillRect(Rect(0, 0, size.x, size.y), Color(1, 1, 1, shown_.fade));
  const float alpha = std::clamp(kHintSeconds - shownFor_, 0.0f, 1.0f);
  if (alpha <= 0.0f) return;
  line(theme.fontBold, 56, 940, courseName_, alpha);
  line(theme.fontSemiBold, 30, 985,
       pads_.empty() ? "W A S D to ride  \xC2\xB7  hold and let go Space to jump  \xC2\xB7  E boosts  \xC2\xB7  R resets  \xC2\xB7  C to fly around  \xC2\xB7  Esc to leave"
                     : "Left stick to ride  \xC2\xB7  hold and let go A to jump  \xC2\xB7  X boosts  \xC2\xB7  Back resets  \xC2\xB7  Y to fly around  \xC2\xB7  Start to leave",
       alpha);
}

void OnlineView::Prepare(rhi::CommandList& cl, const Rect& area, float dt) {
  time_ += dt;
  renderer_.Prepare(cl, View(), area, time_, dt);
}
void OnlineView::Draw(rhi::CommandList& cl, const Rect& area) { renderer_.Draw(cl, View(), area); }

}  // namespace ssx::app
