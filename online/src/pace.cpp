#include "ssx/online/pace.h"

#include <algorithm>

namespace ssx::online {

double Pace::Step(double measured) {
  constexpr double kHitch = 1.75;   // times as long as usual, or as short: the pace has changed
  constexpr double kFollows = 0.05;  // of a difference, each picture
  constexpr double kChanges = 0.25;  // the same, when the pace may have changed
  constexpr double kMadeUp = 0.1;
  constexpr double kMostOwed = 0.05;  // seconds: a clock put right by more is followed at once
  owed_ += measured;
  if (measured > usual_ * kHitch || (measured > 0.0 && measured * kHitch < usual_) || owed_ > usual_ + kMostOwed || owed_ < -kMostOwed) {
    usual_ = std::max(usual_ > 0.0 ? usual_ + (measured - usual_) * kChanges : measured, 0.0);
    const double all = std::max(owed_, 0.0);  // none while they are ahead
    owed_ -= all;
    return all;
  }
  if (measured > 0.0) usual_ += (measured - usual_) * kFollows;
  const double now = std::max(usual_ + (owed_ - usual_) * kMadeUp, 0.0);
  owed_ -= now;
  return now;
}

}  // namespace ssx::online
