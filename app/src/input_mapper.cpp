#include "input_mapper.h"

#include <algorithm>
#include <cmath>

namespace ssx::app {

using launcher::MenuAction;

void InputMapper::BeginFrame() {
  frame_.mouseMoved = false;
  frame_.mousePressed = false;
  frame_.mouseReleased = false;
  frame_.wheel = 0.0f;
  frame_.navLeft = frame_.navRight = frame_.navUp = frame_.navDown = false;
  frame_.navAccept = frame_.navCancel = false;
  frame_.keyPressed = platform::Key::Unknown;
  frame_.text.clear();
  frame_.backspaces = 0;
  frame_.startPressed.clear();
  frame_.disconnected.clear();
  frame_.claimedNav.clear();
}

void InputMapper::Fire(NavAction action, ui::InputSource source) {
  if (std::find(claimed_.begin(), claimed_.end(), source) != claimed_.end()) {
    // NavAction and ui::NavButton list the same buttons in the same order.
    frame_.claimedNav.push_back({source, static_cast<ui::NavButton>(static_cast<int>(action))});
    return;
  }
  frame_.navSource = source;
  switch (action) {
    case NavAction::Up: frame_.navUp = true; break;
    case NavAction::Down: frame_.navDown = true; break;
    case NavAction::Left: frame_.navLeft = true; break;
    case NavAction::Right: frame_.navRight = true; break;
    case NavAction::Accept: frame_.navAccept = true; break;
    case NavAction::Cancel: frame_.navCancel = true; break;
  }
}

void InputMapper::Inject(NavAction action) { Fire(action, ui::kKeyboardSource); }
void InputMapper::InjectJoin() { frame_.startPressed.push_back(kScriptedGuest); }
void InputMapper::InjectGuest(NavAction action) { Fire(action, kScriptedGuest); }
void InputMapper::InjectWheel(float notches) { frame_.wheel += notches; }

void InputMapper::OnEvent(const platform::Event& e) {
  using platform::EventType;
  switch (e.type) {
    case EventType::MouseWheel:
      frame_.wheel += e.y;
      break;
    case EventType::MouseMove:
      frame_.mousePos = {e.x, e.y};
      frame_.mouseMoved = true;
      break;
    case EventType::MouseButtonDown:
      if (e.mouseButton == platform::MouseButton::Left) {
        frame_.mousePos = {e.x, e.y};
        frame_.mouseDown = true;
        frame_.mousePressed = true;
      }
      break;
    case EventType::MouseButtonUp:
      if (e.mouseButton == platform::MouseButton::Left) {
        frame_.mousePos = {e.x, e.y};
        frame_.mouseDown = false;
        frame_.mouseReleased = true;
      }
      break;
    case EventType::KeyDown: {
      if (!e.repeat && frame_.keyPressed == platform::Key::Unknown) frame_.keyPressed = e.key;
      if (e.key == platform::Key::Backspace) ++frame_.backspaces;  // counts auto-repeat too
      // Directions repeat while held; confirm and back only fire on the first press.
      if (e.key == controls_.KeyFor(MenuAction::Up)) Fire(NavAction::Up, ui::kKeyboardSource);
      else if (e.key == controls_.KeyFor(MenuAction::Down)) Fire(NavAction::Down, ui::kKeyboardSource);
      else if (e.key == controls_.KeyFor(MenuAction::Left)) Fire(NavAction::Left, ui::kKeyboardSource);
      else if (e.key == controls_.KeyFor(MenuAction::Right)) Fire(NavAction::Right, ui::kKeyboardSource);
      else if (!e.repeat && e.key == controls_.KeyFor(MenuAction::Confirm)) Fire(NavAction::Accept, ui::kKeyboardSource);
      else if (!e.repeat && e.key == controls_.KeyFor(MenuAction::Back)) Fire(NavAction::Cancel, ui::kKeyboardSource);
      break;
    }
    case EventType::GamepadButtonDown: {
      const bool swap = controls_.swapConfirmBack;
      const ui::InputSource pad = PadSource(e.gamepadId);
      switch (e.gamepadButton) {
        case platform::GamepadButton::DPadUp: Fire(NavAction::Up, pad); break;
        case platform::GamepadButton::DPadDown: Fire(NavAction::Down, pad); break;
        case platform::GamepadButton::DPadLeft: Fire(NavAction::Left, pad); break;
        case platform::GamepadButton::DPadRight: Fire(NavAction::Right, pad); break;
        case platform::GamepadButton::South: Fire(swap ? NavAction::Cancel : NavAction::Accept, pad); break;
        case platform::GamepadButton::East: Fire(swap ? NavAction::Accept : NavAction::Cancel, pad); break;
        case platform::GamepadButton::Start: frame_.startPressed.push_back(pad); break;
        default: break;
      }
      break;
    }
    case EventType::TextInput:
      frame_.text += e.text;
      break;
    case EventType::GamepadAxisMotion:
      if (e.gamepadAxis == platform::GamepadAxis::LeftX) sticks_[PadSource(e.gamepadId)].x = e.axisValue;
      if (e.gamepadAxis == platform::GamepadAxis::LeftY) sticks_[PadSource(e.gamepadId)].y = e.axisValue;
      break;
    case EventType::GamepadDisconnected:
      frame_.disconnected.push_back(PadSource(e.gamepadId));
      sticks_.erase(PadSource(e.gamepadId));
      break;
    default:
      break;
  }
}

void InputMapper::Update(float dt) {
  constexpr float kFirstRepeat = 0.4f;
  constexpr float kRepeat = 0.12f;
  const float deadzone = static_cast<float>(controls_.stickDeadzone) / 100.0f;
  // Menus need a deliberate push, but never less than just past the deadzone.
  const float threshold = std::max(0.6f, deadzone + 0.15f);

  for (auto& [source, stick] : sticks_) {
    const float x = std::fabs(stick.x) < deadzone ? 0.0f : stick.x;
    const float y = std::fabs(stick.y) < deadzone ? 0.0f : stick.y;

    int direction = -1;
    if (std::fabs(y) > threshold && std::fabs(y) >= std::fabs(x)) {
      direction = static_cast<int>(y < 0 ? NavAction::Up : NavAction::Down);
    } else if (std::fabs(x) > threshold) {
      direction = static_cast<int>(x < 0 ? NavAction::Left : NavAction::Right);
    }

    if (direction < 0) {
      stick.heldDirection = -1;
      continue;
    }
    if (direction != stick.heldDirection) {
      stick.heldDirection = direction;
      stick.repeatTimer = kFirstRepeat;
      Fire(static_cast<NavAction>(direction), source);
      continue;
    }
    stick.repeatTimer -= dt;
    if (stick.repeatTimer <= 0.0f) {
      stick.repeatTimer = kRepeat;
      Fire(static_cast<NavAction>(direction), source);
    }
  }
}

}  // namespace ssx::app
