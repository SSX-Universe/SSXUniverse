#pragma once

#include "ssx/host/host_api.h"
#include "ssx/platform/event.h"

#include <array>
#include <vector>

namespace ssx::app {

// Controller state for a running game, built from the window's events: gamepads are players in the order they
// connected, and the keyboard is player 0 while no gamepad is connected. Also notices the player asking to leave
// the game (Escape, or Back and Start held together for a second).
class PadTracker {
public:
  void OnEvent(const platform::Event& event);
  void Update(float dt);

  // Player `player`'s controls; false when nobody is there.
  bool State(int player, SsxPadState& out) const;
  // The gamepad of player `player`, or 0 when they have none.
  u32 GamepadOf(int player) const { return player >= 0 && static_cast<size_t>(player) < pads_.size() ? pads_[static_cast<size_t>(player)].id : 0; }

  bool LeaveRequested() const { return leave_; }

private:
  struct Pad {
    u32 id = 0;
    SsxPadState state{};
  };
  Pad* Find(u32 id);

  std::vector<Pad> pads_;
  std::array<bool, static_cast<size_t>(platform::Key::Count)> keys_{};
  float comboHeld_ = 0.0f;
  bool leave_ = false;
};

}  // namespace ssx::app
