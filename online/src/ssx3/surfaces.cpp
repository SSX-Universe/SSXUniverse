#include "surfaces.h"

// The numbers of SSX 3's surfaces, from the decomp: util/surfprop.cpp (cSurfPropCache::init), confman/cmsurface.h and
// animation/cfmsavcurves.cpp.
namespace ssx::online::ssx3 {
namespace {

using online::GroundKind;

std::array<Surface, static_cast<size_t>(GroundKind::Count)> MakeSurfaces() {
  std::array<Surface, static_cast<size_t>(GroundKind::Count)> all{};
  const auto at = [&](GroundKind k) -> Surface& { return all[static_cast<size_t>(k)]; };
  const Surface firm{.gravity = 1300.8503f, .dig = 1.0001531f, .maxLean = 55.091454f, .airHeight = 2.742038f, .depth1 = 0.5f,
                     .depth3 = 2.504172f, .damping = 5.005757f, .autoSpeed = 51.85011f, .autoBoost = 2.0011878f,
                     .friction = {{{{0.0f, 0.0f}, {67.0f, 0.14641f}, {101.0f, 0.413075f}, {120.0f, 0.900004f}}}}};
  for (const GroundKind k : {GroundKind::PackedSnow, GroundKind::LooseSnow, GroundKind::Water, GroundKind::Slush, GroundKind::Gravel,
                             GroundKind::Wood, GroundKind::Metal, GroundKind::Sand}) {
    at(k) = firm;
  }
  Surface& packed = at(GroundKind::PackedSnow);
  packed.dig = 3.499604f;
  packed.maxLean = 45.002556f;
  packed.autoSpeed = 51.00103f;
  packed.friction = {{{{0.0f, 0.0f}, {30.0f, 0.05f}, {80.0f, 0.116666f}, {120.0f, 0.133333f}}}};
  at(GroundKind::LooseSnow).dig = 1.9999965f;
  at(GroundKind::LooseSnow).maxLean = 50.001099f;
  at(GroundKind::Powder) = {.gravity = 1151.3116f, .topSpeed = -1.0f, .dig = 4.4999876f, .maxLean = 39.997746f, .airHeight = 30.034382f,
                            .depth1 = 20.045794f, .depth3 = 50.003433f, .damping = 2.2999163f, .autoSpeed = 40.49707f,
                            .autoBoost = 0.50000638f, .landingHardness = 0.64289057f, .landingSink = 1474.5828f,
                            .friction = {{{{0.0f, 0.012039f}, {28.0f, 0.133334f}, {83.0f, 0.266667f}, {120.0f, 0.316667f}}}}};
  at(GroundKind::DeepPowder) = {.gravity = 999.13531f, .topSpeed = -1.0f, .dig = 3.5005493f, .maxLean = 45.000061f, .airHeight = 40.075283f,
                                .depth1 = 29.574396f, .depth3 = 59.989635f, .damping = 2.3043401f, .autoSpeed = 29.996546f,
                                .autoBoost = 0.50002646f, .landingHardness = 0.50487947f, .landingSink = 1445.3982f,
                                .friction = {{{{0.0f, 0.011993f}, {25.0f, 0.133337f}, {81.0f, 0.266671f}, {120.0f, 0.350004f}}}}};
  at(GroundKind::Ice) = {.gravity = 1350.9349f, .topSpeed = 1.0f, .dig = 1.5003844f, .maxLean = 29.99914f, .airHeight = 2.0092037f,
                         .depth1 = 0.5f, .depth3 = 2.1867816f, .damping = 4.0524116f, .autoSpeed = 64.023888f, .autoBoost = 3.0004663f,
                         .turnRate = 36.627041f,
                         .friction = {{{{0.0f, 0.00385f}, {18.0f, 0.070517f}, {82.0f, 0.070517f}, {120.0f, 0.070517f}}}}};
  at(GroundKind::Glass) = at(GroundKind::Ice);
  at(GroundKind::Rock) = {.gravity = 1299.373f, .dig = 0.11499996f, .maxLean = 14.925896f, .airHeight = 2.0565615f, .depth1 = 0.5f,
                          .depth3 = 1.5185759f, .damping = 30.0f, .autoSpeed = 60.039776f, .autoBoost = 0.50234312f,
                          .friction = {{{{0.0f, 0.0566666f}, {50.0f, 0.0566666f}, {80.6f, 0.123333f}, {120.0f, 0.123333f}}}}};
  at(GroundKind::OffTrack) = {.gravity = 997.97992f, .topSpeed = -1.0f, .dig = 3.1581662f, .maxLean = 52.506832f, .airHeight = 18.860273f,
                              .depth1 = 29.275131f, .depth3 = 59.772362f, .damping = 2.974611f, .autoSpeed = 36.164536f, .autoBoost = 0.012f,
                              .friction = {{{{0.0f, 0.017f}, {67.0f, 0.256667f}, {97.0f, 0.756667f}, {120.0f, 1.67f}}}}};
  return all;
}

}  // namespace

float Graph::At(float x) const {
  if (x <= points[0][0]) return points[0][1];
  for (size_t i = 1; i < points.size(); ++i) {
    if (x <= points[i][0]) {
      return points[i - 1][1] + (points[i][1] - points[i - 1][1]) * (x - points[i - 1][0]) / (points[i][0] - points[i - 1][0]);
    }
  }
  return points[3][1];
}

const Surface& SurfaceOf(GroundKind kind) {
  static const auto kSurfaces = MakeSurfaces();
  return kSurfaces[static_cast<size_t>(kind) < kSurfaces.size() ? static_cast<size_t>(kind) : 0];
}

}  // namespace ssx::online::ssx3
