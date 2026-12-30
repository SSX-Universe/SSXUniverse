#include "thrown.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ssx::online::tricky {
namespace {

constexpr float kMetres = 0.01f;

Vec3 Metres(const ride::t4Vector& v) { return Vec3{v.Vector.X, v.Vector.Y, v.Vector.Z} * kMetres; }
bool Finite(Vec3 v) { return std::isfinite(v.x + v.y + v.z); }

}  // namespace

std::shared_ptr<const RiderSpray> SprayOf(const ride::tThrown& thrown) {
  if (thrown.Puffs.empty() && thrown.Ribbons.empty()) return nullptr;
  const auto blend = [](ride::eGMBlendMode mode) {
    switch (mode) {
      case ride::GM_BLEND_ADD: return SpriteBlend::Add;
      case ride::GM_BLEND_SUBTRACT: return SpriteBlend::Subtract;
      case ride::GM_BLEND_BRIGHTEN: return SpriteBlend::Brighten;
      default: return SpriteBlend::Alpha;
    }
  };
  auto spray = std::make_shared<RiderSpray>();
  spray->puffs.reserve(thrown.Puffs.size());
  spray->edges.reserve(thrown.Edges.size());
  spray->ribbons.reserve(thrown.Ribbons.size());
  for (const auto& p : thrown.Puffs) {
    const Vec3 place = Metres(p.Position), moved = Metres(p.Moved);
    if (!Finite(place) || !Finite(moved) || !std::isfinite(p.Tall + p.Size + p.Colour[0] + p.Colour[1] + p.Colour[2] + p.Colour[3])) continue;
    const bool dark = p.Blend == ride::GM_BLEND_DARKEN;
    spray->puffs.push_back({.picture = p.Texture, .place = place, .moved = moved, .radius = std::abs(p.Size) * kMetres,
                            .colour = dark ? std::array<float, 4>{0, 0, 0, p.Colour[3]} : std::array<float, 4>{p.Colour[0], p.Colour[1], p.Colour[2], p.Colour[3]}, .blend = blend(p.Blend),
                            .uvFrom = {p.Corner0.Vector.X, p.Corner1.Vector.Y}, .uvTo = {p.Corner1.Vector.X, p.Corner0.Vector.Y}, .tall = std::abs(p.Tall), .viewer = p.Viewer});
  }
  constexpr float kNearer = 0.1f;  // m: cBoardTrailRing::renderSide
  for (const auto& r : thrown.Ribbons) {
    const bool dark = r.Blend == ride::GM_BLEND_DARKEN;
    const auto start = [&] { spray->ribbons.push_back({.picture = r.Texture, .first = static_cast<u32>(spray->edges.size()), .blend = blend(r.Blend), .repeats = r.Repeats, .onGround = r.OnGround, .nearer = r.OnGround ? kNearer : 0.0f, .viewer = r.Viewer}); };
    start();
    for (int i = r.First; i + 1 < r.First + r.Count; i += 2) {
      std::array<RiderSpray::Edge, 2> both;
      bool real = true;
      for (size_t side = 0; side < 2; ++side) {
        const ride::tBxVertex& v = thrown.Edges[static_cast<size_t>(i) + side];
        const auto part = [&](unsigned c) { return dark ? 0.0f : static_cast<float>(std::min(c, 255u)) / 128.0f; };
        both[side] = {Metres(v.Position), Metres(v.Moved), {v.U, v.V}, {part(v.R), part(v.G), part(v.B), static_cast<int>(v.A) > 0 ? static_cast<float>(std::min(v.A, 255u)) / 128.0f : 0.0f}};
        real = real && Finite(both[side].place) && Finite(both[side].moved) && std::isfinite(v.U + v.V);
      }
      if (real) spray->edges.push_back(both[0]), spray->edges.push_back(both[1]), spray->ribbons.back().count += 2;
      else if (spray->ribbons.back().count > 0) start();
    }
  }
  return spray;
}

}  // namespace ssx::online::tricky
