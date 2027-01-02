// What other machines need to know of a rider here to hear them (RiderState::heard): how the board is on the snow, and what
// the ride told the game's sound system lately, each with a number of its own, as word of it is sent again.
#pragma once

#include "ssx/core/types.h"

#include "show.h"

#include <deque>
#include <span>
#include <vector>

namespace ssx::online::ssx3 {

class HeardSender {
public:
  // One step of a rider here, with the calls in it.
  void Step(const RideNoise& noise);
  std::vector<u8> Pack() const;
  // Goes on with the numbers of the machine that had them before, by which the others know what is new.
  void GoOn(u16 next) { next_ = next; }

private:
  static constexpr int kSaidFor = 18;  // steps: word goes out every three, so that several may get lost
  struct Said {
    RideNoise::Call call;
    int age = 0;
  };
  std::deque<Said> said_;
  RideNoise now_;
  u16 next_ = 0;  // the number of the next call
};

class HeardReceiver {
public:
  // What came with them: fills in how they are, and adds the calls that weren't heard yet. False, and nothing changed, if it
  // makes no sense; it comes from another machine.
  bool Read(std::span<const u8> data, RideNoise& noise);
  u16 Next() const { return next_; }

private:
  bool knows_ = false;
  u16 next_ = 0;
};

}  // namespace ssx::online::ssx3
