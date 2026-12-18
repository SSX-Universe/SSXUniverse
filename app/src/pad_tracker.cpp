#include "pad_tracker.h"

#include <algorithm>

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
      if (e.type == EventType::KeyDown && e.key == platform::Key::Escape && !e.repeat) leave_ = true;
      break;
    default: break;
  }
}

void PadTracker::Update(float dt) {
  bool combo = false;
  for (const Pad& p : pads_) {
    combo = combo || ((p.state.buttons & SSX_PAD_BACK) && (p.state.buttons & SSX_PAD_START));
  }
  comboHeld_ = combo ? comboHeld_ + dt : 0.0f;
  if (comboHeld_ >= 1.0f) leave_ = true;
}

bool PadTracker::State(int player, SsxPadState& out) const {
  out = {};
  if (player >= 0 && static_cast<size_t>(player) < pads_.size()) {
    out = pads_[static_cast<size_t>(player)].state;
    return true;
  }
  if (player != 0 || !pads_.empty()) return false;
  // The keyboard (the layout SSX3AR's desktop build used): arrows the d-pad, Enter Start, Backspace Back, Z X A S the
  // face buttons (south, east, west, north), Q W the shoulders, 1 2 the triggers, I J K L the left stick.
  auto down = [&](platform::Key k) { return keys_[static_cast<size_t>(k)]; };
  using platform::Key;
  const std::pair<Key, u32> map[] = {
      {Key::Up, SSX_PAD_UP},       {Key::Down, SSX_PAD_DOWN},  {Key::Left, SSX_PAD_LEFT},
      {Key::Right, SSX_PAD_RIGHT}, {Key::Enter, SSX_PAD_START}, {Key::Backspace, SSX_PAD_BACK},
      {Key::Z, SSX_PAD_SOUTH},     {Key::X, SSX_PAD_EAST},     {Key::A, SSX_PAD_WEST},
      {Key::S, SSX_PAD_NORTH},     {Key::Q, SSX_PAD_LEFT_SHOULDER}, {Key::W, SSX_PAD_RIGHT_SHOULDER},
  };
  for (const auto& [key, bit] : map) {
    if (down(key)) out.buttons |= bit;
  }
  out.left_trigger = down(Key::Num1) ? 1.0f : 0.0f;
  out.right_trigger = down(Key::Num2) ? 1.0f : 0.0f;
  out.left_x = down(Key::J) ? -1.0f : down(Key::L) ? 1.0f : 0.0f;
  out.left_y = down(Key::I) ? -1.0f : down(Key::K) ? 1.0f : 0.0f;
  return true;
}

}  // namespace ssx::app
