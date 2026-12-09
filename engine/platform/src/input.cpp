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
}};

const KeyNames& Names(Key key) {
  const size_t i = static_cast<size_t>(key);
  return i < kKeyNames.size() ? kKeyNames[i] : kKeyNames[0];
}

}  // namespace

const char* KeyId(Key key) { return Names(key).id; }
const char* KeyLabel(Key key) { return Names(key).label; }

Key KeyFromId(std::string_view id) {
  for (size_t i = 1; i < kKeyNames.size(); ++i) {
    if (id == kKeyNames[i].id) return static_cast<Key>(i);
  }
  return Key::Unknown;
}

}  // namespace ssx::platform
