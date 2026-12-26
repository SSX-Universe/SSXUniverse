// What is inside SSX Tricky's riding in SSX Online: apart, as the game's own types there find each other by their folders.
#include "race_stage.h"
#include "thrown.h"
#include "input/padcache.h"
#include "render/particleemitter.h"
#include "test_framework.h"

#include <array>
#include <cmath>
#include <limits>
#include <utility>

using namespace ssx;
using namespace ssx::online;
namespace ride = ssx::online::tricky::ride;

SSX_TEST(TrickyRidersThrowUpWhatTheGameDraws) {
  ride::cGraphicsMan graphics;
  ride::tThrown thrown;
  CHECK(tricky::SprayOf(thrown) == nullptr);
  // A burst of sparks, set off one after another: they have come as far as they fly in the time.
  ride::tParticleEmitter sparks{};
  sparks.init(8, 1, 0.4f, 0.0f, ride::t4Vector(0, 0, 0, 0), 1.0f);
  sparks.stopMotion();
  sparks.setPlane(ride::t4Vector(100, 200, 300, 1), ride::t4Vector(0, 0, 0, 0), ride::t4Vector(0, 0, 0, 0));
  sparks.setVelocity(ride::t4Vector(600, 0, 0, 0), ride::t4Vector(0, 0, 0, 0), ride::t4Vector(0, 0, 0, 0), ride::t4Vector(0, 0, 0, 0));
  sparks.setSize(10.0f, 10.0f);
  sparks.setLife(1.0f, 1.0f);
  sparks.setColour(ride::t4Vector(128, 64, 0, 128), ride::t4Vector(0, 0, 0, 0), ride::t4Vector(0, 0, 0, 0), ride::t4Vector(0, 0, 0, 0), 1.0f);
  sparks.setTime(0.5f);
  graphics.RenderParticleEmitter(sparks);  // to nowhere
  graphics.drawTo(&thrown);
  graphics.SetTexture(ride::FXTEX_PART, 0);
  graphics.SetBlendMode(ride::GM_BLEND_ADD);
  graphics.RenderParticleEmitter(sparks);
  auto spray = tricky::SprayOf(thrown);
  CHECK(spray != nullptr && spray->puffs.size() == 8);
  if (!spray) return;
  for (const RiderSpray::Puff& p : spray->puffs) {
    CHECK(p.picture == ride::FXTEX_PART && p.blend == SpriteBlend::Add);
    CHECK(p.place.x > 1.0f && p.place.x < 4.1f && std::abs(p.place.y - 2.0f) < 1e-3f && std::abs(p.place.z - 3.0f) < 1e-3f);
    CHECK(p.moved.x > 0.0f && p.moved.x < 0.11f);
    CHECK(std::abs(p.radius - 0.1f) < 1e-3f);
  }
  // A trail: the shaded side is black over the snow, under everybody; what isn't a number ends it.
  thrown = {};
  std::array<ride::tBxVertex, 12> strip;
  for (size_t i = 0; i < strip.size(); ++i) {
    strip[i].Position = ride::t4Vector(static_cast<float>(i / 2) * 100.0f, i % 2 ? 50.0f : -50.0f, 0.0f, 1.0f);
    strip[i].R = strip[i].G = strip[i].B = 128, strip[i].A = 64;
  }
  graphics.SetTexture(ride::FXTEX_TRAL, 0);
  graphics.SetDrawLayer(ride::DRAW_LAYER_TERRAIN);
  graphics.SetTextureClamp(ride::GM_CLAMP_EDGE, 0);
  graphics.SetBlendMode(ride::GM_BLEND_DARKEN);
  graphics.DrawMenuStrip(12, strip.data(), 0);
  graphics.SetBlendMode(ride::GM_BLEND_BRIGHTEN);
  strip[4].Position = ride::t4Vector(std::numeric_limits<float>::quiet_NaN(), 0, 0, 1);
  graphics.DrawMenuStrip(12, strip.data(), 0);
  spray = tricky::SprayOf(thrown);
  CHECK(spray != nullptr && spray->ribbons.size() == 3);
  if (!spray || spray->ribbons.size() != 3) return;
  CHECK(spray->ribbons[0].count == 12 && spray->ribbons[0].onGround && !spray->ribbons[0].repeats && spray->ribbons[0].blend == SpriteBlend::Alpha);
  CHECK((spray->edges[0].colour == std::array<float, 4>{0, 0, 0, 0.5f}) && spray->edges[2].place == Vec3({1.0f, -0.5f, 0.0f}));
  CHECK(spray->ribbons[1].count == 4 && spray->ribbons[2].count == 6 && spray->ribbons[1].blend == SpriteBlend::Brighten);
  CHECK(spray->ribbons[2].first + spray->ribbons[2].count == spray->edges.size());
}

// SSX 3 measures its courses on the level: a jump marked 40 m along has to stay there on a steep one.
SSX_TEST(TrickyRidesByTheCoursesOwnMeasure) {
  const RouteLine steep{.points = {{0, 0, 0}, {30, 0, -40}, {60, 0, -80}}, .along = {0, 30, 60}};
  const std::vector<tricky::RouteStep> steps = tricky::StepsOf(steep);
  CHECK_EQ(steps.size(), 2u);
  float along = 0.0f;
  Vec3 at = steep.points[0];
  for (size_t i = 0; i < steps.size(); ++i) {
    along += steps[i].length;
    at = at + steps[i].way * steps[i].length;
    CHECK(std::abs(along - steep.along[i + 1]) < 1e-3f);
    CHECK(Length(at - steep.points[i + 1]) < 1e-3f);
  }
  // Two points in one place are no reason to divide by nothing.
  const std::vector<tricky::RouteStep> none = tricky::StepsOf({.points = {{1, 2, 3}, {1, 2, 3}}, .along = {5, 5}});
  CHECK(none.size() == 1 && none[0].length > 0.0f && std::isfinite(none[0].way.x));
}

SSX_TEST(TrickyGetsTheButtonsThatAreHeld) {
  using enum PadButton;
  const std::pair<PadButton, int> all[] = {{South, ride::PAD_X}, {East, ride::PAD_CIRCLE}, {West, ride::PAD_SQUARE}, {North, ride::PAD_TRIANGLE},
                                           {LeftShoulder, ride::PAD_LSHIFT}, {RightShoulder, ride::PAD_RSHIFT}, {Up, ride::PAD_DPAD_UP}, {Down, ride::PAD_DPAD_DOWN},
                                           {Left, ride::PAD_DPAD_LEFT}, {Right, ride::PAD_DPAD_RIGHT}, {Back, ride::PAD_SELECT}, {LeftStick, ride::PAD_LJOY}, {RightStick, ride::PAD_RJOY}};
  CHECK(tricky::PadButtons({}) == 0);
  RideInput together;
  int sum = 0;
  for (const auto& [button, theirs] : all) {
    RideInput one;
    one.Press(button), together.Press(button);
    CHECK(tricky::PadButtons(one) == theirs);
    sum |= theirs;
  }
  CHECK(tricky::PadButtons(together) == sum);
  RideInput pulled;
  pulled.leftTrigger = 1.0f;
  CHECK(tricky::PadButtons(pulled) == ride::PAD_LSHIFT2);
}
