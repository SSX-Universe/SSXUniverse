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

OnlineView::OnlineView(rhi::Device& device, std::unique_ptr<online::Content> content, std::string courseId)
    : content_(std::move(content)), courseId_(std::move(courseId)), renderer_(device) {
  if (!renderer_.Init()) {
    error_ = "The course can't be drawn on this graphics card.";
    loaded_ = true;
    return;
  }
  loader_ = std::thread([this] {
    const double start = platform::NowSeconds();
    ok_ = content_->LoadCourse(courseId_, course_, &error_);
    if (ok_) {
      log::Info("SSX Online: {} read in {:.0f} ms ({} materials, {} textures, {} light maps)", courseId_,
                (platform::NowSeconds() - start) * 1000.0, course_.materials.size(), course_.textures.size(), course_.lightMaps.size());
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
      if (e.gamepadButton == GamepadButton::South || e.gamepadButton == GamepadButton::RightShoulder) FindPad(e.gamepadId).fast = down;
      if (down && (e.gamepadButton == GamepadButton::East || e.gamepadButton == GamepadButton::Start)) leave_ = true;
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
    if (p.fast) in.faster = 1.0f;
  }
  return in;
}

OnlineView::State OnlineView::Update(float dt) {
  if (state_ == State::Loading && loaded_) {
    if (loader_.joinable()) loader_.join();
    if (ok_ && renderer_.SetCourse(course_)) {
      state_ = State::Showing;
      courseName_ = course_.name;
      camera_.LookFrom(course_.start, course_.startDirection, course_.world);
    } else {
      state_ = State::Failed;
      if (error_.empty()) error_ = "The course can't be drawn.";
      log::Error("SSX Online: {}", error_);
    }
    course_ = {};  // the graphics card has it now
  }
  if (state_ == State::Showing) {
    shownFor_ += dt;
    camera_.Update(ReadInput(), dt);
    camera_.Turn(mouseMoved_.x * kLookPerPixel, -mouseMoved_.y * kLookPerPixel);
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
  const float alpha = std::clamp(kHintSeconds - shownFor_, 0.0f, 1.0f);
  if (alpha <= 0.0f) return;
  line(theme.fontBold, 56, 940, courseName_, alpha);
  line(theme.fontSemiBold, 30, 985,
       pads_.empty() ? "W A S D to fly  \xC2\xB7  hold the mouse button to look  \xC2\xB7  Q and E down and up  \xC2\xB7  Space faster  \xC2\xB7  Esc to leave"
                     : "Left stick to fly  \xC2\xB7  right stick to look  \xC2\xB7  triggers down and up  \xC2\xB7  A faster  \xC2\xB7  B to leave",
       alpha);
}

void OnlineView::Prepare(rhi::CommandList& cl, const Rect& area, float dt) {
  time_ += dt;
  renderer_.Prepare(cl, View(), area, time_, dt);
}
void OnlineView::Draw(rhi::CommandList& cl, const Rect& area) { renderer_.Draw(cl, View(), area); }

}  // namespace ssx::app
