#include "ssx/core/same_math.h"
#include "ssx/online/course_motion.h"

#include <algorithm>
#include <cmath>

namespace ssx::online {
namespace {

// Where a texture has got to after `on` seconds' worth of `time`, for a speed of one.
float ScrolledOver(const CourseScroll& s, double time) {
  const double on = s.on, cycle = on + s.off;
  if (!(on > 0.0)) return 0.0f;
  if (s.kind == CourseScroll::Kind::Steady) {
    if (s.off <= 0.0f) return static_cast<float>(std::fmod(time, 4096.0));
    const double turns = std::floor(time / cycle);
    return static_cast<float>(std::fmod(turns * on, 4096.0) + std::min(time - turns * cycle, on));
  }
  // There in one turn, back in the next.
  const double in = std::fmod(time, cycle * 2.0);
  const bool back = in >= cycle;
  const float t = static_cast<float>(std::min(back ? in - cycle : in, on)), whole = s.on;
  float gone = t, all = whole;
  if (s.kind == CourseScroll::Kind::Eased) {
    all = whole * 0.25f;
    gone = t < whole * 0.5f ? t * t / (2.0f * whole) : all - (whole - t) * (whole - t) / (2.0f * whole);
  }
  return back ? all - gone : gone;
}

float CubicAt(const std::array<float, 4>& c, float t) { return ((c[0] * t + c[1]) * t + c[2]) * t + c[3]; }

// What a stretch of time from 0 to `length` shows `time` after `begin` of it.
float TimeInStretch(double time, float length, CourseMotion::Repeat repeat) {
  if (!(length > 0.0f)) return 0.0f;
  if (repeat == CourseMotion::Repeat::Once) return static_cast<float>(std::clamp(time, 0.0, static_cast<double>(length)));
  if (repeat == CourseMotion::Repeat::BackAndForth) {
    double in = std::fmod(time, length * 2.0);
    if (in < 0.0) in += length * 2.0;
    return static_cast<float>(in <= length ? in : length * 2.0 - in);
  }
  double in = std::fmod(time, static_cast<double>(length));
  if (in < 0.0) in += length;
  return static_cast<float>(in);
}

}  // namespace

Vec2 CourseScroll::At(double time) const {
  const float over = ScrolledOver(*this, time);
  const auto part = [](float v) { return v - std::floor(v); };  // whole textures don't show
  return {part(start.x + speed.x * over), part(start.y + speed.y * over)};
}

float CourseCurve::At(float time) const {
  if (pieces.empty()) return constant;
  const auto after = std::upper_bound(pieces.begin(), pieces.end(), time, [](float t, const Piece& p) { return t < p.start; });
  const Piece& piece = after == pieces.begin() ? *after : *(after - 1);
  return CubicAt(piece.c, std::clamp(time, piece.start, std::max(piece.start, piece.end)));
}

void CoursePath::At(float distance, Vec3& place, Vec3& direction) const {
  place = direction = {};
  if (pieces.empty() || !(length > 0.0f)) return;
  distance -= std::floor(distance / length) * length;
  const auto after = std::upper_bound(pieces.begin(), pieces.end(), distance, [](float d, const Piece& p) { return d < p.start; });
  const Piece& piece = after == pieces.begin() ? *after : *(after - 1);
  const float u = CubicAt(piece.along, distance - piece.start);
  place = ((piece.c[0] * u + piece.c[1]) * u + piece.c[2]) * u + piece.c[3];
  direction = (piece.c[0] * (3.0f * u) + piece.c[1] * 2.0f) * u + piece.c[2];
}

Placement FromAngles(Vec3 place, Vec3 angles) {
  const float sx = ssx::same::Sin(angles.x), cx = ssx::same::Cos(angles.x), sy = ssx::same::Sin(angles.y), cy = ssx::same::Cos(angles.y);
  const float sz = ssx::same::Sin(angles.z), cz = ssx::same::Cos(angles.z);
  return {{cy * cz, -cy * sz, sy},
          {sx * sy * cz + cx * sz, cx * cz - sx * sy * sz, -sx * cy},
          {sx * sz - cx * sy * cz, cx * sz * sy + sx * cz, cx * cy},
          place};
}

void EvaluateMotions(const std::vector<CourseMotion>& motions, const std::vector<CoursePath>& paths, double time,
                     std::vector<Placement>& out) {
  out.resize(motions.size());
  for (size_t i = 0; i < motions.size(); ++i) {
    const CourseMotion& m = motions[i];
    Placement at = m.base;
    if (m.path >= 0) {
      const CoursePath& path = paths[static_cast<size_t>(m.path)];
      Vec3 place, along;
      path.At(static_cast<float>(std::fmod(m.distance + m.speed * time, static_cast<double>(path.length))), place, along);
      const float tilt = m.tilts ? ssx::same::Atan2(along.z, ssx::same::Hypot(along.x, along.y)) : 0.0f;
      const float turn = m.turns ? -ssx::same::Atan2(along.y, along.x) : 0.0f;
      at = Combine(FromAngles({}, {0.0f, 0.0f, m.heading}), FromAngles(place, {0.0f, tilt, turn}));
    }
    if (m.keyed) {
      const float t = m.from + TimeInStretch(m.begin + time * m.rate, m.to - m.from, m.repeat);
      const auto value = [&](size_t k) { return m.curves[k].At(t); };
      at = Combine(FromAngles({value(0), value(1), value(2)}, {value(3), value(4), value(5)}), at);
    }
    if (m.parent >= 0) at = Combine(at, out[static_cast<size_t>(m.parent)]);
    out[i] = at;
  }
}

// As the game's flags do it: waves along the columns that add up from the held side, then ripples at every point.
ClothPoints ClothAt(const CourseCloth& cloth, double time, float windNow) {
  constexpr float kTurn = 2.0f * 3.14159265f;
  const bool both = cloth.firstHeld && cloth.lastHeld, neither = !cloth.firstHeld && !cloth.lastHeld, last = cloth.lastHeld && !both;
  const float wind = cloth.leastWind + windNow * (1.0f - cloth.leastWind);
  std::array<float, 4> phase, size;
  for (size_t i = 0; i < 4; ++i) {
    // The waves travel with the wind; its middle strength keeps them a matter of the time alone.
    const float speed = cloth.waves[i].speed * (cloth.leastWind + 0.5f * (1.0f - cloth.leastWind));
    phase[i] = -kTurn * (static_cast<float>(std::fmod(time * speed, 1.0)) + cloth.waves[i].begin);
    size[i] = cloth.waves[i].size * wind;
  }
  // How free a place along the cloth is, 0 to 1 from the held side.
  const auto freedom = [&](float along) { return neither ? 1.0f : both && along > 0.5f ? 1.0f - along : along; };
  std::array<Vec3, kClothColumns> column;
  float gathered[2] = {};
  for (size_t i = 0; i < kClothColumns; ++i) {
    const float along = static_cast<float>(i) / (kClothColumns - 1), loose = freedom(along);
    Vec3 moved = cloth.windy * (loose * wind) + cloth.calm * (loose * (1.0f - wind));
    for (size_t k = 0; k < 2; ++k) {
      const float angle = phase[k] + along * kTurn * cloth.waves[k].frequency;
      if (!both && !cloth.sideways) gathered[k] += size[k] * loose * ssx::same::Cos(angle);
      moved = moved + Vec3{size[k] * loose * ssx::same::Sin(angle), gathered[k], 0.0f};
    }
    column[last ? kClothColumns - 1 - i : i] = moved;
  }
  ClothPoints points;
  for (size_t j = 0; j < kClothRows; ++j) {
    const float down = static_cast<float>(j) / (kClothRows - 1);
    for (size_t i = 0; i < kClothColumns; ++i) {
      const float across = static_cast<float>(i) / (kClothColumns - 1);
      const float along = last ? 1.0f - across : across, loose = freedom(along);
      Vec3 p = (cloth.corners[0] * (1.0f - across) + cloth.corners[1] * across) * (1.0f - down) +
               (cloth.corners[2] * (1.0f - across) + cloth.corners[3] * across) * down;
      if (!(cloth.topHeld && j == 0)) {
        p = p + column[i];
        for (size_t k = 2; k < 4 && along > 0.0f; ++k) {
          const float angle = phase[k] + (along + down) * 0.5f * cloth.waves[k].frequency * kTurn;
          const float s = size[k] * ssx::same::Sin(angle), c = size[k] * ssx::same::Cos(angle);
          p = p + Vec3{loose * s, (loose + down) * 0.5f * c, (k == 2 ? down : 1.0f - down) * s};
        }
      }
      points[j * kClothColumns + i] = cloth.place.Point(p);
    }
  }
  return points;
}

float WindAt(double time, float gust) {
  // Each second's strength comes from the second's number, so the wind is the same for everyone.
  const auto strength = [&](double second) {
    u32 h = static_cast<u32>(static_cast<u64>(second)) * 2654435761u;
    h = (h ^ (h >> 15)) * 2246822519u;
    const float random = static_cast<float>((h ^ (h >> 13)) & 0xFFFF) / 65535.0f;
    // About the middle, as far as a few gusts in a row would take it.
    return std::clamp(0.5f + (random * 2.0f - 1.0f) * gust * 2.0f, 0.0f, 1.0f);
  };
  const double second = std::floor(std::max(time, 0.0));
  const float part = static_cast<float>(std::max(time, 0.0) - second);
  return strength(second) + (strength(second + 1.0) - strength(second)) * part;
}

}  // namespace ssx::online
