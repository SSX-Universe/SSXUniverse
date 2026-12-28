#include "look_controls.h"

#include <algorithm>
#include <cmath>

namespace ssx::app {
namespace {

constexpr float kTurn = 3.14f;    // radians a second
constexpr float kCloser = 2.5f;   // of the whole way, a second
constexpr float kDeadZone = 0.2f;

}  // namespace

void LookControls::OnEvent(const platform::Event& e) {
  using platform::EventType;
  using platform::GamepadAxis;
  using platform::GamepadButton;
  switch (e.type) {
    case EventType::KeyDown:
    case EventType::KeyUp:
      if (e.key < platform::Key::Count) keys_[static_cast<size_t>(e.key)] = e.type == EventType::KeyDown;
      break;
    case EventType::GamepadDisconnected: pads_.erase(e.gamepadId); break;
    case EventType::GamepadAxisMotion: {
      const float value = std::abs(e.axisValue) < kDeadZone ? 0.0f : e.axisValue;
      if (e.gamepadAxis == GamepadAxis::RightX) pads_[e.gamepadId].x = value;
      if (e.gamepadAxis == GamepadAxis::RightY) pads_[e.gamepadId].y = value;
      break;
    }
    case EventType::GamepadButtonDown:
    case EventType::GamepadButtonUp:
      if (e.gamepadButton == GamepadButton::RightShoulder) pads_[e.gamepadId].closer = e.type == EventType::GamepadButtonDown;
      if (e.gamepadButton == GamepadButton::LeftShoulder) pads_[e.gamepadId].away = e.type == EventType::GamepadButtonDown;
      break;
    case EventType::MouseMove:
      if (dragging_ && stage.w > 0.0f) look.turn += (e.x - mouse_.x) / stage.w * 6.28f;
      mouse_ = {e.x, e.y};
      break;
    case EventType::MouseButtonDown:
    case EventType::MouseButtonUp:
      if (e.mouseButton == platform::MouseButton::Left) dragging_ = e.type == EventType::MouseButtonDown && mouse_.x > stage.x;
      break;
    case EventType::MouseWheel:
      if (mouse_.x > stage.x) look.closer = std::clamp(look.closer + e.y * 0.15f, 0.0f, 1.0f);
      break;
    default: break;
  }
}

void LookControls::Update(float dt) {
  const auto down = [&](platform::Key k) { return !typing && keys_[static_cast<size_t>(k)] ? 1.0f : 0.0f; };
  using platform::Key;
  float turn = down(Key::D) - down(Key::A), closer = down(Key::E) - down(Key::Q), up = down(Key::W) - down(Key::S);
  for (const auto& [id, p] : pads_) {
    if (typing) break;  // the shoulder buttons are the letters' too
    turn += p.x, up -= p.y;
    closer += (p.closer ? 1.0f : 0.0f) - (p.away ? 1.0f : 0.0f);
  }
  look.turn = std::remainder(look.turn + std::clamp(turn, -1.0f, 1.0f) * kTurn * dt, 6.2831853f);
  look.closer = std::clamp(look.closer + std::clamp(closer, -1.0f, 1.0f) * kCloser * dt, 0.0f, 1.0f);
  look.up = std::clamp(look.up + std::clamp(up, -1.0f, 1.0f) * kCloser * dt, -1.0f, 1.0f);
}

}  // namespace ssx::app
