#include "solids.h"

#include <algorithm>
#include <cmath>

namespace ssx::online::ssx3 {
namespace {

using online::Vec3;

constexpr float kMetres = 0.01f;
constexpr u32 kTriangles = 1, kBalls = 3;
constexpr u32 kMaxMeshes = 256, kMaxDepth = 5;  // the game has room for trees of 4
constexpr size_t kMaxBalls = 8192;

size_t ReadTriangles(const Bytes& d, size_t at, online::SolidShape& shape) {
  const u32 faces = d.U16(at), points = d.U16(at + 2);
  const size_t face = at + d.U32(at + 4), point = at + d.U32(at + 12), normal = at + d.U32(at + 16);
  if (!d.Has(face, size_t{faces} * 3) || !d.Has(point, size_t{points} * 16) || !d.Has(normal, size_t{faces} * 16)) return 0;
  for (u32 i = 0; i < points; ++i) shape.points.push_back(d.V3(point + size_t{i} * 16) * kMetres);
  for (u32 i = 0; i < faces; ++i) {
    std::array<u32, 3> f{d.U8(face + size_t{i} * 3), d.U8(face + size_t{i} * 3 + 1), d.U8(face + size_t{i} * 3 + 2)};
    if (f[0] >= points || f[1] >= points || f[2] >= points) continue;
    const Vec3 a = shape.points[f[0]], out = Cross(shape.points[f[1]] - a, shape.points[f[2]] - a);
    if (online::Dot(out, d.V3(normal + size_t{i} * 16)) < 0.0f) std::swap(f[1], f[2]);
    shape.faces.push_back(f);
  }
  return normal + size_t{faces} * 16;
}

// A tree of balls, each split into up to eight smaller ones: only the smallest are kept.
size_t ReadBalls(const Bytes& d, size_t at, online::SolidShape& shape) {
  const u32 packedSize = d.U32(at), plainSize = d.U32(at + 4), depth = d.U32(at + 12);
  const bool packed = d.U32(at + 8) != 0;
  const size_t levels = at + 0x70, tree = levels + (size_t{depth} + 1) * 12, end = tree + packedSize + plainSize;
  if (depth > kMaxDepth || packedSize > d.Size() || plainSize > d.Size() || !d.Has(at, end - at)) return 0;
  std::vector<u8> bits;
  if (!packed) {
    const auto plain = d.From(tree).first(end - tree);
    bits.assign(plain.begin(), plain.end());
  } else {
    for (size_t from = tree; from < end && bits.size() < (size_t{1} << 18);) {  // runs, and stretches without any
      const i32 count = static_cast<i8>(d.U8(from++));
      if (count == 0) break;
      if (count < 0) {
        for (i32 i = 0; i < -count; ++i) bits.push_back(d.U8(from++));
      } else {
        bits.insert(bits.end(), static_cast<size_t>(count) + 1, d.U8(from++));
      }
    }
  }
  const auto split = [&](u32 level, Vec3 centre, size_t node, const auto& self) -> void {
    const u8 children = node < bits.size() ? bits[node] : u8{0};
    if (level >= depth || children == 0) {
      const float radius = d.F32(levels + size_t{level} * 12) * kMetres;
      if (shape.balls.size() < kMaxBalls && std::isfinite(radius)) shape.balls.push_back({centre * kMetres, radius});
      return;
    }
    const float aside = d.F32(levels + size_t{level + 1} * 12 + 4);
    const size_t apart = d.U32(levels + size_t{level} * 12 + 8);
    for (u32 i = 0; i < 8; ++i) {
      if (((children >> i) & 1) == 0) continue;
      const Vec3 to{(i & 4) != 0 ? aside : -aside, (i & 2) != 0 ? aside : -aside, (i & 1) != 0 ? aside : -aside};
      self(level + 1, centre + to, node + (size_t{i} + 1) * apart, self);
    }
  };
  split(0, d.V3(at + 0x10), 0, split);
  return end;
}

}  // namespace

std::vector<online::SolidShape> ReadSolidShapes(const Bytes& d, std::vector<size_t>* starts) {
  std::vector<online::SolidShape> shapes;
  const u32 kind = d.U16(0), count = d.U16(2);
  if ((kind != kTriangles && kind != kBalls) || count > kMaxMeshes) return shapes;
  size_t at = d.U32(4);
  for (u32 i = 0; i < count; ++i) {
    online::SolidShape shape;
    const size_t start = at;
    at = kind == kTriangles ? ReadTriangles(d, at, shape) : ReadBalls(d, at, shape);
    if (at == 0) break;
    shapes.push_back(std::move(shape));
    if (starts) starts->push_back(start);
  }
  return shapes;
}

}  // namespace ssx::online::ssx3
