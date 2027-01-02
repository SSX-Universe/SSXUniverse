#pragma once

#include "ssx/core/enum_flags.h"
#include "ssx/core/math.h"
#include "ssx/core/types.h"
#include "ssx/platform/input.h"

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ssx::ui {

using WidgetId = u32;
inline constexpr WidgetId kNoWidget = 0;

// Stable id from a name (never returns kNoWidget).
WidgetId HashId(std::string_view name);
WidgetId HashId(std::string_view name, int index);

// Pixels for each of the units that screens are laid out in, before the player's own UI scale: 1080 of them make up the height,
// unless the picture is too narrow for that. Then at least kLeastWide fit across, and everything gets smaller instead of running
// into each other (4:3 and 5:4 screens, or one on its side).
inline constexpr float kLeastWide = 1600.0f;
inline float ScreenScale(Vec2 size) { return std::min(size.y / 1080.0f, size.x / kLeastWide); }

enum class NavDirection { Left, Right, Up, Down };

enum class InteractFlags : u32 {
  None = 0,
  // While focused, Left/Right go to the widget (Interaction::navLeft/navRight) instead
  // of moving focus. Used by sliders and option pickers.
  CaptureHorizontal = 1,
  // Mouse only: never takes focus and is not a navigation target (scroll bars). Gamepads
  // and keys reach the same function another way.
  NoFocus = 2,
  // Navigation only: a target for focus moves but ignores the mouse. For entries a list
  // keeps registered just outside its visible area so focus can step onto them.
  NavOnly = 4,
};
SSX_ENUM_FLAGS(InteractFlags)

struct Focusable {
  WidgetId id = kNoWidget;
  Rect rect;
  InteractFlags flags = InteractFlags::None;
};

// Picks the focusable nearest to `current` in the given direction, or kNoWidget.
// Candidates must lie within 45 degrees of that direction; sideways offset is penalised.
WidgetId FindNeighbor(const std::vector<Focusable>& items, WidgetId current, NavDirection dir);

// Which device input came from, for local multiplayer (splitscreen). Abstract on purpose:
// the UI never sees device types. 0 is the keyboard and mouse, n + 1 is gamepad n.
using InputSource = u32;
inline constexpr InputSource kKeyboardSource = 0;
inline constexpr InputSource kNoInputSource = 0xFFFFFFFFu;

// A menu press from a device the app has handed to one player (a splitscreen guest).
enum class NavButton : u8 { Up, Down, Left, Right, Accept, Cancel, PickUp, Extra };  // the last two: a controller's West and North buttons
struct NavPress {
  InputSource source = kNoInputSource;
  NavButton button = NavButton::Up;
};

// One frame of abstract input. Edge flags (pressed/released/nav*) are true for a single frame.
// The app translates device events into this; widgets never see devices directly.
struct InputFrame {
  Vec2 mousePos;
  bool mouseMoved = false;
  bool mouseDown = false;
  bool mousePressed = false;
  bool mouseReleased = false;
  // Mouse wheel notches this frame; positive = rolled away from the user (scroll up).
  float wheel = 0.0f;
  bool navLeft = false;
  bool navRight = false;
  bool navUp = false;
  bool navDown = false;
  bool navAccept = false;
  bool navCancel = false;
  // The tab or page before and after, wherever the focus is (a controller's shoulder buttons).
  bool navPrevTab = false;
  bool navNextTab = false;
  // Picks up what has the focus or puts it down, in a list that can be put in another order, or what else a
  // screen has on this button and says so in its hints (a controller's West button, M on the keyboard).
  bool navPickUp = false;
  // The direction is one that is held, not pressed just now.
  bool navRepeat = false;
  // The keyboard key pressed this frame (first one, ignoring auto-repeat), for rebinding.
  platform::Key keyPressed = platform::Key::Unknown;
  // The mouse's button pressed or the way its wheel turned this frame, for the same (never a finger).
  platform::Key mouseKey = platform::Key::Unknown;
  // What was pressed on a controller this frame, or pushed most of the way (first one), for the same.
  platform::PadInput padPressed = platform::PadInput::Unknown;
  // Text typed this frame (UTF-8) while text input is on, and Backspace presses including
  // auto-repeat, for text fields.
  std::string text;
  int backspaces = 0;

  // Device behind the most recent nav press. Kept across frames, so on a frame with a nav
  // flag set it names the device that pressed it.
  InputSource navSource = kNoInputSource;
  // Start (Menu) buttons pressed this frame, by device: how a second player joins.
  std::vector<InputSource> startPressed;
  // Devices unplugged this frame.
  std::vector<InputSource> disconnected;
  // Menu presses from claimed devices (see InputMapper::SetClaimedSources). They never set
  // the nav flags above, so a guest can't move the host's focus.
  std::vector<NavPress> claimedNav;
};

// What the player did in a frame, for the launcher's sounds. The later ones win when several happen at once.
enum class Cue { None, Move, Change, Accept, Back, Count };

struct Interaction {
  bool hovered = false;
  bool held = false;
  bool clicked = false;
  bool focused = false;
  // Only for widgets registered with CaptureHorizontal, while focused.
  bool navLeft = false;
  bool navRight = false;
};

// Immediate-mode interaction state: hover, click and gamepad/keyboard focus navigation.
// Widgets register their rectangle each frame with Interact(). Directional navigation
// uses the previous frame's layout.
class Context {
public:
  void BeginFrame(const InputFrame& input, Vec2 screenSize, float scale, float dt);
  void EndFrame();

  Interaction Interact(WidgetId id, Rect rect, InteractFlags flags = InteractFlags::None);

  // While set, the mouse only reaches widgets inside `area` (pixels): for lists that scroll
  // under something else. Focus moves to widgets outside it as usual.
  void SetPointerArea(const Rect& area) { pointerArea_ = area; hasPointerArea_ = true; }
  void ClearPointerArea() { hasPointerArea_ = false; }

  void SetDefaultFocus(WidgetId id) { defaultFocus_ = id; }
  void SetFocus(WidgetId id) { focus_ = id; }
  WidgetId FocusedId() const { return focus_; }
  // True while the last meaningful input came from keyboard or gamepad rather than the mouse.
  bool UsingNav() const { return usingNav_; }

  // While set, navigation and accept/cancel are withheld from widgets so the next key
  // press can be captured for rebinding. Read it from RawInput(). Takes effect next frame.
  // `mouse`: the mouse's buttons and wheel are to be captured too, so widgets get none of them.
  void SetKeyCapture(bool capturing, bool mouse = false) { keyCapture_ = capturing; mouseCapture_ = capturing && mouse; }
  bool KeyCapture() const { return keyCapture_; }

  // While disabled, Interact() registers nothing and reports no interaction. Used to draw a
  // screen underneath a modal dialog without it reacting to input.
  void SetInteractionEnabled(bool enabled) { interactionEnabled_ = enabled; }
  bool InteractionEnabled() const { return interactionEnabled_; }

  // A text field is being edited: the app should turn on OS text input (and an on-screen
  // keyboard where there is one). Set by the editing widget; read by the app each frame.
  void SetTextInput(bool active) { textInput_ = active; }
  bool TextInputActive() const { return textInput_; }

  // Forces where a directional press goes from a widget, for layouts where the nearest
  // widget in that direction is not the right one. Register every frame, like Interact().
  void LinkNav(WidgetId from, NavDirection dir, WidgetId to) { links_.push_back({from, dir, to}); }
  // The same from one end of a list to the other: only for a fresh press, so that holding a direction stops at the end.
  void LinkWrap(WidgetId from, NavDirection dir, WidgetId to) { links_.push_back({from, dir, to, true}); }
  // True if Accept was pressed on this widget with keys or a controller this frame, rather than a click.
  bool AcceptedByNav(WidgetId id) const { return input_.navAccept && focus_ == id; }

  // Mouse drags (sliders). A drag ends when the mouse button is released.
  void BeginDrag(WidgetId id) { drag_ = id; }
  bool IsDragging(WidgetId id) const { return drag_ == id && drag_ != kNoWidget; }

  // Smoothly moves a per-widget value toward `target`. Starts at the first target seen.
  float Animate(WidgetId id, float target, float rate = 16.0f);

  // What happened this frame. Widgets give Move (the focus, with keys or a controller), Change (left or right on a
  // value) and Accept; whoever handles Back reports it here.
  void AddCue(Cue cue) { cue_ = cue > cue_ ? cue : cue_; }
  Cue FrameCue() const { return cue_; }

  Vec2 ScreenSize() const { return screenSize_; }
  float Scale() const { return scale_; }
  float DeltaTime() const { return dt_; }
  // Seconds since the context was created (for blinking carets and similar).
  double Time() const { return time_; }
  // Input as widgets should act on it (navigation withheld during key capture).
  const InputFrame& Input() const { return input_; }
  // Input exactly as the app supplied it.
  const InputFrame& RawInput() const { return rawInput_; }

private:
  InputFrame input_;
  InputFrame rawInput_;
  Vec2 screenSize_;
  float scale_ = 1.0f;
  float dt_ = 0.0f;
  double time_ = 0.0;

  struct NavLink {
    WidgetId from;
    NavDirection dir;
    WidgetId to;
    bool wrap = false;
  };
  std::vector<NavLink> links_;
  std::vector<NavLink> prevLinks_;

  std::vector<Focusable> focusables_;
  std::vector<Focusable> prevFocusables_;
  WidgetId focus_ = kNoWidget;
  WidgetId defaultFocus_ = kNoWidget;
  WidgetId pressed_ = kNoWidget;
  WidgetId drag_ = kNoWidget;
  Rect pointerArea_;
  bool hasPointerArea_ = false;
  bool usingNav_ = false;
  bool keyCapture_ = false;
  bool mouseCapture_ = false;
  bool interactionEnabled_ = true;
  bool textInput_ = false;
  bool capturedLeft_ = false;
  bool capturedRight_ = false;
  Cue cue_ = Cue::None;
  std::unordered_map<WidgetId, float> anim_;
};

}  // namespace ssx::ui
