#pragma once

#include "ssx/core/types.h"

#include <bitset>

namespace ssx::net {

// Which of a sender's counters have come already, so that a packet that comes twice counts once. One far behind the newest is refused.
class FreshCounters {
public:
  bool Take(u64 counter) {  // and notes it
    const u64 size = had_.size();
    if (counter == 0 || (newest_ >= size && counter <= newest_ - size)) return false;
    if (counter > newest_) {
      if (counter - newest_ >= size) had_.reset();
      else for (u64 c = newest_ + 1; c < counter; ++c) had_.reset(c % size);
      newest_ = counter;
    } else if (had_.test(counter % size)) {
      return false;
    }
    had_.set(counter % size);
    return true;
  }

private:
  u64 newest_ = 0;
  std::bitset<1024> had_;  // of the counters up to the newest, by their remainder
};

}  // namespace ssx::net
