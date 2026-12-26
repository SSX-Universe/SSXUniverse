#pragma once

#include "ssx/core/types.h"
#include "ssx/platform/input.h"

#include <string>

namespace ssx::platform {

enum class EventType : u8 {
  Quit,
  WindowResized,
  KeyDown,
  KeyUp,
  MouseMove,
  MouseButtonDown,
  MouseButtonUp,
  MouseWheel,
  GamepadConnected,
  GamepadDisconnected,
  GamepadButtonDown,
  GamepadButtonUp,
  GamepadAxisMotion,
  FileDropped,  // a file was dragged onto the window; see `path`
  TextInput,    // typed text while text input is on; see `text`
  TouchDown,    // a finger on a touch screen: `touchId`, and x, y in window pixels. The first one also moves the mouse
  TouchMove,
  TouchUp,      // or the system took the touch away
  Returned,     // the player is back after leaving the app for another (phones; nothing ran meanwhile)
  FileChosen,   // an open-file dialog closed; `path` is the chosen file, empty if cancelled
};

// One flat struct keeps the event queue trivial to copy and inspect.
// Only the fields documented for a given type are meaningful.
struct Event {
  EventType type = EventType::Quit;

  // KeyDown / KeyUp
  Key key = Key::Unknown;
  bool repeat = false;

  // MouseMove / MouseButton*: position in window pixels.
  // MouseWheel: x, y are the scroll amounts.
  float x = 0.0f;
  float y = 0.0f;
  MouseButton mouseButton = MouseButton::Left;
  bool fromTouch = false;  // MouseButton*: a finger moves the mouse; there is no button
  u64 touchId = 0;  // Touch*: tells fingers apart while they are down

  // WindowResized: new size in pixels.
  int width = 0;
  int height = 0;

  // Gamepad*
  u32 gamepadId = 0;
  GamepadButton gamepadButton = GamepadButton::Unknown;
  GamepadAxis gamepadAxis = GamepadAxis::Unknown;
  float axisValue = 0.0f;  // -1..1 (triggers 0..1)

  // FileDropped, FileChosen: UTF-8 path (FileChosen: empty when cancelled or failed).
  std::string path;

  // TextInput: UTF-8 text (already composed by the OS input method).
  // GamepadConnected, GamepadDisconnected: the controller's name, as the system knows it (may be empty).
  std::string text;
};

}  // namespace ssx::platform
