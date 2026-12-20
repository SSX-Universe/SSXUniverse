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
}

}  // namespace

Ground::Ground(std::span<const GroundPatch> patches) {
  patches_.reserve(patches.size());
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
    for (i32 x = Square(cell.low.x); x <= Square(cell.high.x); ++x) {
      for (i32 y = Square(cell.low.y); y <= Square(cell.high.y); ++y) squares_[SquareKey(x, y)].push_back(index);
    }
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
        const Cell& cell = patches_[index];
        if (apart(cell.low, cell.high)) continue;
        // A patch over several squares counts in the first one it shares with the line.
        if (x != std::max(x0, Square(cell.low.x)) || y != std::max(y0, Square(cell.low.y))) continue;
        GroundHit hit{.patch = index};
        bool met = false;
        for (u32 i = 0; i + 1 < kPoints && !met; ++i) {
          for (u32 j = 0; j + 1 < kPoints && !met; ++j) {
            const Vec3* p = &cell.points[i * kPoints + j];
            const Vec3 p00 = p[0], p01 = p[1], p10 = p[kPoints], p11 = p[kPoints + 1];
            if (apart(Least(Least(p00, p01), Least(p10, p11)), Most(Most(p00, p01), Most(p10, p11)))) continue;
            met = MeetsTriangle(start, along, p11, p10, p01, hit) || MeetsTriangle(start, along, p01, p10, p00, hit);
            if (met) {
              constexpr float kCell = 1.0f / (kPoints - 1);
              Refine(cell.from.c, start, along, (static_cast<float>(i) + 0.5f) * kCell, (static_cast<float>(j) + 0.5f) * kCell, hit);
            }
          }
        }
        if (met) hits.push_back(hit);
      }
    }
  }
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

}  // namespace ssx::online
