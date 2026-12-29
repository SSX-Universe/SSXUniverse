#include "ssx/platform/input.h"

#include <array>

namespace ssx::platform {
namespace {

struct KeyNames {
  const char* id;
  const char* label;
};

// Indexed by Key. Keep in the same order as the enum.
constexpr std::array<KeyNames, static_cast<size_t>(Key::Count)> kKeyNames = {{
    {"Unknown", "?"},
    {"Up", "Up Arrow"},
    {"Down", "Down Arrow"},
    {"Left", "Left Arrow"},
    {"Right", "Right Arrow"},
    {"Enter", "Enter"},
    {"Space", "Space"},
    {"Escape", "Esc"},
    {"Tab", "Tab"},
    {"Backspace", "Backspace"},
    {"A", "A"}, {"B", "B"}, {"C", "C"}, {"D", "D"}, {"E", "E"}, {"F", "F"}, {"G", "G"},
    {"H", "H"}, {"I", "I"}, {"J", "J"}, {"K", "K"}, {"L", "L"}, {"M", "M"}, {"N", "N"},
    {"O", "O"}, {"P", "P"}, {"Q", "Q"}, {"R", "R"}, {"S", "S"}, {"T", "T"}, {"U", "U"},
    {"V", "V"}, {"W", "W"}, {"X", "X"}, {"Y", "Y"}, {"Z", "Z"},
    {"Num0", "0"}, {"Num1", "1"}, {"Num2", "2"}, {"Num3", "3"}, {"Num4", "4"},
    {"Num5", "5"}, {"Num6", "6"}, {"Num7", "7"}, {"Num8", "8"}, {"Num9", "9"},
    {"F1", "F1"}, {"F2", "F2"}, {"F3", "F3"}, {"F4", "F4"}, {"F5", "F5"}, {"F6", "F6"},
    {"F7", "F7"}, {"F8", "F8"}, {"F9", "F9"}, {"F10", "F10"}, {"F11", "F11"}, {"F12", "F12"},
    {"LeftShift", "Left Shift"}, {"RightShift", "Right Shift"}, {"LeftCtrl", "Left Ctrl"}, {"RightCtrl", "Right Ctrl"},
    {"LeftAlt", "Left Alt"}, {"RightAlt", "Right Alt"},
    {"Minus", "-"}, {"Equals", "="}, {"LeftBracket", "["}, {"RightBracket", "]"}, {"Semicolon", ";"},
    {"Apostrophe", "'"}, {"Comma", ","}, {"Period", "."}, {"Slash", "/"}, {"Backslash", "\\"}, {"Backquote", "`"},
    {"Insert", "Insert"}, {"Delete", "Delete"}, {"Home", "Home"}, {"End", "End"}, {"PageUp", "Page Up"}, {"PageDown", "Page Down"},
    {"Pad0", "Num 0"}, {"Pad1", "Num 1"}, {"Pad2", "Num 2"}, {"Pad3", "Num 3"}, {"Pad4", "Num 4"},
    {"Pad5", "Num 5"}, {"Pad6", "Num 6"}, {"Pad7", "Num 7"}, {"Pad8", "Num 8"}, {"Pad9", "Num 9"},
    {"MouseLeft", "Left Mouse"}, {"MouseRight", "Right Mouse"}, {"MouseMiddle", "Middle Mouse"}, {"Mouse4", "Mouse 4"}, {"Mouse5", "Mouse 5"},
    {"WheelUp", "Wheel Up"}, {"WheelDown", "Wheel Down"},
}};

const KeyNames& Names(Key key) {
  const size_t i = static_cast<size_t>(key);
  return i < kKeyNames.size() ? kKeyNames[i] : kKeyNames[0];
}

}  // namespace

const char* KeyId(Key key) { return Names(key).id; }
const char* KeyLabel(Key key) { return Names(key).label; }

Key MouseKey(MouseButton button) {
  switch (button) {
    case MouseButton::Left: return Key::MouseLeft;
    case MouseButton::Right: return Key::MouseRight;
    case MouseButton::Middle: return Key::MouseMiddle;
    case MouseButton::Side1: return Key::Mouse4;
    case MouseButton::Side2: return Key::Mouse5;
    case MouseButton::Other: break;
  }
  return Key::Unknown;
}

Key KeyFromId(std::string_view id) {
  for (size_t i = 1; i < kKeyNames.size(); ++i) {
    if (id == kKeyNames[i].id) return static_cast<Key>(i);
  }
  return Key::Unknown;
}

namespace {
constexpr std::array<const char*, static_cast<size_t>(PadInput::Count)> kPadInputIds = {
    "", "south", "east", "west", "north", "left_shoulder", "right_shoulder", "left_trigger", "right_trigger", "back", "start",
    "left_stick_press", "right_stick_press", "up", "down", "left", "right",
    "left_stick_up", "left_stick_down", "left_stick_left", "left_stick_right",
    "right_stick_up", "right_stick_down", "right_stick_left", "right_stick_right"};
}  // namespace

const char* PadInputId(PadInput input) { return input < PadInput::Count ? kPadInputIds[static_cast<size_t>(input)] : ""; }

PadInput PadInputFromId(std::string_view id) {
  for (size_t i = 1; i < kPadInputIds.size(); ++i) {
    if (id == kPadInputIds[i]) return static_cast<PadInput>(i);
  }
  return PadInput::Unknown;
}

PadInput PadInputOf(GamepadButton button) {
  switch (button) {
    case GamepadButton::South: return PadInput::South;
    case GamepadButton::East: return PadInput::East;
    case GamepadButton::West: return PadInput::West;
    case GamepadButton::North: return PadInput::North;
    case GamepadButton::Back: return PadInput::Back;
    case GamepadButton::Start: return PadInput::Start;
    case GamepadButton::LeftShoulder: return PadInput::LeftShoulder;
    case GamepadButton::RightShoulder: return PadInput::RightShoulder;
    case GamepadButton::LeftStick: return PadInput::LeftStickPress;
    case GamepadButton::RightStick: return PadInput::RightStickPress;
    case GamepadButton::DPadUp: return PadInput::Up;
    case GamepadButton::DPadDown: return PadInput::Down;
    case GamepadButton::DPadLeft: return PadInput::Left;
    case GamepadButton::DPadRight: return PadInput::Right;
    default: return PadInput::Unknown;
  }
}

PadInput PadInputOf(GamepadAxis axis, float value) {
  const bool over = value > 0.0f;  // right or down
  switch (axis) {
    case GamepadAxis::LeftX: return over ? PadInput::LeftStickRight : PadInput::LeftStickLeft;
    case GamepadAxis::LeftY: return over ? PadInput::LeftStickDown : PadInput::LeftStickUp;
    case GamepadAxis::RightX: return over ? PadInput::RightStickRight : PadInput::RightStickLeft;
    case GamepadAxis::RightY: return over ? PadInput::RightStickDown : PadInput::RightStickUp;
    case GamepadAxis::LeftTrigger: return PadInput::LeftTrigger;
    case GamepadAxis::RightTrigger: return PadInput::RightTrigger;
    default: return PadInput::Unknown;
  }
}

}  // namespace ssx::platform
