// Following riders down a course. How it is done, and the distances, are from the SSX 3 decomp's path/basepath.cpp,
// path/aipath.cpp, path/pathsys.cpp and ai/riderpath.cpp; any course with lines down it can use it.
#include "ssx/core/same_math.h"
#include "ssx/online/route.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ssx::online {
namespace {

constexpr float kFar = std::numeric_limits<float>::max();
constexpr float kAhead = 7.96f;     // how far in front a line has to suit as well
constexpr float kStrayed = 5.0f;    // aside, from which a nearer line is looked for
constexpr float kNearEnd = 2.0f;    // before a line's end, from where the next is needed
constexpr float kLookOn = 30.0f;    // how far on from the last place the nearest one is looked for
constexpr float kPastReset = 0.5f;

float Squared(Vec3 v) { return Dot(v, v); }
// Between which two points a place along a line is.
size_t PartAt(const RouteLine& line, float along) {
  const auto next = std::upper_bound(line.along.begin(), line.along.end(), along);
  const size_t i = static_cast<size_t>(next - line.along.begin());
  return std::clamp<size_t>(i, 1, line.points.size() - 1) - 1;
}
bool Finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

// How badly a line suits someone at `at` who will be at `soon`. SSX 3 measures from the place nearest to `soon`, which at
// a fork can favour the branch that isn't taken.
float Misfit(const RouteLine& line, Vec3 at, Vec3 soon) {
  const NearestOnLine on = FindNearest(line, at);
  return Squared(at - on.place) + Squared(soon - PlaceAlong(line, on.along + kAhead));
}

Vec3 Soon(Vec3 at, Vec3 velocity) {
  const float speed = Length(velocity);
  return speed > 0.0f ? at + velocity * (kAhead / speed) : at;
}

// cAIPath::getResetPos
float ResetAlong(const RouteLine& line, float along) {
  float past = along + kPastReset, reset = past;
  for (const RouteMark& m : line.marks) {
    if (along < m.from || along > m.to) continue;
    if (m.kind == RouteMark::Kind::Jump) past = std::max(past, m.to);
    if (m.kind == RouteMark::Kind::ResetFrom) reset = std::min(reset, m.from);
    if (m.kind == RouteMark::Kind::ResetTo) reset = std::max(reset, m.to);
  }
  return reset != along + kPastReset ? reset : past;
}

}  // namespace

bool ValidRoute(const CourseRoute& route) {
  const CourseRoute::Laps& laps = route.laps;
  if (laps.rounds < 0 || laps.rounds > 100 || !std::isfinite(laps.line) || !std::isfinite(laps.length)) return false;
  for (const auto* lines : {&route.ways, &route.lines}) {
    for (const RouteLine& line : *lines) {
      if (line.points.size() < 2 || line.along.size() != line.points.size() || !std::isfinite(line.left)) return false;
      if (!std::isfinite(line.along.back()) || !std::is_sorted(line.along.begin(), line.along.end()) || line.along[0] != 0.0f) return false;
      if (!std::all_of(line.points.begin(), line.points.end(), Finite)) return false;
      for (const RouteMark& m : line.marks) {
        if (!std::isfinite(m.from) || !std::isfinite(m.to) || !(m.seconds >= 0.0f && m.seconds <= 3600.0f)) return false;
      }
    }
  }
  return true;
}

void MeasureLine(RouteLine& line) {
  line.along.assign(line.points.size(), 0.0f);
  for (size_t i = 1; i < line.points.size(); ++i) line.along[i] = line.along[i - 1] + Length(line.points[i] - line.points[i - 1]);
}

bool LeadRound(RouteLine& line, Vec3 from, Vec3 to, std::span<const Vec3> around) {
  if (around.empty()) return false;
  constexpr float kHeight = 100.0f, kReach = 40.0f;  // m
  const auto side = [](Vec3 a, Vec3 b, Vec3 p) { return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x); };
  const auto level = [](Vec3 a, Vec3 b) { return ssx::same::Hypot(a.x - b.x, a.y - b.y); };
  size_t through = 0;
  for (size_t i = 1; i < line.points.size() && through == 0; ++i) {
    const Vec3 a = line.points[i - 1], b = line.points[i];
    if (std::abs(b.z - from.z) > kHeight) continue;
    if (side(from, to, a) * side(from, to, b) < 0.0f && side(a, b, from) * side(a, b, to) < 0.0f) through = i;
  }
  if (through == 0) return false;
  size_t leaves = through - 1;
  while (leaves > 0 && level(line.points[leaves], line.points[through]) < kReach) --leaves;
  // On from the nearest place of the way round, not back to its beginning.
  size_t first = 0;
  for (size_t i = 1; i < around.size(); ++i) {
    if (level(around[i], line.points[leaves]) < level(around[first], line.points[leaves])) first = i;
  }
  if (first + 1 < around.size()) ++first;
  size_t back = through;
  for (size_t i = through; i < line.points.size(); ++i) {
    if (level(line.points[i], around.back()) < level(line.points[back], around.back())) back = i;
  }
  const bool goesOn = back + 1 < line.points.size();

  RouteLine out = line;
  out.points.resize(leaves + 1), out.along.resize(leaves + 1);
  const auto add = [&](Vec3 p) { out.along.push_back(out.along.back() + Length(p - out.points.back())), out.points.push_back(p); };
  for (size_t i = first; i < around.size(); ++i) add(around[i]);
  const float gone = line.along[leaves];
  float resumes = 1e30f, later = 0.0f;
  if (goesOn) {
    add(line.points[back + 1]);
    resumes = line.along[back + 1], later = out.along.back() - resumes;
    for (size_t i = back + 2; i < line.points.size(); ++i) out.points.push_back(line.points[i]), out.along.push_back(line.along[i] + later);
  }
  std::erase_if(out.marks, [&](const RouteMark& m) { return m.to > gone && m.from < resumes; });
  for (RouteMark& m : out.marks) {
    if (m.from >= resumes) m.from += later, m.to += later;
  }
  line = std::move(out);
  return true;
}

float LengthOf(const RouteLine& line) { return line.along.empty() ? 0.0f : line.along.back(); }

Vec3 PlaceAlong(const RouteLine& line, float along) {
  if (line.points.empty()) return {};
  const size_t i = PartAt(line, along);
  const float length = line.along[i + 1] - line.along[i];
  const float part = length > 0.0f ? std::clamp((along - line.along[i]) / length, 0.0f, 1.0f) : 1.0f;
  return line.points[i] + (line.points[i + 1] - line.points[i]) * part;
}

Vec3 HeadingAlong(const RouteLine& line, float along) {
  if (line.points.empty()) return {1, 0, 0};
  const size_t i = PartAt(line, along);
  const Vec3 heading = Normalised(line.points[i + 1] - line.points[i]);
  return Length(heading) > 0.5f ? heading : Vec3{1, 0, 0};
}

NearestOnLine FindNearest(const RouteLine& line, Vec3 at, const NearestOnLine* from) {
  NearestOnLine best;
  float bestAside = kFar;
  const float limit = from ? from->along + kLookOn : kFar;
  for (size_t i = from ? from->part : 0; i + 1 < line.points.size(); ++i) {
    const Vec3 part = line.points[i + 1] - line.points[i], to = at - line.points[i];
    const float size = part.x * part.x + part.y * part.y;
    const float along = size > 0.0f ? (to.x * part.x + to.y * part.y) / size : 0.0f, t = std::clamp(along, 0.0f, 1.0f);
    const Vec3 place = line.points[i] + part * t, off = at - place;
    const float aside = off.x * off.x + off.y * off.y;
    if (aside < bestAside) {
      bestAside = aside;
      best = {line.along[i] + (line.along[i + 1] - line.along[i]) * t, place, std::sqrt(aside), static_cast<u32>(i)};
      if (from && t == along) break;
    }
    if (line.along[i + 1] > limit) break;
  }
  return best;
}

void RouteFollower::Start(Vec3 at, Vec3 velocity) {
  line_ = nullptr;
  now_ = {};
  Change(at, velocity, false);
}

// cRider::checkTrackPathSwitch and checkAIPathSwitch, but from all of the lines rather than the few whose boxes are near.
void RouteFollower::Change(Vec3 at, Vec3 velocity, bool other) {
  const Vec3 soon = Soon(at, velocity);
  const RouteLine* best = line_;
  float least = kFar;
  for (const RouteLine& line : *lines_) {
    if (other && &line == line_) continue;
    if (const float misfit = Misfit(line, at, soon); misfit < least) least = misfit, best = &line;
  }
  if (!best) return;
  // Also the same one afresh, as someone may have come back onto an earlier part of it.
  line_ = best;
  now_ = FindNearest(*line_, at);
}

void RouteFollower::Step(Vec3 at, Vec3 velocity, bool look) {
  if (!line_) return;
  const float before = now_.along;
  now_ = FindNearest(*line_, at, &now_);
  if (look && now_.aside > kStrayed) {
    Change(at, velocity, false);
  } else if (now_.along > LengthOf(*line_) - kNearEnd) {
    Change(at, velocity, true);
  } else if (std::any_of(line_->marks.begin(), line_->marks.end(), [&](const RouteMark& m) {
               return m.kind == RouteMark::Kind::Fork && m.from <= now_.along && m.to >= before;
             })) {
    Change(at, velocity, false);
  }
}

Vec3 RouteFollower::Ahead(float by) const { return line_ ? PlaceAlong(*line_, now_.along + by) : Vec3{}; }

Vec3 RouteFollower::Heading() const {
  if (!line_) return {1, 0, 0};
  const Vec3 to = Ahead() - now_.place, level = Normalised(Vec3{to.x, to.y, 0});
  return Length(level) > 0.5f ? level : HeadingAlong(*line_, now_.along);
}

float MarkEnd(const RouteLine& line, const RouteMark& mark, float metre, float length) {
  constexpr float kSame = 0.001f;
  const float end = mark.to * metre;
  const bool putsBack = mark.kind == RouteMark::Kind::Jump || mark.kind == RouteMark::Kind::ResetFrom || mark.kind == RouteMark::Kind::ResetTo;
  return putsBack && std::abs(mark.to - LengthOf(line)) < kSame ? std::max(end, length) : end;
}

// cRider::switchToResetPath
bool FindResetPlace(const CourseRoute& route, Vec3 at, Vec3& place, Vec3& heading) {
  const RouteLine* best = nullptr;
  float least = kFar;
  for (const RouteLine& line : route.lines) {
    if (!line.resets) continue;
    const NearestOnLine on = FindNearest(line, at);
    const float misfit = Squared(at - on.place) + Squared(at - PlaceAlong(line, ResetAlong(line, on.along + kAhead)));
    if (misfit < least) least = misfit, best = &line;
  }
  if (!best) return false;
  const float along = ResetAlong(*best, FindNearest(*best, at).along);
  place = PlaceAlong(*best, along);
  heading = HeadingAlong(*best, along);
  return true;
}

}  // namespace ssx::online
