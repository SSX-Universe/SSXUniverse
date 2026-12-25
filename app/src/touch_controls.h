#pragma once

#include "ssx/core/math.h"
#include "ssx/platform/event.h"
#include "ssx/render/canvas.h"

#include <optional>
#include <vector>

namespace ssx::app {

// A controller on the touch screen, drawn over a running game, with everything a DualShock has. What is touched comes
// out as the events of a controller, so that nothing else has to know about touch: every game, the in-game menu's
// button and SSX Online take them as they take any. It shows once the screen has been touched, for as long as there is
// no real controller.
//
// It is laid out for two thumbs, because the games' tricks need both at once. In SSX 3 the d-pad winds up and spins (the
// stick only steers), while L1, L2, R1 and R2 held together in different ways are the grabs and square tweaks them. So
// the d-pad and the stick are the left thumb's, and the four shoulder buttons lie together under the right one: a thumb
// that slides from one to the next holds them all until it is lifted, and square too if it goes on to that. The right
// stick is for board presses.
class TouchControls {
public:
  // The id its events have in place of a controller's (the system counts its own up from 1).
  static constexpr u32 kGamepadId = 0xFFFFFFF0u;

  // Every event of the window, also while no game runs: it learns of controllers and of the first touch from them.
  void OnEvent(const platform::Event& event);
  // Where the game's picture is in the window, in pixels: the controls are laid out in it.
  void SetPicture(const Rect& picture) { picture_ = picture; }
  // Adds what has changed since the last call to `out`. With `listen` false (a menu is open) everything is let go.
  void TakeEvents(std::vector<platform::Event>& out, bool listen);
  // The player's setting (Settings > Controls); can change while a game runs.
  void SetEnabled(bool enabled) { enabled_ = enabled; }
  // Forgets everything held, without a word: the game it was for is gone.
  void Reset();

  bool Shown() const { return enabled_ && touched_ && controllers_ == 0; }
  // Into a canvas of the picture's size.
  void Draw(render::Canvas& canvas, render::FontId font, Vec2 size) const;

private:
  enum Control { South, East, West, North, L1, R1, L2, R2, Start, Select, Menu, L3, R3, Up, Down, Left, Right, kControls };
  // What a finger does is settled where it comes down.
  enum class Use { Button, Grab, DPad, LeftStick, RightStick, Nothing };
  struct Finger {
    u64 id = 0;
    Vec2 at;     // in units of which the picture is 1080 high, from its top left
    Vec2 from;   // a stick's middle: where it came down
    Use use = Use::Nothing;
    u32 grabs = 0;  // Grab: the controls it has slid over, a bit each
  };
  struct Shape {
    Vec2 centre, half;  // round when both halves are the same
  };
  static Shape ShapeOf(Control control, float width);
  // The button at a place, among those `from` to `to`, a little beside them counting as well.
  std::optional<Control> ControlAt(Vec2 at, Control from, Control to, float slack) const;
  static Vec2 Push(Finger& finger);
  void Slide(Finger& finger) const;
  Vec2 Units(const platform::Event& event) const;
  float Width() const { return picture_.h > 0.0f ? picture_.w / picture_.h * 1080.0f : 1920.0f; }

  Rect picture_{0.0f, 0.0f, 1920.0f, 1080.0f};
  std::vector<Finger> fingers_;
  bool held_[kControls] = {};
  Vec2 leftStick_, rightStick_;  // as last said, -1..1
  bool enabled_ = true;
  bool touched_ = false;
  bool wasShown_ = false;
  int controllers_ = 0;
};

}  // namespace ssx::app
