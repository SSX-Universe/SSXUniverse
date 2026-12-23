// What other machines need to know of a rider here to show their race display while somebody watches them
// (RiderState::display): the game's list of what there is on it (cHUDFX), as RideShow has it.
#pragma once

#include "ssx/core/types.h"

#include "show.h"

#include <span>
#include <vector>

namespace ssx::online::ssx3 {

std::vector<u8> PackDisplay(const RideShow& show);

class DisplayReceiver {
public:
  // What came with them, once for each step of `seconds`: puts it into `show`. Until something new comes, what lasts a
  // while goes on by itself. What makes no sense is left out; it comes from another machine.
  void Step(std::span<const u8> data, float seconds, RideShow& show);

private:
  std::vector<u8> last_;
  std::vector<Effect> effects_;
  float boost_ = 0.0f;
  bool backwards_ = false;
};

}  // namespace ssx::online::ssx3
