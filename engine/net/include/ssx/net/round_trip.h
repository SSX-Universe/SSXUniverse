#pragma once

#include <deque>
#include <optional>
#include <utility>

namespace ssx::net {

// How long it takes there and back, in seconds, from answers that also lay unread while a machine at either end stood still, such as while it
// loaded: the quickest of the last few seconds is what the way really takes. The first moments of a connection don't
// count at all, as both ends still have much to do then.
class RoundTripMeter {
public:
  explicit RoundTripMeter(double settles = 2.0) : settles_(settles) {}
  // Each time this machine looks for packets, before it reads them.
  void Look(double now) {
    if (looked_ >= 0.0 && now - looked_ > kStoodStill) stoodUntil_ = now;
    looked_ = now;
  }
  void Add(double now, double took) {
    if (first_ < 0.0) first_ = now;
    if (now - first_ < settles_) return;
    if (now - took < stoodUntil_) return;  // it waited here for who knows how long
    std::erase_if(last_, [&](const auto& s) { return now - s.first > kKept; });
    last_.emplace_back(now, took);
    best_ = took;
    for (const auto& [at, one] : last_) best_ = one < *best_ ? one : *best_;
  }
  std::optional<double> Best() const { return best_; }  // nothing until it has settled
  bool Answered() const { return first_ >= 0.0; }

private:
  static constexpr double kStoodStill = 0.3, kKept = 4.0;  // seconds
  std::deque<std::pair<double, double>> last_;             // when, and how long
  std::optional<double> best_;
  double settles_, first_ = -1.0, looked_ = -1.0, stoodUntil_ = -1e9;
};

}  // namespace ssx::net
