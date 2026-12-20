#include "ssx/online/race.h"

#include <algorithm>

namespace ssx::online {

void Race::Start(Vec3 at, Vec3 direction, double countdown) {
  way_.Start(at, direction);
  time_ = -countdown;
  finishedAt_ = 0.0;
  finished_ = out_ = false;
  steps_ = 0;
  whole_ = least_ = std::max(way_.Left(), 0.0f);
}

void Race::Step(Vec3 at, Vec3 velocity) {
  time_ += step_;
  ++steps_;
  if (finished_ || !way_.Line() || time_ <= 0.0) return;
  way_.Step(at, velocity, steps_ % 60 == 0);
  const float left = way_.Left();
  if (left >= least_) return;
  if (left <= 0.0f) {  // between two steps
    finished_ = true;
    finishedAt_ = std::max(time_ - step_ * static_cast<double>(-left / (least_ - left)), 0.0);
  }
  least_ = std::max(left, 0.0f);
}

void Race::Stop() {
  if (finished_) return;
  finished_ = out_ = true;
  finishedAt_ = std::max(time_, 0.0);
}

float Race::Done() const { return whole_ > 0.0f ? std::clamp(1.0f - Left() / whole_, 0.0f, 1.0f) : 0.0f; }

}  // namespace ssx::online
