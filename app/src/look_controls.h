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
  online::Standing::Look look;

private:
  bool keys_[static_cast<size_t>(platform::Key::Count)] = {};
  struct Pad {
    float x = 0.0f, y = 0.0f;
    bool closer = false, away = false;
  };
  std::map<u32, Pad> pads_;
  bool dragging_ = false;
  Vec2 mouse_;
};

}  // namespace ssx::app
