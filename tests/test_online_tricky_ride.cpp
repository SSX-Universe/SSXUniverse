// What is inside SSX Tricky's riding in SSX Online: apart, as the game's own types there find each other by their folders.
#include "party_wire.h"
#include "race_stage.h"
#include "show.h"
#include "thrown.h"
#include "input/padcache.h"
#include "intersect/worldboarder.h"
#include "render/particleemitter.h"
#include "test_framework.h"

#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <random>
#include <utility>
#include <vector>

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

// A rider's body against what stands on a course, by Tricky's own tests: centimetres there, metres in the ground.
SSX_TEST(TrickyBodiesAreHeldByWhatTheyHit) {
  ride::cBoarderSphereTree tree;
  tree.init(1.0f);
  const auto stand = [&](float x, float y, float z) {
    tree.boundCen = ride::t4Vector(x, y, z, 1.0f);
    for (int i = 0; i < tree.Count; ++i) tree.Spheres[i].Center = tree.boundCen;
  };
  const Placement here;
  ride::t4Vector point, normal;
  float t = 0.0f;
  const auto hits = [&](const SolidShape& shape) { return ride::cWorldBoarder(&tree, false).IsSolidInt(shape, here, 1.0f, point, normal, t); };
  // A wall facing +x, which holds from its front, and from behind only where the course says so.
  SolidShape wall{.points = {{0, -5, -5}, {0, 5, -5}, {0, 0, 10}}, .faces = {{0, 1, 2}}, .low = {0, -5, -5}, .high = {0, 5, 10}};
  stand(10, 0, 0);
  CHECK(hits(wall) && normal.Vector.X > 0.99f && t > 0.0f);
  stand(200, 0, 0);
  CHECK(!hits(wall));
  wall.bothSides = true;
  stand(-10, 0, 0);
  CHECK(hits(wall) && normal.Vector.X < -0.99f && t > 0.0f);
  wall.bothSides = false;
  // Only just touching has no depth: no hit, and never a normal that is none.
  for (int i = 0; i < tree.Count; ++i) {
    stand(tree.Spheres[i].Radius, 0, 0);
    CHECK(!hits(wall) || (t > 0.0f && std::isfinite(normal.Vector.X)));
  }
  // A ball: away from its middle, however deep.
  const SolidShape ball{.balls = {{{0, 0, 0}, 1.0f}}, .low = {-1, -1, -1}, .high = {1, 1, 1}};
  stand(110, 0, 0);
  CHECK(hits(ball) && normal.Vector.X > 0.99f);
  const float shallow = t;
  stand(20, 0, 0);
  CHECK(hits(ball) && normal.Vector.X > 0.99f && t > shallow + 50.0f);
  // A box, from inside near its side.
  const SolidShape box{.low = {-1, -1, -1}, .high = {1, 1, 1}};
  stand(90, 0, 0);
  CHECK(hits(box) && normal.Vector.X > 0.99f && t > 0.0f);
  stand(400, 0, 0);
  CHECK(!hits(box) && !hits(ball));
}

// What a ride tells its sounds, made up, for TrickySoundsTakeNoHarmFromFiles (test_online_tricky.cpp).
std::shared_ptr<const RideDetails> SomeTrickyShow(std::mt19937& random, int step) {
  auto show = std::make_shared<tricky::RideShow>();
  if (step >= 200 && step % 3 == 0) {
    show->tricks.resize(1);
    for (int i = 0; i < 4; ++i) {
      show->heard.push_back({static_cast<ride::eHeard>((step / 3 + i * 17) % (ride::kHeard_Num + 1)), static_cast<int>(random() % 8) - 1, static_cast<float>(random() % 200),
                             static_cast<int>(random() % 12) - 1, static_cast<int>(random() % 7) - 1, static_cast<int>(random() % 3) - 1});
    }
  }
  show->sounding.motion = static_cast<int>(random() % 4), show->surface = static_cast<int>(random() % 20) - 1;
  show->sounding.rider = static_cast<int>(random() % 12), show->sounding.pissedAt = 90, show->sounding.airTotal = 3.0f;
  return show;
}

SSX_TEST(TrickyRidersAreToldOfElsewhere) {
  using namespace tricky;
  WordSender sender;
  WordReceiver receiver;
  RiderState state;
  RiderWord word{.motion = 5, .finished = true, .punches = true, .trickBoost = true, .spins = true, .boosts = 2, .brakes = -1, .surface = 3, .wipeoutSurface = 4, .slip = 1.0f, .dig = -300.0f, .lean = 0.5f, .landSpeed = 900.0f, .sinceTouch = 1.0f};
  word.display.boost = 0.5f, word.display.fakie = true, word.display.ubers = 2, word.display.trick = "BS 540 Indy";
  word.display.events[3] = {.type = ride::kHFX_TrickName, .value = -1200, .base = 600, .lasts = 2.0f, .since = 0.5f};
  sender.Step(word, state);
  CHECK(state.heard.size() <= RiderState::kMostHeard && state.display.size() <= RiderState::kMostDisplay);
  (void)receiver.Step(state, 1.0f / 60.0f);
  // One step is lost, and what was heard in it comes with the next. What isn't for others stays here.
  word.calls = {{ride::kHeard_Land, 7, 0.5f}, {ride::kHeard_Checkpoint, 0, 0.0f}};
  sender.Step(word, state);
  word.calls = {{ride::kHeard_Wall, -1, 0.0f}};
  sender.Step(word, state);
  RiderWord got = receiver.Step(state, 1.0f / 60.0f);
  CHECK(got.motion == 5 && got.finished && got.punches && !got.waits && got.surface == 3 && got.wipeoutSurface == 4);
  CHECK(std::abs(got.slip - 1.0f) < 0.001f && std::abs(got.dig + 300.0f) < 1.0f && std::abs(got.lean - 0.5f) < 0.001f && std::abs(got.landSpeed - 900.0f) < 1.0f);
  CHECK(got.trickBoost && got.spins && got.boosts == 2 && got.brakes == -1);
  CHECK((got.calls == std::vector<RiderWord::Call>{{ride::kHeard_Land, 7, 0.5f}, {ride::kHeard_Wall, -1, 0.0f}}));
  CHECK(got.shows && std::abs(got.display.boost - 0.5f) < 0.01f && got.display.fakie && got.display.ubers == 2 && got.display.trick == word.display.trick);
  CHECK(got.display.events[3].type == ride::kHFX_TrickName && got.display.events[3].value == -1200 && got.display.events[3].base == 600);
  CHECK(receiver.Step(state, 1.0f / 60.0f).calls.empty());  // the same again
  for (int i = 0; i < 100; ++i) got = receiver.Step(state, 1.0f / 60.0f);
  CHECK(got.display.events[3].type == ride::kHFX_None);  // over by itself

  // The most there can be of it still fits.
  word.display.trick.assign(200, 'x');
  for (auto& e : word.display.events) e = {.type = ride::kHFX_TrickGoal, .value = 1 << 26, .base = 1, .lasts = 90.0f, .since = 1.0f};
  word.calls.assign(300, {ride::kHeard_Land, 1, 1.0f});
  sender.Step(word, state);
  CHECK(state.heard.size() <= RiderState::kMostHeard && state.display.size() <= RiderState::kMostDisplay);
  got = receiver.Step(state, 0.0f);
  CHECK(!got.calls.empty() && got.display.events[11].type == ride::kHFX_TrickGoal && got.display.trick.size() < 112);

  const std::vector<u8> punch = PackPunch({400.0f, {0, 1, 0}});
  CHECK(ReadPunch(punch) && ReadPunch(punch)->impulse == 400.0f && ReadPunch(punch)->way.y == 1.0f);
  CHECK(!ReadPunch(PackPunch({std::nanf(""), {0, 1, 0}})) && !ReadPunch(PackPunch({-5.0f, {0, 1, 0}})) && !ReadPunch(PackPunch({5.0f, {}})) && ReadPunch(PackPunch({1e30f, {1, 0, 0}}))->impulse < 5000.0f);
  CHECK(!ReadPunch({}));

  // Anything at all may come from elsewhere.
  std::mt19937 random(5);
  const RiderState good = state;
  for (int i = 0; i < 20000; ++i) {
    state = good;
    state.doing = random();
    for (std::vector<u8>* of : {&state.heard, &state.display}) {
      for (int k = static_cast<int>(random() % 4); k > 0; --k) (*of)[random() % of->size()] = static_cast<u8>(random());
      if (random() % 4 == 0) of->resize(random() % 300, static_cast<u8>(random()));
    }
    const RiderWord& any = receiver.Step(state, 1.0f / 60.0f);
    CHECK(any.motion >= 0 && any.motion <= 6 && any.surface >= 0 && any.surface < ride::eST_Num && any.wipeoutSurface < ride::eST_Num && any.display.trick.size() < 112);
    CHECK(std::isfinite(any.dig) && std::isfinite(any.landSpeed));
    for (const auto& c : any.calls) CHECK(c.what >= 0 && c.what < ride::kHeard_Num && std::isfinite(c.amount));
    for (const auto& e : any.display.events) CHECK(e.type == 0 || (e.type > 0 && e.type <= ride::kHFX_TrickGoal && e.lasts != 0.0f));
  }
}
