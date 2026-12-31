#include "ssx/online/ground.h"

#include <algorithm>
#include <cmath>

// How a line meets a patch follows SSX 3 (PS2), so that riding on it can too: a grid of 10 x 10 points finds the place,
// and a few steps towards the true curve refine it. Ported from the decomp's intersect/worldinttypes.cpp (IsPatchInt)
// and intersect/worldline.cpp (IsTriInt, IntersectSubPatch).
namespace ssx::online {
namespace {

constexpr float kSquare = 32.0f;  // metres

i32 Square(float at) { return static_cast<i32>(std::floor(std::clamp(at, -1e6f, 1e6f) / kSquare)); }
u64 SquareKey(i32 x, i32 y) { return static_cast<u64>(static_cast<u32>(x)) << 32 | static_cast<u32>(y); }
Vec3 Least(Vec3 a, Vec3 b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
Vec3 Most(Vec3 a, Vec3 b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }

void Evaluate(const std::array<Vec3, 16>& c, float u, float v, Vec3& place, Vec3& alongU, Vec3& alongV) {
  std::array<Vec3, 4> p, slope;
  for (size_t k = 0; k < 4; ++k) {
    p[k] = ((c[4 * k] * u + c[4 * k + 1]) * u + c[4 * k + 2]) * u + c[4 * k + 3];
    slope[k] = (c[4 * k] * (3.0f * u) + c[4 * k + 1] * 2.0f) * u + c[4 * k + 2];
  }
  place = ((p[0] * v + p[1]) * v + p[2]) * v + p[3];
  alongU = ((slope[0] * v + slope[1]) * v + slope[2]) * v + slope[3];
  alongV = (p[0] * (3.0f * v) + p[1] * 2.0f) * v + p[2];
}

Vec3 OnCurve(const std::array<Vec3, 4>& c, float u) { return ((c[0] * u + c[1]) * u + c[2]) * u + c[3]; }

bool MeetsTriangle(Vec3 start, Vec3 along, Vec3 a, Vec3 b, Vec3 c, GroundHit& hit) {
  const Vec3 cross = Cross(a - b, b - c);
  const float size = Length(cross);
  if (!(size > 1e-5f)) return false;
  const Vec3 normal = cross * (1.0f / size);
  const float approach = Dot(along, normal);
  if (std::abs(approach) < 1e-10f) return false;
  const float at = Dot(a - start, normal) / approach;
  if (!(at >= 0.0f && at <= 1.0f)) return false;
  const Vec3 place = start + along * at;
  // A hair's breadth outside counts, so that nothing falls between two triangles.
  const auto inside = [&](Vec3 from, Vec3 to) {
    const Vec3 edge = to - from;
    return Dot(Cross(edge, place - from), normal) >= -1e-4f * Length(edge);
  };
  if (!inside(a, b) || !inside(b, c) || !inside(c, a)) return false;
  hit.place = place;
  hit.normal = normal;
  hit.along = at;
  return true;
}

// Newton's steps from the middle of a grid cell to where the line meets the curve itself.
void Refine(const std::array<Vec3, 16>& c, Vec3 start, Vec3 along, float u, float v, GroundHit& hit) {
  Vec3 at, du, dv;
  Evaluate(c, u, v, at, du, dv);
  for (int i = 0; i < 4; ++i) {
    // du * a + dv * b - along * t = start - at
    const Vec3 to = start - at, line = along * -1.0f;
    const float whole = Dot(du, Cross(dv, line));
    if (std::abs(whole) < 1e-12f) return;
    u += Dot(to, Cross(dv, line)) / whole;
    v += Dot(du, Cross(to, line)) / whole;
    if (!(u >= 0.0f && u <= 1.0f && v >= 0.0f && v <= 1.0f)) return;
    Evaluate(c, u, v, at, du, dv);
  }
  hit.place = at;
  hit.normal = Normalised(Cross(dv, du));
  hit.u = u;
  hit.v = v;
}

// --- Bodies (the decomp's intersect/riderspheretree.cpp, worldrider.cpp, treedef.cpp and intersect.cpp) ---

// Whether the line from `from` along `edge` goes through a ball, with `v` from there to its centre.
bool EdgeMeetsBall(Vec3 v, Vec3 edge, float square) {
  const float length = Length(edge);
  if (!(length > 0.0f)) return false;
  const float t = Dot(v, edge) / length;
  if (t < 0.0f) return false;
  const float aside = Dot(v, v) - t * t;
  return aside <= square && length >= t - std::sqrt(square - aside);
}

struct Triangle {
  Vec3 a, b, c, normal;
};

bool InTriangle(const Triangle& t, Vec3 place) {
  const auto inside = [&](Vec3 from, Vec3 to) { return Dot(Cross(to - from, place - from), t.normal) >= -1e-4f * Length(to - from); };
  return inside(t.a, t.b) && inside(t.b, t.c) && inside(t.c, t.a);
}

bool BallMeetsTriangle(const Ball& ball, const Triangle& t, Vec3 dropped) {
  if (InTriangle(t, dropped)) return true;
  const float square = ball.radius * ball.radius;
  const Vec3 v = ball.centre - t.a;
  return Dot(v, v) < square || EdgeMeetsBall(v, t.b - t.a, square) || EdgeMeetsBall(v, t.c - t.a, square) ||
         EdgeMeetsBall(ball.centre - t.b, t.c - t.b, square);
}

bool BodyMeetsTriangle(const Body& body, Triangle t, bool bothSides, bool frontOnly, Touch& touch) {
  float away = Dot(t.normal, body.around.centre - t.a);
  if (!(std::abs(away) <= body.around.radius) || (frontOnly && !bothSides && away < 0.0f)) return false;
  if (bothSides && away < 0.0f) {
    away = -away;
    t = {t.a, t.c, t.b, t.normal * -1.0f};
  }
  if (!BallMeetsTriangle(body.around, t, body.around.centre - t.normal * away)) return false;
  float least = 1e10f;
  for (const Ball& ball : body.balls) {
    const float d = Dot(t.normal, ball.centre - t.a);
    const Vec3 dropped = ball.centre - t.normal * d;
    if (!((body.deep ? d : std::abs(d)) < ball.radius) || d >= least || !BallMeetsTriangle(ball, t, dropped)) continue;
    least = d;
    touch.place = dropped;
    touch.normal = t.normal;
    touch.depth = ball.radius - d;
  }
  return least != 1e10f;
}

// Out through the nearest side, for a ball whose centre is over one.
bool BallMeetsBox(const Ball& ball, Vec3 low, Vec3 high, Touch& touch) {
  const std::array<float, 3> at{ball.centre.x, ball.centre.y, ball.centre.z}, from{low.x, low.y, low.z}, to{high.x, high.y, high.z};
  const std::array<Vec3, 3> axes{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  float best = 1e30f;
  for (size_t k = 0; k < 3; ++k) {
    const size_t i = (k + 1) % 3, j = (k + 2) % 3;
    if (at[i] < from[i] || at[i] > to[i] || at[j] < from[j] || at[j] > to[j]) continue;
    const float below = at[k] - from[k] + ball.radius, above = to[k] - at[k] + ball.radius;
    if (below < 0.0f || above < 0.0f) continue;
    if (below < best) {
      best = touch.depth = below;
      touch.normal = axes[k] * -1.0f;
      touch.place = ball.centre + axes[k] * (from[k] - at[k]);
    }
    if (above < best) {
      best = touch.depth = above;
      touch.normal = axes[k];
      touch.place = ball.centre + axes[k] * (to[k] - at[k]);
    }
  }
  return best != 1e30f;
}

bool BallMeetsBalls(const Ball& ball, std::span<const Ball> balls, Touch& touch) {
  for (const Ball& other : balls) {
    const Vec3 to = ball.centre - other.centre;
    const float reach = ball.radius + other.radius, square = Dot(to, to);
    if (!(square < reach * reach) || square == 0.0f) continue;
    const float distance = std::sqrt(square);
    touch.normal = to * (1.0f / distance);
    touch.depth = reach - distance;
    touch.place = ball.centre - touch.normal * (ball.radius - touch.depth);
    return true;
  }
  return false;
}

bool Apart(Vec3 aLow, Vec3 aHigh, Vec3 bLow, Vec3 bHigh) {
  return aLow.x > bHigh.x || aHigh.x < bLow.x || aLow.y > bHigh.y || aHigh.y < bLow.y || aLow.z > bHigh.z || aHigh.z < bLow.z;
}

Vec3 Into(const Placement& p, float size, Vec3 place) {
  const Vec3 to = place - p.offset;
  return Vec3{Dot(to, p.x), Dot(to, p.y), Dot(to, p.z)} * (1.0f / size);
}

constexpr Vec3 Wide(float r) { return {r, r, r}; }
constexpr float kFloor = 0.8f;

constexpr float kLongestRailPiece = 1e4f;  // m; longer is a damaged one: it would be over half the mountain

}  // namespace

Ground::Ground(std::span<const GroundPatch> patches, std::span<const SolidShape> shapes, std::span<const CourseSolid> solids,
               std::span<const CourseMotion> motions, std::span<const CoursePath> paths, std::span<const CourseRail> rails)
    : shapes_(shapes.begin(), shapes.end()), motions_(motions.begin(), motions.end()), paths_(paths.begin(), paths.end()), rails_(rails.begin(), rails.end()) {
  patches_.reserve(patches.size());
  boxes_.reserve(patches.size());
  for (const GroundPatch& patch : patches) {
    const u32 index = static_cast<u32>(patches_.size());
    Cell& cell = patches_.emplace_back();
    cell.from = patch;
    for (u32 i = 0; i < kPoints; ++i) {
      for (u32 j = 0; j < kPoints; ++j) {
        Vec3 du, dv;
        Evaluate(patch.c, static_cast<float>(i) / (kPoints - 1), static_cast<float>(j) / (kPoints - 1), cell.points[i * kPoints + j], du, dv);
      }
    }
    cell.low = cell.high = cell.points[0];
    for (const Vec3 p : cell.points) {
      cell.low = Least(cell.low, p);
      cell.high = Most(cell.high, p);
    }
    for (u32 i = 0; i + 1 < kPoints; ++i) {
      Box& row = cell.rows[i];
      row.low = row.high = cell.points[i * kPoints];
      for (u32 j = 1; j < 2 * kPoints; ++j) row.low = Least(row.low, cell.points[i * kPoints + j]), row.high = Most(row.high, cell.points[i * kPoints + j]);
    }
    boxes_.push_back({cell.low, cell.high});
    for (i32 x = Square(cell.low.x); x <= Square(cell.high.x); ++x) {
      for (i32 y = Square(cell.low.y); y <= Square(cell.high.y); ++y) squares_[SquareKey(x, y)].push_back(index);
    }
  }

  for (u32 rail = 0; rail < rails_.size(); ++rail) {
    if (rails_[rail].path < 0 || static_cast<size_t>(rails_[rail].path) >= paths_.size()) continue;
    for (const CoursePath::Piece& from : paths_[static_cast<size_t>(rails_[rail].path)].pieces) {
      const u32 index = static_cast<u32>(railPieces_.size());
      railPieces_.push_back({.rail = rail, .first = from.c, .c = from.c, .low = {}, .high = {}});
      Reach(index);
      if (const RailPiece& piece = railPieces_.back(); !(Length(piece.high - piece.low) < kLongestRailPiece)) railPieces_.pop_back();
    }
  }

  for (const bool moves : {true, false}) {
    for (const CourseSolid& from : solids) {
      if ((from.motion >= 0) != moves || from.shape >= shapes_.size()) continue;
      Standing& solid = solids_.emplace_back();
      solid.from = from;
      solid.place = solid.next = from.place;
      if (from.ridden) {
        solid.ground = static_cast<u32>(patches_.size() + solidGround_.size());
        solidGround_.push_back({.c = {}, .kind = from.kind, .landing = from.landing, .slide = from.slide});
      }
      Place(solid);
      if (moves) {
        ++moving_;
        continue;
      }
      const u32 index = static_cast<u32>(solids_.size() - 1);
      for (i32 x = Square(solid.low.x); x <= Square(solid.high.x); ++x) {
        for (i32 y = Square(solid.low.y); y <= Square(solid.high.y); ++y) solidSquares_[SquareKey(x, y)].push_back(index);
      }
    }
  }
  MoveTo(0.0, 1.0 / 60.0);
}

void Ground::Reach(u32 index) {
  RailPiece& piece = railPieces_[index];
  piece.low = piece.high = piece.c[3];
  constexpr int kParts = 16;
  for (int i = 1; i <= kParts; ++i) {
    const Vec3 at = OnCurve(piece.c, static_cast<float>(i) / kParts);
    piece.low = Least(piece.low, at);
    piece.high = Most(piece.high, at);
  }
  if (!(Length(piece.high - piece.low) < kLongestRailPiece)) return;
  for (i32 x = Square(piece.low.x); x <= Square(piece.high.x); ++x) {
    for (i32 y = Square(piece.low.y); y <= Square(piece.high.y); ++y) railSquares_[SquareKey(x, y)].push_back(index);
  }
}

void Ground::PutRail(u32 index, const Placement& moved) {
  if (index >= rails_.size()) return;
  const auto known = movedRails_.find(index);
  const Placement was = known != movedRails_.end() ? known->second : Placement{};
  if (was.offset == moved.offset && was.x == moved.x && was.y == moved.y && was.z == moved.z) return;
  // A turn and a way somewhere, and nothing else, whatever the course's game says.
  if (!(std::abs(moved.offset.x) + std::abs(moved.offset.y) + std::abs(moved.offset.z) < 1e6f && Length(moved.x) + Length(moved.y) + Length(moved.z) < 4.0f)) return;
  movedRails_[index] = moved;
  for (u32 i = 0; i < railPieces_.size(); ++i) {
    RailPiece& piece = railPieces_[i];
    if (piece.rail != index) continue;
    for (i32 x = Square(piece.low.x); x <= Square(piece.high.x); ++x) {
      for (i32 y = Square(piece.low.y); y <= Square(piece.high.y); ++y) {
        if (const auto square = railSquares_.find(SquareKey(x, y)); square != railSquares_.end()) std::erase(square->second, i);
      }
    }
    for (size_t c = 0; c < 3; ++c) piece.c[c] = moved.Direction(piece.first[c]);
    piece.c[3] = moved.Point(piece.first[3]);
    Reach(i);
  }
}

// Its box on the course, from that of its shape.
void Ground::Place(Standing& solid) const {
  const SolidShape& shape = shapes_[solid.from.shape];
  const Vec3 middle = (shape.low + shape.high) * 0.5f, half = (shape.high - shape.low) * 0.5f;
  const Vec3 centre = solid.place.Point(middle * solid.from.size);
  const auto reach = [&](float Vec3::*axis) {
    return (std::abs(solid.place.x.*axis) * half.x + std::abs(solid.place.y.*axis) * half.y + std::abs(solid.place.z.*axis) * half.z) * solid.from.size;
  };
  const Vec3 far{reach(&Vec3::x), reach(&Vec3::y), reach(&Vec3::z)};
  solid.low = centre - far;
  solid.high = centre + far;
}

void Ground::MoveTo(double time, double step) {
  if (moving_ == 0) return;
  EvaluateMotions(motions_, paths_, time, places_);
  EvaluateMotions(motions_, paths_, time + step, nextPlaces_);
  for (size_t i = 0; i < moving_; ++i) {
    Standing& solid = solids_[i];
    if (solid.adrift) continue;  // whoever puts it knows better
    const size_t motion = static_cast<size_t>(solid.from.motion);
    solid.place = Combine(solid.from.place, places_[motion]);
    solid.next = Combine(solid.from.place, nextPlaces_[motion]);
    solid.step = static_cast<float>(step);
    Place(solid);
  }
}

void Ground::Put(u32 index, bool there, const Placement& place) {
  if (index >= solids_.size() || !solids_[index].from.loose) return;
  Standing& solid = solids_[index];
  const bool known = std::abs(place.offset.x) + std::abs(place.offset.y) + std::abs(place.offset.z) < 1e6f && Length(place.x) + Length(place.y) + Length(place.z) < 4.0f;
  solid.there = there && known;
  const Placement& now = solid.place;
  if (!solid.there || (now.offset == place.offset && now.x == place.x && now.y == place.y && now.z == place.z)) return;
  // The squares know it where it stood at first; from now on it is looked at by itself.
  if (!solid.adrift && index >= moving_) adrift_.push_back(index);
  const Vec3 moved = solid.adrift ? place.offset - now.offset : Vec3{};
  solid.adrift = true;
  solid.place = solid.next = place;
  if (solid.from.motion >= 0) {  // it goes on as it has: riders on it are taken along
    constexpr float kFurthest = 2.0f;  // m in a step; more than that is a jump
    if (Length(moved) < kFurthest) solid.next.offset = place.offset + moved;
    solid.step = 1.0f / 60.0f;
  }
  Place(solid);
}

template <typename Use> void Ground::ForSolids(Vec3 low, Vec3 high, bool ridden, Use&& use) const {
  const auto look = [&](const Standing& solid) {
    if (solid.there && solid.from.ridden == ridden && !Apart(low, high, solid.low, solid.high)) use(solid, shapes_[solid.from.shape]);
  };
  for (size_t i = 0; i < moving_; ++i) look(solids_[i]);
  for (const u32 index : adrift_) look(solids_[index]);
  const i32 x0 = Square(low.x), y0 = Square(low.y);
  for (i32 x = x0; x <= Square(high.x); ++x) {
    for (i32 y = y0; y <= Square(high.y); ++y) {
      const auto found = solidSquares_.find(SquareKey(x, y));
      if (found == solidSquares_.end()) continue;
      for (const u32 index : found->second) {
        const Standing& solid = solids_[index];
        if (solid.adrift) continue;
        // One over several squares counts in the first that both are in.
        if (x == std::max(x0, Square(solid.low.x)) && y == std::max(y0, Square(solid.low.y))) look(solid);
      }
    }
  }
}

void Ground::TouchesGround(const Body& body, Vec3 floor, std::vector<Touch>& touches) const {
  const Vec3 low = body.around.centre - Wide(body.around.radius), high = body.around.centre + Wide(body.around.radius);
  if (!std::isfinite(Dot(low, low)) || !std::isfinite(Dot(high, high))) return;
  const i32 x0 = Square(low.x), y0 = Square(low.y);
  for (i32 x = x0; x <= Square(high.x); ++x) {
    for (i32 y = y0; y <= Square(high.y); ++y) {
      const auto found = squares_.find(SquareKey(x, y));
      if (found == squares_.end()) continue;
      for (const u32 index : found->second) {
        const Cell& cell = patches_[index];
        if (Apart(low, high, cell.low, cell.high)) continue;
        if (x != std::max(x0, Square(cell.low.x)) || y != std::max(y0, Square(cell.low.y))) continue;
        Touch touch{.patch = index};
        const auto meets = [&](Vec3 a, Vec3 b, Vec3 c) {
          const Vec3 cross = Cross(a - b, b - c);
          const float size = Length(cross);
          if (!(size > 1e-5f)) return false;
          const Vec3 normal = cross * (1.0f / size);
          return Dot(normal, floor) <= kFloor && BodyMeetsTriangle(body, {a, b, c, normal}, false, false, touch);
        };
        bool met = false;
        for (u32 i = 0; i + 1 < kPoints && !met; ++i) {
          for (u32 j = 0; j + 1 < kPoints && !met; ++j) {
            const Vec3* p = &cell.points[i * kPoints + j];
            const Vec3 p00 = p[0], p01 = p[1], p10 = p[kPoints], p11 = p[kPoints + 1];
            if (Apart(low, high, Least(Least(p00, p01), Least(p10, p11)), Most(Most(p00, p01), Most(p10, p11)))) continue;
            met = meets(p11, p10, p01) || meets(p01, p10, p00);
          }
        }
        if (met) touches.push_back(touch);
      }
    }
  }
  ForSolids(low, high, true, [&](const Standing& solid, const SolidShape& shape) { TouchesSolid(body, &floor, solid, shape, touches); });
}

void Ground::PatchesNear(Vec3 low, Vec3 high, std::vector<u32>& patches) const {
  if (!std::isfinite(Dot(low, low)) || !std::isfinite(Dot(high, high))) return;
  const size_t before = patches.size();
  const i32 x0 = Square(low.x), y0 = Square(low.y);
  for (i32 x = x0; x <= Square(high.x); ++x) {
    for (i32 y = y0; y <= Square(high.y); ++y) {
      const auto found = squares_.find(SquareKey(x, y));
      if (found == squares_.end()) continue;
      for (const u32 index : found->second) {
        const Cell& cell = patches_[index];
        if (Apart(low, high, cell.low, cell.high) || x != std::max(x0, Square(cell.low.x)) || y != std::max(y0, Square(cell.low.y))) continue;
        patches.push_back(index);
      }
    }
  }
  std::sort(patches.begin() + static_cast<std::ptrdiff_t>(before), patches.end());
}

void Ground::SolidsNear(Vec3 low, Vec3 high, bool ridden, std::vector<u32>& solids) const {
  if (!std::isfinite(Dot(low, low)) || !std::isfinite(Dot(high, high))) return;
  const size_t before = solids.size();
  ForSolids(low, high, ridden, [&](const Standing& solid, const SolidShape&) {
    if (!solid.from.passes) solids.push_back(static_cast<u32>(&solid - solids_.data()));
  });
  std::sort(solids.begin() + static_cast<std::ptrdiff_t>(before), solids.end());
}

void Ground::TouchesThings(const Body& body, std::vector<Touch>& touches) const {
  const Vec3 low = body.around.centre - Wide(body.around.radius), high = body.around.centre + Wide(body.around.radius);
  if (!std::isfinite(Dot(low, low)) || !std::isfinite(Dot(high, high))) return;
  ForSolids(low, high, false, [&](const Standing& solid, const SolidShape& shape) {
    if (!solid.from.passes) TouchesSolid(body, nullptr, solid, shape, touches);
  });
}

void Ground::PassesThings(const Body& body, std::vector<Touch>& touches) const {
  const Vec3 low = body.around.centre - Wide(body.around.radius), high = body.around.centre + Wide(body.around.radius);
  if (!std::isfinite(Dot(low, low)) || !std::isfinite(Dot(high, high))) return;
  ForSolids(low, high, false, [&](const Standing& solid, const SolidShape& shape) {
    if (solid.from.passes) TouchesSolid(body, nullptr, solid, shape, touches);
  });
}

bool Ground::TouchesOne(u32 index, const Body& body, Touch& touch) const {
  if (index >= solids_.size() || !solids_[index].there) return false;
  const Standing& solid = solids_[index];
  const Vec3 low = body.around.centre - Wide(body.around.radius), high = body.around.centre + Wide(body.around.radius);
  if (!std::isfinite(Dot(low, low)) || !std::isfinite(Dot(high, high)) || Apart(low, high, solid.low, solid.high)) return false;
  std::vector<Touch> touches;
  TouchesSolid(body, nullptr, solid, shapes_[solid.from.shape], touches);
  if (touches.empty()) return false;
  touch = *std::max_element(touches.begin(), touches.end(), [](const Touch& a, const Touch& b) { return a.depth < b.depth; });
  return true;
}

void Ground::TouchesSolid(const Body& body, const Vec3* floor, const Standing& solid, const SolidShape& shape, std::vector<Touch>& touches) const {
  const float size = solid.from.size;
  std::array<Ball, 16> few;
  std::vector<Ball> many;  // for things that roll: riders have few
  const size_t count = body.balls.size();
  if (count > few.size()) many.resize(count);
  const std::span<Ball> balls = count > few.size() ? std::span(many) : std::span(few);
  for (size_t i = 0; i < count; ++i) balls[i] = {Into(solid.place, size, body.balls[i].centre), body.balls[i].radius / size};
  const Body inside{{Into(solid.place, size, body.around.centre), body.around.radius / size}, {balls.data(), count}, body.rider, body.deep};
  const Vec3 up = floor ? Vec3{Dot(*floor, solid.place.x), Dot(*floor, solid.place.y), Dot(*floor, solid.place.z)} : Vec3{};
  Touch touch;
  const auto add = [&] {
    touch.place = solid.place.Point(touch.place * size);
    touch.normal = solid.place.Direction(touch.normal);
    touch.depth *= size;
    touch.patch = solid.ground;
    touch.solid = static_cast<i32>(&solid - solids_.data());
    touch.bounce = solid.from.bounce;
    if (solid.from.motion >= 0) touch.velocity = VelocityAt(solid, touch.place);
    touches.push_back(touch);
  };
  if (!shape.balls.empty()) {
    if (!BallMeetsBalls(inside.around, shape.balls, touch)) return;
    for (const Ball& ball : inside.balls) {
      if (!BallMeetsBalls(ball, shape.balls, touch)) continue;
      add();
      return;
    }
    return;
  }
  if (shape.faces.empty()) {
    if (BallMeetsBox(inside.around, shape.low, shape.high, touch)) add();
    return;
  }
  const Vec3 low = inside.around.centre - Wide(inside.around.radius), high = inside.around.centre + Wide(inside.around.radius);
  const bool frontOnly = shape.frontOnly && body.rider && !floor;  // what is ridden on holds from below as well
  for (const auto& face : shape.faces) {
    Triangle t{shape.points[face[0]], shape.points[face[1]], shape.points[face[2]], {}};
    if (Apart(low, high, Least(Least(t.a, t.b), t.c), Most(Most(t.a, t.b), t.c))) continue;
    t.normal = Normalised(Cross(t.b - t.a, t.c - t.a));
    if (t.normal == Vec3{} || (floor && Dot(t.normal, up) > kFloor)) continue;
    if (BodyMeetsTriangle(inside, t, shape.bothSides, frontOnly, touch)) add();
  }
}

// Of the place on it that is here now.
Vec3 Ground::VelocityAt(const Standing& solid, Vec3 place) const {
  if (solid.from.motion < 0) return {};
  return (solid.next.Point(Into(solid.place, 1.0f, place)) - place) * (1.0f / solid.step);
}

void Ground::HitsSolid(Vec3 start, Vec3 end, const Standing& solid, const SolidShape& shape, std::vector<GroundHit>& hits) const {
  const Vec3 from = Into(solid.place, solid.from.size, start), to = Into(solid.place, solid.from.size, end), along = to - from;
  const Vec3 low = Least(from, to), high = Most(from, to);
  for (const auto& face : shape.faces) {
    const Vec3 a = shape.points[face[0]], b = shape.points[face[1]], c = shape.points[face[2]];
    if (Apart(low, high, Least(Least(a, b), c), Most(Most(a, b), c))) continue;
    GroundHit hit{.patch = solid.ground};
    if (!MeetsTriangle(from, along, a, b, c, hit)) continue;
    if (shape.bothSides && Dot(along, hit.normal) < 0.0f) hit.normal = hit.normal * -1.0f;
    hit.place = solid.place.Point(hit.place * solid.from.size);
    hit.normal = solid.place.Direction(hit.normal);
    hit.velocity = VelocityAt(solid, hit.place);
    hit.solid = static_cast<i32>(&solid - solids_.data());
    hits.push_back(hit);
  }
}

void Ground::Hits(Vec3 start, Vec3 end, std::vector<GroundHit>& hits) const {
  const Vec3 along = end - start, low = Least(start, end), high = Most(start, end);
  if (!std::isfinite(Dot(along, along)) || !std::isfinite(Dot(start, start))) return;
  const auto apart = [&](Vec3 a, Vec3 b) {
    return a.x > high.x || b.x < low.x || a.y > high.y || b.y < low.y || a.z > high.z || b.z < low.z;
  };
  const i32 x0 = Square(low.x), y0 = Square(low.y);
  for (i32 x = x0; x <= Square(high.x); ++x) {
    for (i32 y = y0; y <= Square(high.y); ++y) {
      const auto found = squares_.find(SquareKey(x, y));
      if (found == squares_.end()) continue;
      for (const u32 index : found->second) {
        const Box& box = boxes_[index];
        if (apart(box.low, box.high)) continue;
        // A patch over several squares counts in the first one it shares with the line.
        if (x != std::max(x0, Square(box.low.x)) || y != std::max(y0, Square(box.low.y))) continue;
        const Cell& cell = patches_[index];
        GroundHit hit{.patch = index};
        bool met = false;
        for (u32 i = 0; i + 1 < kPoints && !met; ++i) {
          if (apart(cell.rows[i].low, cell.rows[i].high)) continue;
          for (u32 j = 0; j + 1 < kPoints && !met; ++j) {
            const Vec3* p = &cell.points[i * kPoints + j];
            const Vec3 p00 = p[0], p01 = p[1], p10 = p[kPoints], p11 = p[kPoints + 1];
            if (apart(Least(Least(p00, p01), Least(p10, p11)), Most(Most(p00, p01), Most(p10, p11)))) continue;
            met = MeetsTriangle(start, along, p11, p10, p01, hit) || MeetsTriangle(start, along, p01, p10, p00, hit);
            if (met) {
              constexpr float kCell = 1.0f / (kPoints - 1);
              hit.u = (static_cast<float>(i) + 0.5f) * kCell;
              hit.v = (static_cast<float>(j) + 0.5f) * kCell;
              Refine(cell.from.c, start, along, (static_cast<float>(i) + 0.5f) * kCell, (static_cast<float>(j) + 0.5f) * kCell, hit);
            }
          }
        }
        if (met) hits.push_back(hit);
      }
    }
  }
  ForSolids(low, high, true, [&](const Standing& solid, const SolidShape& shape) { HitsSolid(start, end, solid, shape, hits); });
}

void Ground::HitsThings(Vec3 start, Vec3 end, std::vector<GroundHit>& hits) const {
  const Vec3 low = Least(start, end), high = Most(start, end);
  if (!std::isfinite(Dot(low, low)) || !std::isfinite(Dot(high, high))) return;
  ForSolids(low, high, false, [&](const Standing& solid, const SolidShape& shape) {
    if (!solid.from.passes) HitsSolid(start, end, solid, shape, hits);
  });
}

bool Ground::Nearest(Vec3 start, Vec3 end, float wanted, GroundHit& hit) const {
  std::vector<GroundHit> hits;
  Hits(start, end, hits);
  if (hits.empty()) return false;
  // Two as near as each other: always the same one, whatever order they were found in.
  hit = *std::min_element(hits.begin(), hits.end(), [&](const GroundHit& a, const GroundHit& b) {
    const float da = std::abs(a.along - wanted), db = std::abs(b.along - wanted);
    return da != db ? da < db : a.patch < b.patch;
  });
  return true;
}

// The decomp's intersect::staticSplineSegmentIntersect: the nearest of four chords, then ever less of the curve around it.
bool Ground::NearestRail(Vec3 place, float within, RailHit& hit, std::span<const u8> without) const {
  const Vec3 low = place - Wide(within), high = place + Wide(within);
  if (!std::isfinite(Dot(low, low)) || !std::isfinite(Dot(high, high))) return false;
  const i32 x0 = Square(low.x), y0 = Square(low.y);
  float best = 0.0f;
  bool found = false;
  for (i32 x = x0; x <= Square(high.x); ++x) {
    for (i32 y = y0; y <= Square(high.y); ++y) {
      const auto square = railSquares_.find(SquareKey(x, y));
      if (square == railSquares_.end()) continue;
      for (const u32 index : square->second) {
        const RailPiece& piece = railPieces_[index];
        if (Apart(low, high, piece.low, piece.high) || !rails_[piece.rail].on || (piece.rail < without.size() && without[piece.rail] != 0)) continue;
        if (x != std::max(x0, Square(piece.low.x)) || y != std::max(y0, Square(piece.low.y))) continue;
        const auto away = [&](float u) { return Length(place - OnCurve(piece.c, u)); };
        Vec3 last = piece.c[3];
        float nearest = Length(place - last);
        int chord = 0;
        for (int i = 1; i < 5; ++i) {
          const Vec3 next = OnCurve(piece.c, static_cast<float>(i) * 0.25f), along = next - last;
          const float length = Dot(along, along), at = length > 0.0f ? std::clamp(Dot(place - last, along) / length, 0.0f, 1.0f) : 0.0f;
          if (const float far = Length(place - (last + along * at)); far < nearest) nearest = far, chord = i;
          last = next;
        }
        constexpr float kGolden = 0.618034f;
        float from = chord < 3 ? 0.0f : 0.25f, to = chord < 2 ? 0.75f : 1.0f;
        float a = from + (to - from) * (1.0f - kGolden), b = from + (to - from) * kGolden, awayA = away(a), awayB = away(b);
        for (int i = 0; i < 24 && to - from > 0.0005f; ++i) {
          if (awayB < awayA) {
            from = a, a = b, awayA = awayB;
            b = a * kGolden + to * (1.0f - kGolden), awayB = away(b);
          } else {
            to = b, b = a, awayB = awayA;
            a = b * kGolden + from * (1.0f - kGolden), awayA = away(a);
          }
        }
        const float u = awayB < awayA ? b : a, far = std::min(awayA, awayB);
        if (found && far >= best) continue;
        const Vec3 direction = Normalised((piece.c[0] * (3.0f * u) + piece.c[1] * 2.0f) * u + piece.c[2]);
        if (direction == Vec3{}) continue;
        found = true;
        best = far;
        hit = {OnCurve(piece.c, u), direction, piece.rail};
      }
    }
  }
  return found;
}

namespace {

// A value from a patch's four by four spots, of which `at` gives one.
template <class At>
auto FromSpots(const GroundHit& hit, At at) {
  const float u = std::clamp(hit.u * 4.0f - 0.5f, 0.0f, 3.0f), v = std::clamp(hit.v * 4.0f - 0.5f, 0.0f, 3.0f);
  const size_t i = std::min(static_cast<size_t>(u), size_t{2}), j = std::min(static_cast<size_t>(v), size_t{2});
  const float a = u - static_cast<float>(i), b = v - static_cast<float>(j);
  const auto spot = [&](size_t x, size_t y) { return at(y * 4 + x); };
  return (spot(i, j) * (1.0f - a) + spot(i + 1, j) * a) * (1.0f - b) + (spot(i, j + 1) * (1.0f - a) + spot(i + 1, j + 1) * a) * b;
}

}  // namespace

float Ground::Sun(Vec3 place) const {
  GroundHit hit;
  if (!Nearest(place + Vec3{0, 0, 1.0f}, place - Vec3{0, 0, 60.0f}, 0.0f, hit)) return 1.0f;
  const std::array<u8, 16>& sun = Patch(hit.patch).sun;
  return FromSpots(hit, [&](size_t spot) { return static_cast<float>(sun[spot]) / 255.0f; });
}

Vec3 Ground::Onto(Vec3 place, float reach) const {
  GroundHit hit;
  const Vec3 up{0.0f, 0.0f, reach};
  return Nearest(place + up, place - up, 0.5f, hit) ? hit.place : place;
}

std::optional<float> Ground::Covers(const Placement& board) const {
  constexpr float kHalf = 0.8f, kHalfWide = 0.15f, kReach = 0.6f;  // m
  std::optional<float> deepest;
  const Vec3 up{0.0f, 0.0f, kReach}, front = Normalised(board.y), right = Normalised(board.x);
  for (const float along : {-1.0f, -0.5f, 0.0f, 0.5f, 1.0f}) {
    for (const float aside : {-1.0f, 1.0f}) {
      const Vec3 place = board.offset + front * (along * kHalf) + right * (aside * kHalfWide);
      GroundHit hit;
      if (Nearest(place + up, place - up, 0.5f, hit)) deepest = std::max(deepest.value_or(-kReach), hit.place.z - place.z);
    }
  }
  return deepest;
}

bool Ground::Under(Vec3 place, GroundKind& kind, Vec3& colour) const {
  GroundHit hit;
  if (!Nearest(place + Vec3{0, 0, 1.0f}, place - Vec3{0, 0, 60.0f}, 0.0f, hit)) return false;
  const GroundPatch& patch = Patch(hit.patch);
  kind = patch.kind;
  colour = FromSpots(hit, [&](size_t spot) {
    const std::array<u8, 3>& c = patch.colour[spot];
    return Vec3{static_cast<float>(c[0]), static_cast<float>(c[1]), static_cast<float>(c[2])} * (1.0f / 255.0f);
  });
  return true;
}

}  // namespace ssx::online
