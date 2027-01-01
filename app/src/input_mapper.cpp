#include "input_mapper.h"

#include "ssx/core/log.h"

#include <algorithm>
#include <cmath>

namespace ssx::app {

using launcher::MenuAction;

namespace {
constexpr float kFirstRepeat = 0.4f;
constexpr float kRepeat = 0.12f;
}  // namespace

void InputMapper::BeginFrame() {
  frame_.mouseMoved = false;
  frame_.mousePressed = false;
  frame_.mouseReleased = false;
  frame_.wheel = 0.0f;
  frame_.navLeft = frame_.navRight = frame_.navUp = frame_.navDown = false;
  frame_.navAccept = frame_.navCancel = false;
  frame_.navPrevTab = frame_.navNextTab = false;
  frame_.navPickUp = false;
  frame_.navRepeat = false;
  frame_.mouseKey = platform::Key::Unknown;
  frame_.keyPressed = platform::Key::Unknown;
  frame_.padPressed = platform::PadInput::Unknown;
  frame_.text.clear();
  frame_.backspaces = 0;
  frame_.startPressed.clear();
  frame_.disconnected.clear();
  frame_.claimedNav.clear();
}

bool InputMapper::Doubled(NavAction action, ui::InputSource source) {
  constexpr double kApart = 0.08;  // sooner after the other than two hands press
  Last& last = last_[static_cast<size_t>(action)];
  const bool key = source == ui::kKeyboardSource;
  const bool soon = source != last.source && last.at >= 0.0 && now_ - last.at < kApart;
  // A key that repeats while a controller holds the same way.
  const bool held = key && std::any_of(sticks_.begin(), sticks_.end(), [&](const auto& s) { return s.second.heldDirection == static_cast<int>(action) && std::find(claimed_.begin(), claimed_.end(), s.first) == claimed_.end(); });
  if (soon || held) {
    log::Debug("Menu: left out a press of {} that another one plays as well", key ? "the keyboard" : "a controller");
    return true;
  }
  last = {source, now_};
  return false;
}

void InputMapper::Fire(NavAction action, ui::InputSource source, bool repeat) {
  if (std::find(claimed_.begin(), claimed_.end(), source) != claimed_.end()) {
    if (action > NavAction::Extra) return;  // tabs and lists are the host's
    // Up to here NavAction and ui::NavButton list the same buttons in the same order.
    frame_.claimedNav.push_back({source, static_cast<ui::NavButton>(static_cast<int>(action))});
    return;
  }
  if (source < kScriptedGuest && Doubled(action, source)) return;
  frame_.navSource = source;
  frame_.navRepeat = repeat;
  switch (action) {
    case NavAction::Up: frame_.navUp = true; break;
    case NavAction::Down: frame_.navDown = true; break;
    case NavAction::Left: frame_.navLeft = true; break;
    case NavAction::Right: frame_.navRight = true; break;
    case NavAction::Accept: frame_.navAccept = true; break;
    case NavAction::Cancel: frame_.navCancel = true; break;
    case NavAction::PrevTab: frame_.navPrevTab = true; break;
    case NavAction::NextTab: frame_.navNextTab = true; break;
    case NavAction::PickUp: frame_.navPickUp = true; break;
    case NavAction::Extra: break;  // only guests have a use for it
  }
}

void InputMapper::PressPad(NavAction direction, ui::InputSource pad) {
  Stick& stick = sticks_[pad];
  stick.pad = stick.heldDirection = static_cast<int>(direction);
  stick.repeatTimer = kFirstRepeat;
  Fire(direction, pad);
}

void InputMapper::Inject(NavAction action) { Fire(action, ui::kKeyboardSource); }
void InputMapper::InjectJoin(u32 guest) { frame_.startPressed.push_back(kScriptedGuest + guest); }
void InputMapper::InjectGuest(NavAction action, u32 guest) { Fire(action, kScriptedGuest + guest); }
void InputMapper::InjectWheel(float notches) { frame_.wheel += notches; }
void InputMapper::InjectMouse(Vec2 at, bool down) {
  frame_.mousePos = at;
  frame_.mouseMoved = true;
  frame_.mousePressed = down && !frame_.mouseDown;
  frame_.mouseReleased = !down && frame_.mouseDown;
  frame_.mouseDown = down;
}

void InputMapper::OnEvent(const platform::Event& e) {
  using platform::EventType;
  switch (e.type) {
    case EventType::MouseWheel:
      frame_.wheel += e.y;
      if (frame_.mouseKey == platform::Key::Unknown) frame_.mouseKey = platform::WheelKey(e.y);
      break;
    case EventType::MouseMove:
      frame_.mousePos = {e.x, e.y};
      frame_.mouseMoved = true;
      break;
    case EventType::MouseButtonDown:
      if (!e.fromTouch) frame_.mouseKey = platform::MouseKey(e.mouseButton);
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
      if (e.key == controls_.KeyFor(MenuAction::Up)) Fire(NavAction::Up, ui::kKeyboardSource, e.repeat);
      else if (e.key == controls_.KeyFor(MenuAction::Down)) Fire(NavAction::Down, ui::kKeyboardSource, e.repeat);
      else if (e.key == controls_.KeyFor(MenuAction::Left)) Fire(NavAction::Left, ui::kKeyboardSource, e.repeat);
      else if (e.key == controls_.KeyFor(MenuAction::Right)) Fire(NavAction::Right, ui::kKeyboardSource, e.repeat);
      else if (!e.repeat && e.key == controls_.KeyFor(MenuAction::Confirm)) Fire(NavAction::Accept, ui::kKeyboardSource);
      else if (!e.repeat && e.key == controls_.KeyFor(MenuAction::Back)) Fire(NavAction::Cancel, ui::kKeyboardSource);
      else if (!e.repeat && e.key == platform::Key::PageUp) Fire(NavAction::PrevTab, ui::kKeyboardSource);
      else if (!e.repeat && e.key == platform::Key::PageDown) Fire(NavAction::NextTab, ui::kKeyboardSource);
      else if (!e.repeat && e.key == platform::Key::M) Fire(NavAction::PickUp, ui::kKeyboardSource);
      break;
    }
    case EventType::GamepadButtonDown: {
      const bool swap = controls_.swapConfirmBack;
      const ui::InputSource pad = PadSource(e.gamepadId);
      if (frame_.padPressed == platform::PadInput::Unknown) frame_.padPressed = platform::PadInputOf(e.gamepadButton);
      switch (e.gamepadButton) {
        case platform::GamepadButton::DPadUp: PressPad(NavAction::Up, pad); break;
        case platform::GamepadButton::DPadDown: PressPad(NavAction::Down, pad); break;
        case platform::GamepadButton::DPadLeft: PressPad(NavAction::Left, pad); break;
        case platform::GamepadButton::DPadRight: PressPad(NavAction::Right, pad); break;
        case platform::GamepadButton::South: Fire(swap ? NavAction::Cancel : NavAction::Accept, pad); break;
        case platform::GamepadButton::East: Fire(swap ? NavAction::Accept : NavAction::Cancel, pad); break;
        case platform::GamepadButton::West: Fire(NavAction::PickUp, pad); break;
        case platform::GamepadButton::North: Fire(NavAction::Extra, pad); break;
        case platform::GamepadButton::LeftShoulder: Fire(NavAction::PrevTab, pad); break;
        case platform::GamepadButton::RightShoulder: Fire(NavAction::NextTab, pad); break;
        case platform::GamepadButton::Start: frame_.startPressed.push_back(pad); break;
        default: break;
      }
      break;
    }
    case EventType::GamepadButtonUp: {
      const auto stick = sticks_.find(PadSource(e.gamepadId));
      if (stick == sticks_.end()) break;
      const auto letGo = [&](NavAction direction) {
        if (stick->second.pad == static_cast<int>(direction)) stick->second.pad = -1;
      };
      switch (e.gamepadButton) {
        case platform::GamepadButton::DPadUp: letGo(NavAction::Up); break;
        case platform::GamepadButton::DPadDown: letGo(NavAction::Down); break;
        case platform::GamepadButton::DPadLeft: letGo(NavAction::Left); break;
        case platform::GamepadButton::DPadRight: letGo(NavAction::Right); break;
        default: break;
      }
      break;
    }
    case EventType::TextInput:
      frame_.text += e.text;
      break;
    case EventType::GamepadAxisMotion: {
      // Pushed most of the way counts as a press, once until it is let go again.
      constexpr float kPushed = 0.7f, kLetGo = 0.4f;
      platform::PadInput& pushed = pushed_[PadSource(e.gamepadId)][static_cast<size_t>(e.gamepadAxis)];
      if (std::fabs(e.axisValue) < kLetGo) pushed = platform::PadInput::Unknown;
      if (std::fabs(e.axisValue) > kPushed) {
        const platform::PadInput now = platform::PadInputOf(e.gamepadAxis, e.axisValue);
        if (now != pushed && frame_.padPressed == platform::PadInput::Unknown) frame_.padPressed = now;
        pushed = now;
      }
      if (e.gamepadAxis == platform::GamepadAxis::LeftX) sticks_[PadSource(e.gamepadId)].x = e.axisValue;
      if (e.gamepadAxis == platform::GamepadAxis::LeftY) sticks_[PadSource(e.gamepadId)].y = e.axisValue;
      break;
    }
    case EventType::GamepadDisconnected:
      frame_.disconnected.push_back(PadSource(e.gamepadId));
      sticks_.erase(PadSource(e.gamepadId));
      pushed_.erase(PadSource(e.gamepadId));
      break;
    default:
      break;
  }
}

void InputMapper::Update(float dt) {
  now_ += dt;
  const float deadzone = static_cast<float>(controls_.stickDeadzone) / 100.0f;
  // Menus need a deliberate push, but never less than just past the deadzone.
  const float threshold = std::max(0.6f, deadzone + 0.15f);

  for (auto& [source, stick] : sticks_) {
    const float x = std::fabs(stick.x) < deadzone ? 0.0f : stick.x;
    const float y = std::fabs(stick.y) < deadzone ? 0.0f : stick.y;

    // A stick that is held stays so until it is well on its way back, or one resting near where a push begins would push
    // again and again.
    const float letGo = std::max(threshold - 0.25f, deadzone);
    const auto still = [&](NavAction way) {
      const float along = way == NavAction::Up ? -y : way == NavAction::Down ? y : way == NavAction::Left ? -x : x;
      const float across = way == NavAction::Up || way == NavAction::Down ? std::fabs(x) : std::fabs(y);
      return stick.heldDirection == static_cast<int>(way) && along > letGo && !(across > threshold && across > along);
    };
    int direction = stick.pad;
    if (direction >= 0) {
      // The d-pad, which is more deliberate than the stick beside it.
    } else if (still(NavAction::Up) || still(NavAction::Down) || still(NavAction::Left) || still(NavAction::Right)) {
      direction = stick.heldDirection;
    } else if (std::fabs(y) > threshold && std::fabs(y) >= std::fabs(x)) {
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
      Fire(static_cast<NavAction>(direction), source, true);
    }
  }
}

}  // namespace ssx::app
