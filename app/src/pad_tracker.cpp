#include "pad_tracker.h"

#include "touch_controls.h"

#include <algorithm>
#include <cmath>

namespace ssx::app {
namespace {

using platform::PadInput;

// The buttons of a controller's state, and its axes with the way each is pushed.
struct Button {
  PadInput input;
  u32 bit;
};
constexpr Button kButtons[] = {
    {PadInput::South, SSX_PAD_SOUTH}, {PadInput::East, SSX_PAD_EAST}, {PadInput::West, SSX_PAD_WEST}, {PadInput::North, SSX_PAD_NORTH},
    {PadInput::Back, SSX_PAD_BACK}, {PadInput::Start, SSX_PAD_START}, {PadInput::LeftShoulder, SSX_PAD_LEFT_SHOULDER},
    {PadInput::RightShoulder, SSX_PAD_RIGHT_SHOULDER}, {PadInput::LeftStickPress, SSX_PAD_LEFT_STICK},
    {PadInput::RightStickPress, SSX_PAD_RIGHT_STICK}, {PadInput::Up, SSX_PAD_UP}, {PadInput::Down, SSX_PAD_DOWN},
    {PadInput::Left, SSX_PAD_LEFT}, {PadInput::Right, SSX_PAD_RIGHT}};
struct Axis {
  PadInput input;
  float SsxPadState::*axis;
  float value;
};
constexpr Axis kAxes[] = {
    {PadInput::LeftTrigger, &SsxPadState::left_trigger, 1.0f},    {PadInput::RightTrigger, &SsxPadState::right_trigger, 1.0f},
    {PadInput::LeftStickLeft, &SsxPadState::left_x, -1.0f},       {PadInput::LeftStickRight, &SsxPadState::left_x, 1.0f},
    {PadInput::LeftStickUp, &SsxPadState::left_y, -1.0f},         {PadInput::LeftStickDown, &SsxPadState::left_y, 1.0f},
    {PadInput::RightStickLeft, &SsxPadState::right_x, -1.0f},     {PadInput::RightStickRight, &SsxPadState::right_x, 1.0f},
    {PadInput::RightStickUp, &SsxPadState::right_y, -1.0f},       {PadInput::RightStickDown, &SsxPadState::right_y, 1.0f}};

// How far an input is pressed, 0 to 1.
float Pressed(const SsxPadState& state, PadInput input) {
  for (const Button& b : kButtons) {
    if (b.input == input) return state.buttons & b.bit ? 1.0f : 0.0f;
  }
  for (const Axis& a : kAxes) {
    if (a.input == input) return std::max(state.*a.axis * a.value, 0.0f);
  }
  return 0.0f;
}

u32 ButtonBit(platform::GamepadButton button) {
  const PadInput input = platform::PadInputOf(button);
  for (const Button& b : kButtons) {
    if (b.input == input) return b.bit;
  }
  return 0;
}

}  // namespace

void PadTracker::SetPadBindings(int player, std::vector<std::pair<PadInput, PadInput>> played) {
  if (player < 0 || static_cast<size_t>(player) >= played_.size()) return;
  const bool changed = std::any_of(played.begin(), played.end(), [](const auto& p) { return p.first != p.second; });
  played_[static_cast<size_t>(player)] = changed ? std::move(played) : std::vector<std::pair<PadInput, PadInput>>{};
}

SsxPadState PadTracker::Bound(const SsxPadState& pad, const std::vector<std::pair<PadInput, PadInput>>& played) {
  if (played.empty()) return pad;
  SsxPadState out = pad;
  // What is bound no longer does what it did, and what is played by something else waits for that.
  const auto clear = [&](PadInput input) {
    for (const Button& b : kButtons) {
      if (b.input == input) out.buttons &= ~b.bit;
    }
    for (const Axis& a : kAxes) {
      if (a.input == input && out.*a.axis * a.value > 0.0f) out.*a.axis = 0.0f;
    }
  };
  for (const auto& [by, input] : played) clear(by), clear(input);
  constexpr float kDown = 0.5f;  // a stick or trigger playing a button
  for (const auto& [by, input] : played) {
    const float pressed = Pressed(pad, by);
    for (const Button& b : kButtons) {
      if (b.input == input && pressed > kDown) out.buttons |= b.bit;
    }
    for (const Axis& a : kAxes) {
      if (a.input == input) out.*a.axis = std::clamp(out.*a.axis + pressed * a.value, -1.0f, 1.0f);
    }
  }
  return out;
}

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

SsxPadState PadTracker::Sticks(SsxPadState pad) const {
  for (float SsxPadState::*axis : {&SsxPadState::left_x, &SsxPadState::left_y, &SsxPadState::right_x, &SsxPadState::right_y}) pad.*axis = std::clamp(pad.*axis * sensitivity_, -1.0f, 1.0f);
  return pad;
}

bool PadTracker::State(int player, SsxPadState& out) const {
  out = {};
  if (player < 0) return false;
  const bool pad = static_cast<size_t>(player) < pads_.size();
  if (pad) {
    const Pad& p = pads_[static_cast<size_t>(player)];
    if (p.id == TouchControls::kGamepadId) out = p.state;
    else out = static_cast<size_t>(player) >= played_.size() ? Sticks(p.state) : Bound(Sticks(p.state), played_[static_cast<size_t>(player)]);
  }
  if (player == 0) AddKeyboard(out);
  return pad || player == 0;
}

SsxPadState PadTracker::Together() const {
  SsxPadState all{};
  for (const Pad& p : pads_) {
    const SsxPadState one = p.id == TouchControls::kGamepadId ? p.state : Bound(Sticks(p.state), played_[0]);
    all.buttons |= one.buttons;
    for (float SsxPadState::*axis : {&SsxPadState::left_x, &SsxPadState::left_y, &SsxPadState::right_x, &SsxPadState::right_y, &SsxPadState::left_trigger, &SsxPadState::right_trigger}) {
      if (std::abs(one.*axis) > std::abs(all.*axis)) all.*axis = one.*axis;
    }
  }
  AddKeyboard(all);
  return all;
}

bool PadTracker::Plays(const platform::Event& e, PadInput input) const {
  if (e.type == platform::EventType::GamepadButtonDown) {
    const PadInput by = platform::PadInputOf(e.gamepadButton);
    if (e.gamepadId != TouchControls::kGamepadId) {
      for (const auto& [from, what] : played_[0]) {
        if (from == by) return what == input;
      }
      if (std::any_of(played_[0].begin(), played_[0].end(), [&](const auto& p) { return p.second == input; })) return false;
    }
    return by == input;
  }
  const platform::Key key = e.type == platform::EventType::KeyDown ? e.key : e.type == platform::EventType::MouseButtonDown && !e.fromTouch ? platform::MouseKey(e.mouseButton) : platform::Key::Unknown;
  return key != platform::Key::Unknown && std::any_of(bindings_.begin(), bindings_.end(), [&](const auto& b) { return b.first == key && platform::PadInputFromId(b.second) == input; });
}

void PadTracker::AddKeyboard(SsxPadState& state) const {
  SsxPadState keyboard{};
  for (const auto& [key, input] : bindings_) {
    if (key >= platform::Key::Count || !keys_[static_cast<size_t>(key)]) continue;
    const PadInput played = platform::PadInputFromId(input);
    for (const Button& b : kButtons) {
      if (played == b.input) state.buttons |= b.bit;
    }
    for (const Axis& a : kAxes) {
      if (played == a.input) keyboard.*a.axis += a.value;  // two opposite keys cancel each other out
    }
  }
  // The keys are all the way or nothing, so they win over the controller's stick.
  for (const Axis& a : kAxes) {
    if (keyboard.*a.axis != 0.0f) state.*a.axis = std::clamp(keyboard.*a.axis, -1.0f, 1.0f);
  }
}

}  // namespace ssx::app
