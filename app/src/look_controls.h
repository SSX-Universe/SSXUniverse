#pragma once

#include "ssx/core/math.h"
#include "ssx/online/outfit.h"
#include "ssx/platform/event.h"

#include <map>

namespace ssx::app {

// How a character who stands in a menu is looked at. The right stick, A and D or dragging with the mouse turns them; the
// shoulder buttons, Q and E or the wheel over them bring them closer, and then the right stick, W and S look up and down.
class LookControls {
public:
  void OnEvent(const platform::Event& event);
  void Update(float dt);

  Rect stage;          // where they are, in pixels
  bool typing = false;  // the keys and buttons are for a text
  bool pen = false;     // the shoulder buttons are for a picture that is painted on
  // The left stick, the directions and the arrows, each way up to 1, and whether what paints is held.
  Vec2 Moves() const;
  bool Held() const;
  online::Standing::Look look;

private:
  bool keys_[static_cast<size_t>(platform::Key::Count)] = {};
  struct Pad {
    float x = 0.0f, y = 0.0f;
    bool closer = false, away = false;
    Vec2 left;
    bool ways[4] = {};  // up, down, left, right
    bool south = false, east = false;  // either can be the one to confirm with
  };
  std::map<u32, Pad> pads_;
  bool dragging_ = false;
  Vec2 mouse_;
};

}  // namespace ssx::app
