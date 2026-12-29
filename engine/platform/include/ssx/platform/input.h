#pragma once

#include "ssx/core/types.h"

#include <string_view>

namespace ssx::platform {

// Keyboard keys by physical position (scancode), so bindings survive layout changes.
// Only keys that make sense to bind are listed; everything else reports Unknown. The mouse's buttons and wheel are here
// for controls to be bound to them, but never come as KeyDown events: MouseKey and WheelKey say which one an event is.
enum class Key : u8 {
  Unknown,
  Up,
  Down,
  Left,
  Right,
  Enter,
  Space,
  Escape,
  Tab,
  Backspace,
  A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
  Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
  F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
  LeftShift, RightShift, LeftCtrl, RightCtrl, LeftAlt, RightAlt,
  Minus, Equals, LeftBracket, RightBracket, Semicolon, Apostrophe, Comma, Period, Slash, Backslash, Backquote,
  Insert, Delete, Home, End, PageUp, PageDown,
  Pad0, Pad1, Pad2, Pad3, Pad4, Pad5, Pad6, Pad7, Pad8, Pad9,  // the number pad
  MouseLeft, MouseRight, MouseMiddle, Mouse4, Mouse5, WheelUp, WheelDown,
  Count
};

// Stable identifier used in settings files ("Up", "Enter", "A", "Num1", "F11").
const char* KeyId(Key key);
// Parses a KeyId. Returns Key::Unknown for anything unrecognised.
Key KeyFromId(std::string_view id);
// Short human-readable label for the UI ("Up Arrow", "Enter", "A", "1", "F11").
const char* KeyLabel(Key key);

enum class MouseButton : u8 { Left, Middle, Right, Side1, Side2, Other };  // Side1 and Side2: the thumb's, usually back and forward

// What an event of the mouse is called where controls are bound; Unknown for a button that has no name.
Key MouseKey(MouseButton button);
inline Key WheelKey(float notches) { return notches > 0.0f ? Key::WheelUp : notches < 0.0f ? Key::WheelDown : Key::Unknown; }

// Gamepad buttons use positional naming so that code does not depend on
// Xbox/PlayStation/Switch labelling. South is the bottom face button.
enum class GamepadButton : u8 {
  Unknown,
  South,
  East,
  West,
  North,
  Back,
  Start,
  LeftShoulder,
  RightShoulder,
  DPadUp,
  DPadDown,
  DPadLeft,
  DPadRight,
  Guide,  // the middle (Home / PS) button; some systems keep it for themselves
  LeftStick,  // pressed in
  RightStick,
};

enum class GamepadAxis : u8 { Unknown, LeftX, LeftY, RightX, RightY, LeftTrigger, RightTrigger };

// Everything on a controller that a game's control can be bound to, each way of a stick by itself.
enum class PadInput : u8 {
  Unknown,
  South, East, West, North,
  LeftShoulder, RightShoulder, LeftTrigger, RightTrigger,
  Back, Start,
  LeftStickPress, RightStickPress,
  Up, Down, Left, Right,  // the d-pad
  LeftStickUp, LeftStickDown, LeftStickLeft, LeftStickRight,
  RightStickUp, RightStickDown, RightStickLeft, RightStickRight,
  Count
};

// Stable identifier used in settings files and for the inputs of games' controls ("south", "left_stick_up").
const char* PadInputId(PadInput input);
// Parses a PadInputId. Returns PadInput::Unknown for anything unrecognised.
PadInput PadInputFromId(std::string_view id);
// Which one a button is; Unknown for one that can't be bound (Guide).
PadInput PadInputOf(GamepadButton button);
// Which one an axis is when it is pushed to `value`.
PadInput PadInputOf(GamepadAxis axis, float value);

}  // namespace ssx::platform
