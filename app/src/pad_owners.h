#pragma once

#include "ssx/core/types.h"
#include "ssx/platform/event.h"

#include <algorithm>
#include <vector>

namespace ssx::app {

// Whose each controller is in a race with several players at one window. A guest has one of their own; the first player has
// all others. A controller that comes back has another id than before, so the next one connected goes to whoever has been
// without theirs the longest.
class PadOwners {
 public:
  void AddGuest(u32 gamepad) { guests_.push_back(gamepad); }
  // The player whose this event of a gamepad is: 0 for the first, 1 on for the guests.
  size_t Of(const platform::Event& e) {
    const auto found = e.gamepadId ? std::find(guests_.begin(), guests_.end(), e.gamepadId) : guests_.end();
    size_t player = found == guests_.end() ? 0 : static_cast<size_t>(found - guests_.begin()) + 1;
    if (e.type == platform::EventType::GamepadDisconnected) {
      if (player > 0) *found = 0;
      if (player > 0 || (used_ && e.gamepadId == used_)) lost_.push_back(player);
      if (player == 0 && e.gamepadId == used_) used_ = 0;
    } else if (e.type == platform::EventType::GamepadConnected && player == 0 && !lost_.empty()) {
      player = lost_.front();
      lost_.erase(lost_.begin());
      if (player > 0) guests_[player - 1] = e.gamepadId;
    } else if (e.type == platform::EventType::GamepadButtonDown && player == 0) {
      used_ = e.gamepadId;
      std::erase(lost_, size_t{0});  // they play on with another one
    }
    return player;
  }
  u32 Guest(size_t i) const { return guests_[i]; }  // 0 while it is gone

 private:
  std::vector<u32> guests_;
  std::vector<size_t> lost_;  // players without theirs, the longest first
  u32 used_ = 0;              // the first player's latest
};

}  // namespace ssx::app
