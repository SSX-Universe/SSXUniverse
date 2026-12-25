#pragma once

#include "ssx/core/math.h"
#include "ssx/platform/event.h"
#include "ssx/render/canvas.h"

#include <optional>
#include <vector>

namespace ssx::app {

// A controller on the touch screen, drawn over a running game: a stick on the left that appears under the thumb, and
// the buttons of a DualShock. What is touched comes out as the events of a controller, so that nothing else has to know
// about touch: every game, the in-game menu's button and SSX Online take them as they take any. It shows once the
// screen has been touched, for as long as there is no real controller.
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
  // Forgets everything held, without a word: the game it was for is gone.
  void Reset();

  bool Shown() const { return touched_ && controllers_ == 0; }
  // Into a canvas of the picture's size.
  void Draw(render::Canvas& canvas, render::FontId font, Vec2 size) const;

private:
  enum Control { South, East, West, North, L1, R1, L2, R2, Start, Select, Menu, kControls };
  struct Finger {
    u64 id = 0;
    Vec2 at;     // in units of which the picture is 1080 high, from its top left
    Vec2 from;   // where it came down
    bool stick = false;
  };
  struct Shape {
    Vec2 centre, half;  // round when both halves are the same
  };
  static Shape ShapeOf(Control control, float width);
  std::optional<Control> ControlAt(Vec2 at) const;
  Vec2 Units(const platform::Event& event) const;
  float Width() const { return picture_.h > 0.0f ? picture_.w / picture_.h * 1080.0f : 1920.0f; }

  Rect picture_{0.0f, 0.0f, 1920.0f, 1080.0f};
  std::vector<Finger> fingers_;
  bool held_[kControls] = {};
  Vec2 stick_;  // as last said, -1..1
  bool touched_ = false;
  bool wasShown_ = false;
  int controllers_ = 0;
};

}  // namespace ssx::app
