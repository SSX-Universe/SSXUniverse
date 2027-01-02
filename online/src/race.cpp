#include "ssx/core/same_math.h"
#include "ssx/online/race.h"

#include <algorithm>
#include <cmath>

namespace ssx::online {

i32 LapsAfter(const CourseRoute::Laps& laps, float left) {
  if (laps.rounds <= 0 || !(laps.length > 0.0f) || !(left >= laps.line)) return 0;
  return static_cast<i32>(std::min((left - laps.line) / laps.length, static_cast<float>(laps.rounds))) + 1;
}

// How far it is with the laps still to go (SSX Tricky's cBoarder::getDistanceLeft).
float Race::WholeLeft() const {
  const float left = way_.Left();
  if (lapsLeft_ == 0) return left;
  // Who has been over the line stays so, though they drift back over it.
  return static_cast<float>(std::min(left, nearest_) < laps_.line ? lapsLeft_ : lapsLeft_ - 1) * laps_.length + left;
}

void Race::Start(Vec3 at, Vec3 direction, double countdown) {
  way_.Start(at, direction);
  time_ = -countdown;
  finishedAt_ = 0.0;
  throughAt_ = -1.0;
  finished_ = out_ = false;
  steps_ = 0;
  lapsLeft_ = laps_.rounds > 0 && laps_.length > 0.0f ? laps_.rounds + 1 : 0;  // the start lies before the line
  nearest_ = way_.Left();
  whole_ = least_ = std::max(WholeLeft(), 0.0f);
}

void Race::GoOn(Vec3 at, Vec3 direction, double clock, float left) {
  way_.Start(at, direction);
  time_ = clock;
  least_ = left > 0.0f ? std::min(left, whole_) : whole_;  // nothing came of them yet
  lapsLeft_ = std::min(LapsAfter(laps_, least_), lapsLeft_);
  nearest_ = way_.Left();
}

void Race::Step(Vec3 at, Vec3 velocity, bool through) {
  constexpr double kGetsThere = 1.0;  // s
  time_ += step_;
  ++steps_;
  if (finished_ || !way_.Line() || time_ <= 0.0) return;
  if (!through) throughAt_ = -1.0;
  else if (throughAt_ < 0.0) throughAt_ = time_;
  else if (time_ - throughAt_ >= kGetsThere) {
    finished_ = true;
    finishedAt_ = throughAt_;
    least_ = 0.0f;
    return;
  }
  way_.Step(at, velocity, steps_ % 60 == 0);
  float left = way_.Left();
  if (laps_.rounds > 0) {
    constexpr float kAtTheEnd = 5.0f;  // m
    const float here = left;
    const bool again = here - nearest_ > laps_.length * 0.5f;
    if (again && lapsLeft_ > 0) nearest_ = here;
    if (here < nearest_) {
      // Only on the way that the line lies on: another one may be nearer for a moment, such as where the finish is above the start.
      const RouteLine& way = *way_.Line();
      const bool there = way.left >= laps_.line && (way.along.empty() || way.left - way.along.back() <= laps_.line);
      const bool over = lapsLeft_ > 0 && nearest_ >= laps_.line && here < laps_.line;
      if (over && there) --lapsLeft_;
      if (!over || there) nearest_ = here;  // else they still have the line before them
    }
    // Where a round begins at the finish, whoever gets there on the last one is already on the next.
    left = again && lapsLeft_ == 0 && nearest_ < kAtTheEnd ? 0.0f : WholeLeft();
  }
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

Checkpoints::Checkpoints(const CourseRoute& route, float whole) {
  constexpr float kSame = 120.0f;  // m: ways side by side have marks of their own for one checkpoint, each by its own length
  constexpr float kAtTheStart = 1.0f;
  const CourseRoute::Laps& laps = route.laps;
  const bool rounds = laps.rounds > 0 && laps.length > 0.0f;
  for (const RouteLine& way : route.ways) {
    for (const RouteMark& mark : way.marks) {
      if (mark.kind != RouteMark::Kind::Checkpoint || !(mark.seconds > 0.0f)) continue;
      const float left = way.left - mark.from;
      const i32 last = rounds ? std::min(laps.rounds, 100) : 0;
      // What lies before the first line is passed once, the rest on every round.
      for (i32 k = rounds && left > laps.line + laps.length ? last : 0; k <= last; ++k) {
        if (const float at = left + static_cast<float>(k) * laps.length; at > 0.0f && at < whole - kAtTheStart) places_.push_back({at, mark.seconds});
      }
    }
  }
  std::stable_sort(places_.begin(), places_.end(), [](const Place& a, const Place& b) { return a.left > b.left; });
  places_.erase(std::unique(places_.begin(), places_.end(), [](const Place& a, const Place& b) { return a.left - b.left < kSame; }), places_.end());
}

float Checkpoints::Pass(float left) {
  float seconds = 0.0f;
  for (; next_ < places_.size() && left <= places_[next_].left; ++next_) seconds += places_[next_].seconds;
  return seconds;
}

void ShownLeft::Step(float said, float speed, float seconds) {
  constexpr float kFar = 150.0f;     // m: somewhere else altogether, such as after being put back
  constexpr float kEases = 0.6f;     // s to make up most of a difference
  if (!(std::abs(said - left_) < kFar)) {
    left_ = said;
    return;
  }
  const float on = left_ - std::max(speed, 0.0f) * seconds;
  left_ = std::max(on + (said - on) * (1.0f - ssx::same::Exp(-seconds / kEases)), 0.0f);
}

}  // namespace ssx::online
