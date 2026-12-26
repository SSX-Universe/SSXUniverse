#include "pad_tracker.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace ssx::app {
namespace {

u32 ButtonBit(platform::GamepadButton b) {
  switch (b) {
    case platform::GamepadButton::South: return SSX_PAD_SOUTH;
    case platform::GamepadButton::East: return SSX_PAD_EAST;
    case platform::GamepadButton::West: return SSX_PAD_WEST;
    case platform::GamepadButton::North: return SSX_PAD_NORTH;
    case platform::GamepadButton::Back: return SSX_PAD_BACK;
    case platform::GamepadButton::Start: return SSX_PAD_START;
    case platform::GamepadButton::LeftShoulder: return SSX_PAD_LEFT_SHOULDER;
    case platform::GamepadButton::RightShoulder: return SSX_PAD_RIGHT_SHOULDER;
    case platform::GamepadButton::LeftStick: return SSX_PAD_LEFT_STICK;
    case platform::GamepadButton::RightStick: return SSX_PAD_RIGHT_STICK;
    case platform::GamepadButton::DPadUp: return SSX_PAD_UP;
    case platform::GamepadButton::DPadDown: return SSX_PAD_DOWN;
    case platform::GamepadButton::DPadLeft: return SSX_PAD_LEFT;
    case platform::GamepadButton::DPadRight: return SSX_PAD_RIGHT;
    default: return 0;
  }
}

}  // namespace

PadTracker::Pad* PadTracker::Find(u32 id) {
  for (Pad& p : pads_) {
    if (p.id == id) return &p;
  }
  return nullptr;
}

void PadTracker::OnEvent(const platform::Event& e) {
  using platform::EventType;
  switch (e.type) {
    case EventType::GamepadConnected:
      if (!Find(e.gamepadId)) pads_.push_back({e.gamepadId, {}});
      break;
    case EventType::GamepadDisconnected:
      pads_.erase(std::remove_if(pads_.begin(), pads_.end(), [&](const Pad& p) { return p.id == e.gamepadId; }), pads_.end());
      break;
    case EventType::GamepadButtonDown:
    case EventType::GamepadButtonUp: {
      Pad* p = Find(e.gamepadId);
      if (!p) {
        pads_.push_back({e.gamepadId, {}});
        p = &pads_.back();
      }
      const u32 bit = ButtonBit(e.gamepadButton);
      if (e.type == EventType::GamepadButtonDown) p->state.buttons |= bit;
      else p->state.buttons &= ~bit;
      break;
    }
    case EventType::GamepadAxisMotion: {
      Pad* p = Find(e.gamepadId);
      if (!p) {
        pads_.push_back({e.gamepadId, {}});
        p = &pads_.back();
      }
      switch (e.gamepadAxis) {
        case platform::GamepadAxis::LeftX: p->state.left_x = e.axisValue; break;
        case platform::GamepadAxis::LeftY: p->state.left_y = e.axisValue; break;
        case platform::GamepadAxis::RightX: p->state.right_x = e.axisValue; break;
        case platform::GamepadAxis::RightY: p->state.right_y = e.axisValue; break;
        case platform::GamepadAxis::LeftTrigger: p->state.left_trigger = e.axisValue; break;
        case platform::GamepadAxis::RightTrigger: p->state.right_trigger = e.axisValue; break;
        default: break;
      }
      break;
    }
    case EventType::KeyDown:
    case EventType::KeyUp:
      if (e.key != platform::Key::Unknown && e.key < platform::Key::Count) {
        keys_[static_cast<size_t>(e.key)] = e.type == EventType::KeyDown;
      }
      break;
    case EventType::MouseButtonDown:
    case EventType::MouseButtonUp:
      if (const platform::Key key = platform::MouseKey(e.mouseButton); key != platform::Key::Unknown && !e.fromTouch) {
        keys_[static_cast<size_t>(key)] = e.type == EventType::MouseButtonDown;
      }
      break;
    case EventType::MouseWheel: {
      constexpr float kMost = 3.0f;  // a hard spin doesn't go on for long after the hand has stopped
      Wheel& wheel = e.y > 0.0f ? wheelUp_ : wheelDown_;
      wheel.turned = std::min(wheel.turned + std::fabs(e.y), kMost);
      break;
    }
    default: break;
  }
}

void PadTracker::Turn(Wheel& wheel, platform::Key key, float dt) {
  constexpr float kPress = 0.07f, kPause = 0.05f;  // long enough for a game that looks 30 times a second
  if (wheel.left > 0.0f) wheel.left -= dt;
  if (wheel.left <= 0.0f) {
    if (wheel.down) {
      wheel.down = false;
      wheel.left = kPause;
    } else if (wheel.turned >= 0.99f) {  // some wheels turn by parts of a notch
      wheel.turned = std::max(0.0f, wheel.turned - 1.0f);
      wheel.down = true;
      wheel.left = kPress;
    }
  }
  keys_[static_cast<size_t>(key)] = wheel.down;
}

void PadTracker::Update(float dt) {
  Turn(wheelUp_, platform::Key::WheelUp, dt);
  Turn(wheelDown_, platform::Key::WheelDown, dt);
  bool combo = false;
  for (const Pad& p : pads_) {
    combo = combo || ((p.state.buttons & SSX_PAD_BACK) && (p.state.buttons & SSX_PAD_START));
  }
  comboHeld_ = combo ? comboHeld_ + dt : 0.0f;
  if (comboHeld_ >= 1.0f) leave_ = true;
}

bool PadTracker::State(int player, SsxPadState& out) const {
  out = {};
  if (player < 0) return false;
  const bool pad = static_cast<size_t>(player) < pads_.size();
  if (pad) out = pads_[static_cast<size_t>(player)].state;
  if (player == 0) AddKeyboard(out);
  return pad || player == 0;
}

void PadTracker::AddKeyboard(SsxPadState& state) const {
  static constexpr std::pair<std::string_view, u32> kButtons[] = {
      {"south", SSX_PAD_SOUTH}, {"east", SSX_PAD_EAST}, {"west", SSX_PAD_WEST}, {"north", SSX_PAD_NORTH},
      {"back", SSX_PAD_BACK}, {"start", SSX_PAD_START}, {"left_shoulder", SSX_PAD_LEFT_SHOULDER},
      {"right_shoulder", SSX_PAD_RIGHT_SHOULDER}, {"up", SSX_PAD_UP}, {"down", SSX_PAD_DOWN}, {"left", SSX_PAD_LEFT},
      {"right", SSX_PAD_RIGHT}};
  struct Axis {
    std::string_view name;
    float SsxPadState::*axis;
    float value;
  };
  static constexpr Axis kAxes[] = {
      {"left_trigger", &SsxPadState::left_trigger, 1.0f}, {"right_trigger", &SsxPadState::right_trigger, 1.0f},
      {"left_stick_left", &SsxPadState::left_x, -1.0f},   {"left_stick_right", &SsxPadState::left_x, 1.0f},
      {"left_stick_up", &SsxPadState::left_y, -1.0f},     {"left_stick_down", &SsxPadState::left_y, 1.0f},
      {"right_stick_left", &SsxPadState::right_x, -1.0f}, {"right_stick_right", &SsxPadState::right_x, 1.0f},
      {"right_stick_up", &SsxPadState::right_y, -1.0f},   {"right_stick_down", &SsxPadState::right_y, 1.0f}};
  SsxPadState keyboard{};
  for (const auto& [key, input] : bindings_) {
    if (key >= platform::Key::Count || !keys_[static_cast<size_t>(key)]) continue;
    for (const auto& [name, bit] : kButtons) {
      if (input == name) state.buttons |= bit;
    }
    for (const Axis& a : kAxes) {
      if (input == a.name) keyboard.*a.axis += a.value;  // two opposite keys cancel each other out
    }
  }
  // The keys are all the way or nothing, so they win over the controller's stick.
  for (const Axis& a : kAxes) {
    if (keyboard.*a.axis != 0.0f) state.*a.axis = std::clamp(keyboard.*a.axis, -1.0f, 1.0f);
  }
}

}  // namespace ssx::app
