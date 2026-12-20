#include "riding.h"

#include "sounds.h"

#include "animator.h"
#include "hud.h"

#include "ssx/online/ssx3/style.h"
#include "riding_math.h"
#include "ssx/platform/filesystem.h"
#include "surfaces.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace ssx::online::ssx3 {
namespace {

// The turning graphs, by km/h (ai/motion/groundmotion.cpp, values in animation/cfmsavcurves.cpp).
constexpr Graph kDig{{{{0.0f, 1.75079f}, {49.3754f, 1.73486f}, {79.9712f, 1.75106f}, {120.0f, 0.885143f}}}};
constexpr Graph kMaxKick{{{{0.0f, 40.9596f}, {20.8278f, 10.0f}, {50.0837f, 10.0f}, {120.0f, 10.0f}}}};
constexpr Graph kKickSpeed{{{{0.0f, 1.06141f}, {20.6548f, 1.1026f}, {68.0f, 1.02288f}, {120.0f, 1.0f}}}};
constexpr Graph kSteerLeast{{{{0.0f, 0.80397f}, {40.0975f, 0.764116f}, {90.9056f, 0.765603f}, {120.0f, 0.700026f}}}};
constexpr Graph kSteerMost{{{{0.0f, 0.951111f}, {45.6113f, 0.952905f}, {100.227f, 0.950553f}, {120.0f, 0.903347f}}}};

// The physics numbers (confman/cmphysics.h), by their names there.
constexpr float kBoostFactor = 0.1699713f, kBoostDig = 4.0086374f, kBoostWallSpeed = 1052.7748f, kTuckBoost = 56.412979f;
constexpr float kBrakePower = 3.0004208f, kSlidingFriction = 999.96002f, kUphillFriction = 0.5999583f;
constexpr float kFakieFriction = 1.1147289f, kImpassableFriction = 34.841446f;
constexpr float kLeanRate = 12.002403f, kLeanMostRate = 14.001209f, kLeanPowder = 0.75613397f, kCrouchTurn = 0.9955681f;
constexpr float kMinPop = 13.003312f, kMaxPop = 25.502913f, kMaxPopSpeed = 34.998508f, kNaturalPop = 0.00588234f;  // km/h
constexpr float kMinHopTime = 0.53888726f, kMaxHopTime = 1.3501327f, kHopPenalty = 0.69398826f, kMissedLip = 0.79997557f;
constexpr float kFastestFlight = 3333.3335f;

bool Deep(GroundKind k) { return k == GroundKind::Powder || k == GroundKind::DeepPowder || k == GroundKind::OffTrack; }

// Where a line in centimetres meets the ground, in centimetres too.
bool NearestHit(const online::Ground& ground, Vec3 start, Vec3 end, float wanted, GroundHit& hit) {
  if (!ground.Nearest(start * kMetres, end * kMetres, wanted, hit)) return false;
  hit.place = hit.place * 100.0f;
  return true;
}

// One step of flying (cAirPredictor::simOneTick).
void Fly(Vec3& place, Vec3& velocity) {
  place = place + velocity * kStep;
  velocity = velocity + Vec3{velocity.x * (-0.2f * kStep), velocity.y * (-0.2f * kStep), (velocity.z > 0.0f ? -850.0f : -1900.0f) * kStep};
  if (const float speed = Length(velocity); speed > kFastestFlight) velocity = velocity * (kFastestFlight / speed);
}

}  // namespace

void Slider::Step() { value = Towards(value, target, rate); }

// --- In the air ---

void Flight::Start(Vec3 place, Vec3 velocity) {
  *this = {};
  place_ = farPlace_ = place;
  velocity_ = farVelocity_ = velocity;
}

// cAirPredictor::simStep: flies on until the flight turns, then looks for ground along that stretch.
void Flight::Foresee(const online::Ground& ground) {
  const Vec3 from = farPlace_, before = farVelocity_, direction = Normalised(farVelocity_);
  float steps = 0.0f;
  do {
    total_ += kStep;
    steps += 1.0f;
    Fly(farPlace_, farVelocity_);
  } while (steps <= 270000.0f / kFastestFlight && Dot(direction, farVelocity_) >= Length(farVelocity_) * 0.99f);
  // Looked for backwards, so that the last of the line is where the stretch begins.
  const Vec3 more = (farPlace_ - from) * 0.02f;
  GroundHit hit;
  if (!NearestHit(ground, farPlace_ + more, from - more, 1.0f, hit) || Dot(more, hit.normal) >= 0.0f) return;
  landing_ = true;
  landNormal_ = hit.normal;
  landVelocity_ = before * hit.along + farVelocity_ * (1.0f - hit.along);
  landPatch_ = hit.patch;
  landPlace_ = hit.place;
  total_ -= steps * hit.along * kStep;
}

// cAirPredictor::updateFlightPath
void Flight::Step(const online::Ground& ground, Vec3& place, Vec3& velocity) {
  if (landing_ && Left() < -0.2f) {  // it missed: look again from here
    landing_ = false;
    farPlace_ = place;
    farVelocity_ = velocity;
    total_ = now_;
  }
  if (!landing_ && !Endless()) {
    do Foresee(ground);
    while (!landing_ && total_ < now_ + kStep);
  }
  Fly(place_, velocity_);
  place = place_;
  velocity = velocity_;
  now_ += kStep;
}

// cAirMotion::step: before a landing the rider turns to meet it in time.
void Riding::AirStep() {
  flight_.Step(ground_, b_.at.offset, b_.velocity);
  const online::Placement root = Root();
  b_.normal = root.z;
  if (!flight_.Landing()) return;
  const online::GroundPatch& on = ground_.Patch(flight_.LandingPatch());
  if (on.kind == GroundKind::Hazard || !on.landing) return;
  const float left = flight_.Left(), part = left >= kStep ? 1.0f / left : 60.0f;
  Vec3 direction;
  const bool tilted = b_.control == Control::Trick && std::abs(tricks_.adjustSpin) > Radians(5.0f);
  if (flight_.LandingNormal().z < 0.3f && !tilted) {
    direction = flight_.LandingVelocity();
    if (Dot(direction, root.y) < 0.0f) direction = direction * -1.0f;
  }
  AlignTo(flight_.LandingNormal(), direction, part, Radians(80.0f));
}

// cRider::alignRiderAxis: turns towards having `up` upwards (and the front along `velocity`, if it is given).
void Riding::AlignTo(Vec3 up, Vec3 velocity, float part, float fastest) {
  Vec3 x = b_.at.x, y = b_.at.y;
  const Vec3 axis = Cross(b_.at.z, up);
  if (const float sine = Length(axis); sine > 1e-5f) {
    const float angle = std::atan2(sine, Dot(b_.at.z, up));
    x = Rotated(x, axis * (1.0f / sine), angle);
    y = Rotated(y, axis * (1.0f / sine), angle);
  }
  if (!(velocity == Vec3{})) {
    const float angle = -std::atan2(Dot(velocity, x), Dot(velocity, y));
    x = Rotated(x, up, angle);
    y = Rotated(y, up, angle);
  }
  // The one turn from here to there.
  const Vec3 turn = Cross(b_.at.x, x) + Cross(b_.at.y, y) + Cross(b_.at.z, up);
  const float twice = Length(turn);
  const float angle = std::atan2(twice, Dot(b_.at.x, x) + Dot(b_.at.y, y) + Dot(b_.at.z, up) - 1.0f);
  if (twice > 1e-6f) Turn(turn * (1.0f / twice), std::min(fastest, angle * part) * kStep);
}

// cAirMotion::resolve, for landings on the board.
void Riding::AirResolve() {
  Land();
  if (b_.motion == Motion::Still) return;
  PlaceBody();
  Vec3 normal;
  const bool met = MeetGround(normal);
  MeetThings(met ? &normal : nullptr);
}

void Riding::Land() {
  GroundHit hit;
  const online::Placement root = Root();
  const Vec3 axis = root.z;
  Vec3 place = root.offset;
  if (!NearestHit(ground_, place - axis * 200.0f, place + axis * 200.0f, 230.0f * 0.5f / 200.0f, hit) || hit.along < 0.5f) return;
  const float closing = Dot(b_.velocity, hit.normal);
  if (closing >= 0.0f) return;
  const online::GroundPatch& on = ground_.Patch(hit.patch);
  if (on.resets) {
    StartReset(false, true);
    return;
  }
  if (b_.control == Control::Trick) {
    EndTrick();
    place = b_.at.offset;
  }
  const Surface& s = SurfaceOf(on.kind);
  const float sunk = Dot(hit.place - place, hit.normal) - s.depth3;
  if (sunk > 0.0f) b_.at.offset = place + hit.normal * sunk;
  b_.normal = b_.lastNormal = hit.normal;
  b_.patch = hit.patch;
  b_.kind = on.kind;
  b_.velocity = b_.velocity + hit.normal * (-closing * s.landingHardness);
  if (const float into = -Dot(b_.velocity, hit.normal); into > s.landingSink) {
    b_.velocity = b_.velocity + hit.normal * (into - s.landingSink);
  }
  b_.slip = Normalised(Along(b_.at.y, b_.normal));
  b_.dig = Cross(b_.normal, b_.slip);
  b_.snow = Dot(b_.at.offset - hit.place, b_.normal);
  if (const int fall = LandsWrong(hit.normal); fall >= 0) {
    const Hit how{hit.place, hit.normal, {}, -closing};
    Crash(&how, fall);
    return;
  }
  noise_.landed = -closing;
  Landed(Stance::None);
  ToGround();
  LeaveRail();
  if (b_.control != Control::WindUp) {
    b_.control = Control::Cruise;
    PlayLanding(TurnRound(), closing);
  } else if (closing < -50.0f * kKmh) {
    PlayLanding(false, closing);
  }
}

// --- On the ground (ai/motion/groundmotion.cpp) ---

// cGroundMotion::gainFocus: landing again soon after leaving the ground costs speed.
void Riding::ToGround() {
  const Surface& s = SurfaceOf(b_.kind);
  b_.motion = Motion::Ground;
  b_.depth1 = s.depth1 * abilities_.size;
  b_.depth3 = s.depth3 * abilities_.size;
  b_.groundedAt = step_;
  BodyMet();
  const int away = step_ - b_.leftGroundAt;
  b_.velocity = b_.velocity * std::min(away > 40 ? static_cast<float>(away - 40) * 0.01f + 0.7f : 0.7f, 1.0f);
}

void Riding::ToAir() {
  if (b_.motion == Motion::Ground || b_.motion == Motion::Rail) Heard(RideNoise::Lifts);
  b_.leftGroundAt = step_;
  if (b_.motion == Motion::Rail) rail_.reach = {-0.25f, 1.0f, 2.0f * kStep};  // cRailslideMotion::loseFocus
  b_.motion = Motion::Air;
  flight_.Start(b_.at.offset, b_.velocity);
}

// How the snow holds a board up.
float Riding::SnowForce(const Surface& s, float depth, float depthSpeed) const {
  if (depth > 0.0f) return s.gravity * (depth * -0.033333f) - (depthSpeed > 0.0f ? s.damping * depthSpeed : 0.0f);
  if (depth > -b_.depth1) return -s.gravity * depth / b_.depth1 - s.damping * depthSpeed;
  depth = std::max(-b_.depth3, depth);
  return s.gravity * (1.0f - (depth + b_.depth1) * 2.0f / (b_.depth3 - b_.depth1)) - s.damping * depthSpeed;
}

// Boosting, and the push that gets a slow rider going. The game weakens the push for who faces away from the course's
// path; with no paths read yet, everyone counts as facing along it.
float Riding::BoostForce(const Surface& s) const {
  if (b_.brake.value != 0.0f) return 0.0f;
  float force = 0.0f;
  if (const float boost = b_.boost * kBoostFactor; boost > 0.0f) {
    const float edge = 0.07999998f - std::abs(b_.lean.value);
    if (edge > 0.0f) force += boost * edge * (b_.slip.z >= 0.0f ? b_.slip.z * kBoostWallSpeed + 2350.0f : 2350.0f);
  }
  float lacking = std::clamp(s.autoSpeed * kKmh - Length(b_.velocity), 0.0f, 1111.1111f);
  if (InHalfpipe()) lacking *= std::abs(b_.normal.z);
  force += b_.onPath * lacking;
  return s.autoBoost * force + b_.crouch.value * kTuckBoost;
}

// What slows a board that slides along, and the brake.
float Riding::SlipForce(const Surface& s, float slipSpeed) const {
  const float brake = std::abs(b_.brake.value), speed = std::abs(slipSpeed);
  const float quick = 1.0f / (abilities_.acceleration * 0.31941402f + 1.0f);
  const float fast = std::clamp(speed / 1666.6667f, 0.0f, 1.0f);
  const float friction = s.friction.At(speed * kToKmh) * (quick * (1.0f - fast) + fast);
  const float flat = std::clamp((b_.normal.z - 0.1f) / 0.1f, 0.0f, 1.0f);
  const float braking = flat * brake * kBrakePower * brake * (abilities_.braking * 0.46218693f + 1.0f);
  const float powder = Deep(b_.kind) ? 0.5f - b_.snow / b_.depth3 : 1.0f;
  const bool uphill = b_.velocity.z > 0.0f;
  const float rising = uphill ? kUphillFriction : 1.0f;
  const float fakie = b_.fakie != b_.goofy && b_.boost == 0.0f ? kFakieFriction : 1.0f;
  const float climb = slipSpeed > 0.0f && uphill && b_.kind == GroundKind::OffTrack ? kImpassableFriction : 1.0f;
  return (-slipSpeed * powder * (friction + braking) * rising * fakie - flat * brake * kSlidingFriction) * climb;
}

// The sideways push of the edge that is dug in.
float Riding::DigForce(const Surface& s, float edge, float speed, float lean) const {
  if (!(edge * lean < 0.0f)) return 0.0f;
  const float hold = b_.boost > 0.0f ? b_.boost * kBoostDig + 1.0f : 1.0f;
  return edge * std::abs(lean) * kDig.At(std::abs(speed) * kToKmh) * -s.dig / hold;
}

// cGroundMotion::setupGroundVectors: the ground under the edge the board rides on. `aside` is how far from there the board
// is, along the ground.
bool Riding::FindGround(float& aside) {
  b_.lastNormal = b_.normal;
  const Vec3 edge = b_.at.offset + b_.dig * (b_.lean.value * 45.0f * abilities_.size);
  std::vector<GroundHit> hits;
  ground_.Hits((edge - b_.normal * 100.0f) * kMetres, (edge + b_.normal * 200.0f) * kMetres, hits);
  const auto align = [&] {
    b_.slip = Normalised(Along(b_.at.y, b_.normal));
    b_.dig = Cross(b_.normal, b_.slip);
  };
  if (hits.empty()) {
    b_.normal = kUp;
    b_.kind = GroundKind::PackedSnow;
    aside = 0.0f;
    align();
    return false;
  }
  // Ground that faces much as it did before, if there is any; then what is nearest the middle of the line.
  const Vec3 was = b_.normal;
  const GroundHit& best = *std::min_element(hits.begin(), hits.end(), [&](const GroundHit& a, const GroundHit& b) {
    const bool fa = Dot(a.normal, was) >= 0.3f, fb = Dot(b.normal, was) >= 0.3f;
    if (fa != fb) return fa;
    const float da = std::abs(a.along - 0.5f), db = std::abs(b.along - 0.5f);
    return da != db ? da < db : a.patch < b.patch;
  });
  b_.patch = best.patch;
  b_.kind = ground_.Patch(best.patch).kind;
  b_.normal = best.normal;
  align();
  const Vec3 off = edge - best.place * 100.0f;
  b_.snow = Dot(off, b_.normal);
  aside = Length(Along(off, b_.normal));
  return true;
}

// cGroundMotion::step and resolve
void Riding::GroundStep() {
  float speed = Length(b_.velocity);
  if (speed > b_.topSpeed) b_.velocity = b_.velocity * (b_.topSpeed / speed);
  const Surface& s = SurfaceOf(b_.kind);
  b_.depth1 = Towards(b_.depth1, s.depth1 * abilities_.size, kStep * 100.0f);
  b_.depth3 = Towards(b_.depth3, s.depth3 * abilities_.size, kStep * 100.0f);

  Vec3 velocity = b_.velocity;
  const float normalSpeed = Dot(velocity, b_.normal), slipSpeed = Dot(velocity, b_.slip), digSpeed = Dot(velocity, b_.dig);
  const float lean = -b_.lean.value;
  float snow = SnowForce(s, b_.snow, normalSpeed);
  noise_.pressure = b_.depth3 > 0.0f ? std::clamp(-b_.snow / b_.depth3, 0.0f, 1.0f) : 0.0f;
  const float push = BoostForce(s), slip = SlipForce(s, slipSpeed), dig = DigForce(s, digSpeed, slipSpeed, lean);
  if (b_.normal.z < 0.0f && snow < 0.0f) snow = 0.0f;
  const float least = kSteerLeast.At(speed * kToKmh), range = kSteerMost.At(speed * kToKmh) - least;
  const float angle = Radians(s.maxLean * (least + (abilities_.edging * range + range))) * lean;
  const float leanForce = std::min(snow, s.gravity * 2.0f) / std::cos(angle);
  const Vec3 leaning = b_.normal * std::cos(angle) + b_.dig * std::sin(angle);
  Vec3 pull = b_.normal * (snow - leanForce) + leaning * leanForce + b_.slip * (slip + push) + b_.dig * dig + Vec3{0, 0, -s.gravity};

  // Out of the packed snow under the powder.
  if (const float depth = std::max(b_.depth3 + b_.snow, -10.000001f); depth < 0.0f) {
    b_.at.offset = b_.at.offset - b_.normal * depth;
    b_.snow -= depth;
    if (normalSpeed < 0.0f) b_.velocity = velocity = velocity - b_.normal * normalSpeed;
    if (const float into = Dot(pull, b_.normal); into < 0.0f) pull = pull - b_.normal * into;
  }
  // Braking to a stop where it is flat.
  if (const float square = Dot(velocity, velocity); std::abs(b_.brake.value) > 0.5f && square < 250026.64f && b_.normal.z > 0.8661f) {
    b_.velocity = velocity * (square < 2.0f ? 0.0f : 0.9f);
    pull = {};
  }
  b_.at.offset = b_.at.offset + b_.velocity * kStep;
  BodyRose(b_.velocity * kStep);
  b_.velocity = b_.velocity + pull * kStep;
  velocity = b_.velocity;
  speed = Length(velocity);

  // Leaning kicks the board round, less the further it faces downhill.
  float turn = 0.0f;
  if (tricks_.spinSpeed == 0.0f && (b_.control != Control::WindUp || b_.normal.z > 0.65f) && speed > 1e-05f) {
    float off = -std::asin(std::clamp(Dot(Cross(velocity, b_.slip), b_.normal) / speed, -1.0f, 1.0f));
    const float kick = ((1.0f - lean * lean) * 0.4f + 1.1f) * lean * Radians(kMaxKick.At(speed * kToKmh));
    off += kick / (b_.crouch.value * kCrouchTurn + 1.0f) * kKickSpeed.At(speed * kToKmh);
    if (Dot(velocity, b_.slip) < 0.0f) off = -off;
    Vec3 downhill = b_.at.y;
    if (const Vec3 side = Cross(b_.normal, kUp); Length(side) > 0.001f) downhill = Cross(b_.normal, Normalised(side));
    const float down = std::abs(Dot(velocity, downhill)) / speed;
    const float head = std::min(0.1f + std::max(std::min(speed / (20.0f * kKmh), 1.0f) * (0.5f - down) * 2.2f, 0.0f), 1.0f);
    const float leaned = (off <= 0.0f ? -lean : lean) * 0.9f;
    const float rate = std::min(s.turnRate * (speed * 1e-06f) * speed * kStep, 1.0f) * std::max(head, leaned);
    turn = std::clamp(off * rate, -kStep * Radians(360.0f), kStep * Radians(360.0f));
  }
  if (tricks_.spinSpeed != 0.0f) {  // still spinning as they landed: round until they face along the slide
    constexpr float kMost = Radians(470.0f);
    const Vec3 flat = Along(velocity, b_.normal) * (b_.fakie ? -1.0f : 1.0f);
    const float away = std::atan2(Dot(flat, b_.dig), Dot(flat, b_.slip));
    float left = away * tricks_.spinSpeed > 0.0f ? std::remainder(kPi - away, 2.0f * kPi) : -away;
    if (std::abs(tricks_.spinSpeed) > kPi) {
      left += left < 0.0f ? -kPi : kPi;
      tricks_.spinSpeed = Towards(tricks_.spinSpeed, 0.0f, kMost * kStep);
    }
    if (std::abs(left) < Radians(15.0f)) tricks_.spinSpeed = 0.0f;
    else turn = -kStep * std::clamp(left * (kMost / Radians(45.0f)), -kMost, kMost);
  }
  if (turn != 0.0f) Turn(b_.normal, turn);

  float aside = 0.0f;
  const bool found = FindGround(aside);
  // Firm ground takes away what of the speed goes into it, but nothing of how fast it is.
  if (!Deep(b_.kind)) {
    const float before = Length(velocity);
    Vec3 bounce = b_.normal * (Dot(velocity, b_.normal) * -0.4f);
    bounce.z = std::max(bounce.z, -40.0f);
    velocity = velocity + bounce;
    if (const float after = Length(velocity); after != 0.0f) velocity = velocity * (before / after);
    b_.velocity = velocity;
  }
  if (!found || b_.snow > s.airHeight) {  // off an edge
    Jump(-1.0f);
    MeetWalls();
    MeetThings(nullptr);
    if (b_.motion == Motion::Ground) ToAir();
    return;
  }
  if (aside < 5.0f) {  // the board turns to lie along the ground
    const Vec3 axis = Cross(b_.at.z, Normalised(b_.normal + Vec3{0, 0, b_.normal.z * 0.5f}));
    if (const float sine = Length(axis); sine > 0.001f) Turn(axis * (1.0f / sine), std::asin(std::min(sine, 1.0f)) * kStep * 20.0f);
  }
  if (b_.kind == GroundKind::Hazard) {
    Crash(nullptr);
    return;
  }
  if (ground_.Patch(b_.patch).resets) {
    StartReset(false, true);
    return;
  }
  MeetWalls();
  MeetThings(nullptr);
  if (const float now = Length(b_.velocity); now > b_.topSpeed) b_.velocity = b_.velocity * (b_.topSpeed / now);
}

// --- Hitting things (ai/ridercollide.cpp) ---

// Where the body is: its balls are on the bones of the animated rider. For one without bones, they are where those are on
// average while riding, measured in the game, by how far the rider leans and crouches.
void Riding::PlaceBody() {
  Animate();
  struct Part {
    float radius;
    Vec3 ground;             // standing: right, front, up
    float lean, crouch;      // and how far leaning moves it to the right, and crouching up
    Vec3 air;
  };
  constexpr std::array<Part, 10> kParts{{
      {25.0f, {2, -4, 79}, -16, -16, {0, -9, 101}},   // the lower spine
      {20.0f, {2, 5, 114}, -15, -26, {2, -6, 113}},   // the head
      {15.0f, {-2, 0, 106}, -15, -24, {-1, -6, 112}}, {15.0f, {-7, -2, 92}, -17, -24, {-5, -4, 107}},  // the arms
      {15.0f, {6, 1, 107}, -14, -23, {5, -8, 112}},   {15.0f, {10, 1, 94}, -11, -22, {8, -10, 108}},
      {25.0f, {0, -4, 66}, -16, -15, {-2, -8, 95}},   {20.0f, {-2, -2, 51}, -25, -4, {-2, -6, 92}},    // and the legs
      {25.0f, {3, -3, 66}, -17, -15, {2, -9, 95}},    {20.0f, {2, -1, 51}, -25, -5, {6, -9, 90}},
  }};
  constexpr Part kLying{0.0f, {0, 0, 45}, 0, 0, {0, 0, 45}};
  std::array<Vec3, 10> bones;
  const bool boned = !pose_ && BodyBalls(bones);
  const online::Placement root = Root();
  for (size_t i = 0; i < kParts.size(); ++i) {
    const Part& p = kParts[i];
    if (boned) {
      balls_[i] = {bones[i] * kMetres, p.radius * kMetres};
      continue;
    }
    Vec3 at = b_.motion == Motion::Air ? p.air : p.ground + Vec3{p.lean * b_.lean.value, 0.0f, p.crouch * b_.crouch.value};
    if (b_.motion == Motion::Crash) at = kLying.ground + (p.ground - kParts[0].ground) * 0.3f;
    at = pose_ ? (*pose_)[i] : at * abilities_.size;
    balls_[i] = {root.Point(at) * kMetres, p.radius * kMetres};
  }
  around_ = {balls_[0].centre, 92.0f * abilities_.size * kMetres};
}

// cRider::moveFromCollision
void Riding::Push(Vec3 by) {
  b_.at.offset = b_.at.offset + by;
  for (online::Ball& ball : balls_) ball.centre = ball.centre + by * kMetres;
  MoveBones(by);
  around_.centre = around_.centre + by * kMetres;
}

// The deepest one (cOverlapList::terrainIntersect).
const online::Touch* Riding::Deepest(const std::vector<online::Touch>& touches) {
  const auto best = std::min_element(touches.begin(), touches.end(), [](const online::Touch& a, const online::Touch& b) {
    return a.depth != b.depth ? a.depth > b.depth : a.patch < b.patch;
  });
  return best != touches.end() ? &*best : nullptr;
}

namespace {

constexpr size_t kTorso = 2;  // the hips and the head are all that meets the ground (kOnGroundSphereMask)

}  // namespace

// cGroundMotion::checkWallCollisions: ground too steep to ride onto pushes the rider off, and bounces them a little.
void Riding::MeetWalls() {
  PlaceBody();
  std::vector<online::Touch> touches;
  ground_.TouchesGround({around_, std::span(balls_).first(kTorso)}, b_.normal, touches);
  const online::Touch* touch = Deepest(touches);
  if (!touch) return;
  Vec3 normal = touch->normal;
  const float facing = Dot(b_.normal, normal);
  if (facing < -0.9999f) return;
  if (facing < 0.0f) normal = Normalised(normal - b_.normal * facing);
  Push(normal * (1.1f * touch->depth * 100.0f));
  const Vec3 velocity = touch->velocity * 100.0f;
  const float speed = -Dot(normal, b_.velocity - velocity);
  if (speed < 0.0f) return;
  b_.velocity = b_.velocity + normal * (speed + std::max(speed * 0.05f, kKmh));
  TurnAlong(normal);
  React({touch->place * 100.0f, normal, velocity, speed});
  Heard(RideNoise::Hits);
}

// cAirMotion::checkTerrainCollisions. True if it bounced off, with the way it did in `normal`.
bool Riding::MeetGround(Vec3& normal) {
  std::vector<online::Touch> touches;
  ground_.TouchesGround({around_, std::span(balls_).first(kTorso)}, Root().z, touches);
  const online::Touch* touch = Deepest(touches);
  if (!touch) return false;
  normal = touch->normal;
  Push(normal * (1.1f * touch->depth * 100.0f));
  const float speed = -Dot(normal, b_.velocity);
  if (speed < 0.0f) return false;
  b_.velocity = b_.velocity + normal * (speed + std::max(speed * 0.05f, kKmh));
  React({touch->place * 100.0f, normal, {}, speed});
  return true;
}

// cRider::checkObjectCollisions, with objectIntersect's choice of what was hit and doObjectCollision for things that don't
// give way. `flat` is the way up of the surface to be pushed along, if there is one.
void Riding::MeetThings(const Vec3* flat) {
  if (b_.control == Control::Reset) return;
  RailAgainstBody();
  std::vector<online::Touch> touches;
  // On a rail, which stands on things, only the head and the arms can run into one.
  const std::array<online::Ball, 3> upper{balls_[1], balls_[2], balls_[4]};
  ground_.TouchesThings({around_, b_.motion == Motion::Rail ? std::span<const online::Ball>(upper) : std::span<const online::Ball>(balls_)}, touches);
  if (touches.empty()) return;
  const auto faces = [&](const online::Touch& t) { return Dot(t.place - around_.centre, t.normal) < 0.0f; };
  const online::Touch& touch = *std::min_element(touches.begin(), touches.end(), [&](const online::Touch& a, const online::Touch& b) {
    const bool fa = faces(a), fb = faces(b);
    return fa != fb ? fa : a.depth < b.depth;
  });
  Vec3 normal = touch.normal;
  if (touches.size() > 1) {
    Vec3 sum;
    for (const online::Touch& t : touches) sum = sum + t.normal;
    if (Length(sum) > 0.001f) normal = Normalised(sum);
  }
  const bool grounded = b_.motion == Motion::Ground || (b_.motion == Motion::Crash && b_.crashGround);
  if (grounded) flat = &b_.normal;
  if (flat) {
    const Vec3 along = Along(normal, *flat);
    normal = Length(along) < 0.001f ? *flat : Normalised(along);
  } else if (b_.motion == Motion::Rail) {
    normal = Dot(normal, rail_.direction) > 0.0f ? rail_.direction : rail_.direction * -1.0f;
  }
  const Vec3 velocity = touch.velocity * 100.0f;
  const float closing = std::max(Dot(normal, velocity - b_.velocity), 0.0f);
  Push(normal * (touch.depth * 110.0f));
  const float away = closing + std::clamp(touch.bounce * closing, 2.0f * kKmh, 50.0f * kKmh);
  if (b_.motion == Motion::Ground) TurnAlong(normal);
  if (b_.motion == Motion::Air && Dot(Root().z, normal) > 0.3f) {  // onto the top of something: off it again, feet first
    const Vec3 past = b_.velocity - velocity + normal * closing;
    const float speed = Length(past);
    b_.velocity = past * ((speed + 20.0f * kKmh) * 0.5f / std::max(speed, kKmh)) + normal * std::max(away - closing, 10.0f * kKmh);
    flight_.Start(b_.at.offset, b_.velocity);
    return;
  }
  b_.velocity = b_.velocity + normal * away;
  React({touch.place * 100.0f, normal, velocity, closing});
}

// cRider::turnFromCollision: a little towards riding along the wall.
void Riding::TurnAlong(Vec3 wall) {
  const Vec3 side = Normalised(Cross(b_.at.z, wall)), forward = Cross(b_.at.z, side);
  if (side == Vec3{}) return;
  const float angle = std::atan2(Dot(b_.at.y, side), Dot(b_.at.y, forward)), most = Radians(110.0f), turn = Radians(20.0f);
  const float by = angle > 0.0f ? std::clamp(most - angle, 0.0f, turn) : std::clamp(-most - angle, -turn, 0.0f);
  if (by != 0.0f) Turn(b_.at.z, -by);
}

// cRider::reactToCollision: hard enough hits make the rider crash, by the side they come from. The rest are bumps.
void Riding::React(const Hit& hit) {
  if (b_.control == Control::Reset) return;
  if (b_.motion == Motion::Crash) {
    if (!b_.crashGround) flight_.Start(b_.at.offset, b_.velocity);
    return;
  }
  const online::Placement root = Root();
  const float side = std::abs(Dot(root.x, hit.normal)), front = std::abs(Dot(root.y, hit.normal)), up = Dot(root.z, hit.normal);
  const bool fromFront = front > side && front > std::abs(up), fromUpOrDown = !fromFront && std::abs(up) > side;
  bool crash = false;
  if (b_.motion == Motion::Air) {
    flight_.Start(b_.at.offset, b_.velocity);
    if (fromUpOrDown) crash = up < 0.0f;
    else crash = hit.normal.z > 0.8f || hit.speed > (fromFront ? 416.532f : 833.33765f);
  } else {
    const float scale = std::clamp(b_.at.z.z + 1.0f - std::abs(hit.normal.z), 0.2f, 1.4f);
    crash = !fromUpOrDown && hit.speed > scale * (fromFront ? 1388.8809f : 2083.2273f);
  }
  if (crash) Crash(&hit);
  else Bump(hit);
}

// cRider::doBump. How long it takes is how long its animations are: those from ahead and behind are the longer ones.
void Riding::Bump(const Hit& hit) {
  if (b_.motion != Motion::Ground || (b_.control != Control::Cruise && b_.control != Control::WindUp)) return;
  b_.control = Control::Bump;
  Heard(RideNoise::Bumps);
  if (!BumpBody(hit.normal, hit.speed)) b_.bumpEnds = step_ + (std::abs(Dot(b_.at.y, hit.normal)) > 0.70710677f ? 48 : 31);
}

// --- Crashing (ai/motion/wipeoutmotion.cpp, ai/control/wipeoutcontrol.cpp) ---

// cRider::flagEventWipeout and cWipeoutMotion::gainFocus
void Riding::Crash(const Hit* hit, int fall) {
  if (b_.motion == Motion::Crash || b_.control == Control::Reset) return;
  EndTrick();
  Heard(RideNoise::Crashes | RideNoise::HitsGround);
  PowerUp(scoring_.Wipeout());
  StandStraight(rail_.stance);
  rail_.stance = Stance::None;
  CrashBody(hit, fall);
  b_.crashGround = b_.motion == Motion::Ground;
  if (b_.crashGround) b_.velocity = Along(b_.velocity, b_.normal);
  else flight_.Start(b_.at.offset, b_.velocity);
  b_.motion = Motion::Crash;
  b_.control = Control::Crash;
  b_.boost = 0.0f;
  b_.lean = b_.crouch = b_.brake = {};
  tricks_.spinSpeed = 0.0f;
  b_.crashedAt = step_;
  b_.upAt = -1;
  b_.recovered = b_.tumble = 0.0f;
}

// cWipeoutMotion::stepGroundMotion: sliding to a stop.
void Riding::CrashGroundStep() {
  const Surface& s = SurfaceOf(b_.kind);
  const Vec3 slide = Along(b_.velocity, b_.normal);
  const float speed = Length(slide);
  float friction = s.friction.At(speed * kToKmh) * 3.0f + 1.5f;
  if (speed < 40.0f * kKmh && SlidesDown()) {
    const float t = std::pow(1.0f - speed / (40.0f * kKmh), 4.0f);
    friction = t * 40.0f + (1.0f - t) * friction;
  }
  friction = std::min(friction * std::clamp(b_.normal.z + 0.3f, 0.0f, 1.0f), 1.0f / kStep);
  b_.at.offset = b_.at.offset + b_.velocity * kStep;
  b_.velocity = b_.velocity + (Vec3{0, 0, -1800.0f} - slide * friction) * kStep;
  if (const float now = Length(b_.velocity); now > kFastestFlight) b_.velocity = b_.velocity * (kFastestFlight / now);
  AlignTo(b_.normal, Normalised(b_.at.y + b_.velocity * (1.0f / (10.0f * kKmh))), 2.0f, Radians(380.0f));

  GroundHit hit;
  const Vec3 place = b_.at.offset;
  bool air = true;
  if (NearestHit(ground_, place - b_.normal * 200.0f, place + b_.normal * 200.0f, 230.0f * 0.5f / 200.0f, hit)) {
    b_.normal = hit.normal;
    b_.patch = hit.patch;
    b_.kind = ground_.Patch(hit.patch).kind;
    const float depth = SurfaceOf(b_.kind).depth3 * abilities_.size, over = Dot(place - hit.place, hit.normal);
    b_.snow = over;
    const float into = Dot(b_.velocity, hit.normal);
    if (over < -depth) {
      if (into < 0.0f) b_.velocity = b_.velocity - hit.normal * into;
      b_.at.offset = place - hit.normal * (over + depth);
    } else if (over < 0.0f) {
      b_.velocity = b_.velocity + hit.normal * (kStep * (over * -2700.0f / depth - into));
    } else if (over > 10.0f && into < 0.0f) {
      b_.velocity = b_.velocity - hit.normal * into;
    }
    air = over > 10.0f;
    if (ground_.Patch(hit.patch).resets) StartReset(false, true);
  }
  if (air && b_.motion == Motion::Crash) {
    b_.crashGround = false;
    flight_.Start(b_.at.offset, b_.velocity);
  }
}

// cWipeoutMotion::resolveGroundMotion and resolveAirMotion
void Riding::CrashResolve() {
  if (b_.motion != Motion::Crash) return;
  PlaceBody();
  std::vector<online::Touch> touches;
  ground_.TouchesGround({around_, balls_}, b_.crashGround ? b_.normal : Vec3{}, touches);
  if (const online::Touch* touch = Deepest(touches)) {
    Vec3 normal = touch->normal;
    const float depth = touch->depth * 110.0f;
    if (b_.crashGround) {
      const float facing = Dot(b_.normal, normal);
      if (facing > -0.9999f) {
        if (facing < 0.0f) normal = Normalised(normal - b_.normal * facing);
        Push(normal * depth);
        if (const float speed = -Dot(normal, b_.velocity); speed >= 0.0f) {
          b_.velocity = b_.velocity + normal * (speed + std::clamp(speed * 0.5f, kKmh, 20.0f * kKmh));
        }
      }
    } else {
      GroundHit hit;
      const Vec3 place = b_.at.offset;
      const bool near = NearestHit(ground_, place - normal * 200.0f, place + normal * 200.0f, 230.0f * 0.5f / 200.0f, hit) && hit.along >= 0.4f;
      const float speed = near ? Dot(b_.velocity, hit.normal) : 0.0f, over = near ? Dot(place - hit.place, hit.normal) : 0.0f;
      if (near && speed <= 0.0f && over <= 10.0f) {
        FallLanded(b_.velocity);
        Heard(RideNoise::HitsGround);
        b_.normal = b_.lastNormal = hit.normal;
        b_.patch = hit.patch;
        b_.kind = ground_.Patch(hit.patch).kind;
        b_.snow = over;
        b_.velocity = b_.velocity - hit.normal * speed;
        if (over < 0.0f) Push(hit.normal * -over);
        b_.crashGround = true;
      } else {
        Push(normal * depth);
        if (const float into = Dot(normal, b_.velocity); into < 0.0f && (!near || Dot(hit.normal, normal) < 0.9f)) b_.velocity = b_.velocity - normal * into;
        flight_.Start(b_.at.offset, b_.velocity);
      }
    }
  }
  MeetThings(nullptr);
  if (Length(b_.velocity) < 50.0f) b_.velocity = {};
  b_.tumble += std::clamp(Length(b_.velocity) * 0.0125f, 0.0f, 12.0f) * kStep;
}

void Riding::EndCrash() {
  if (b_.crashGround) {
    b_.control = Control::Cruise;
    b_.slip = Normalised(Along(b_.at.y, b_.normal));
    b_.dig = Cross(b_.normal, b_.slip);
    ToGround();
  } else {
    b_.control = Control::Air;
    ToAir();
  }
}

// cWipeoutControl::update. Without animations, the times are those of the game's animations, near enough: about 40 steps until the rider is
// thrown, a tumble or slide that goes on while they are fast, and 50 to get up.
void Riding::SteerCrash(bool pressed) {
  constexpr int kThrown = 40, kGetUp = 50;
  constexpr float kRecoverRate = 17.002617f, kForget = 0.0041698627f;
  if (b_.upAt >= 0) {
    if (step_ < b_.upAt) return;
    b_.upAt = -1;
    EndCrash();
    return;
  }
  b_.recovered = std::max(b_.recovered - kForget, 0.0f);
  if (pressed) b_.recovered += kRecoverRate * kStep;
  const bool shaken = b_.recovered >= 1.0f;
  if (figure_) {
    SteerFall(shaken);
    return;
  }
  if (step_ - b_.crashedAt < kThrown) return;
  const bool slow = Length(b_.velocity) < 25.0f * kKmh;
  if (b_.kind == GroundKind::Hazard && b_.crashGround && (slow || shaken)) StartReset();  // no place to stand up
  else if (shaken || (b_.crashGround && slow)) b_.upAt = step_ + kGetUp;
  else return;
  PowerUp(scoring_.Recover(shaken));
}

// --- Steering (ai/ridercontrol.cpp, ai/rider.cpp, ai/control/) ---

// cRider::updateTerminalVelocity: 120 km/h, less something for slow ground, for boosting less than fully, for standing up
// and for a slower rider.
void Riding::UpdateTopSpeed() {
  const bool rail = b_.motion == Motion::Rail;
  if (b_.motion != Motion::Ground && !rail) {
    b_.topSpeed = kFastestFlight;
    return;
  }
  const float kind = rail ? 1.0f : SurfaceOf(b_.kind).topSpeed, crouch = rail ? 1.0f : b_.crouch.value;
  const float ground = kind > 0.0f ? 11.0f * (1.0f - kind) : 20.0f - 9.0f * (kind + 1.0f);
  const float boost = b_.boost < 0.1f ? 20.0f : b_.boost < 0.4f ? 15.0f : b_.boost < 0.8f ? 10.0f : 0.0f;
  float target = (120.0f - ground - boost - 5.0f * (1.0f - crouch) - 5.0f * (1.0f - abilities_.speed)) * kKmh;
  if (b_.fakie != b_.goofy && b_.boost <= 0.0f) target *= 0.98f;
  const float keep = target < b_.topSpeed ? 0.97f : 0.9f;
  b_.topSpeed = (1.0f - keep) * target + keep * b_.topSpeed;
}

// cRider::setupLean
void Riding::LeanTo(float lean) {
  lean *= std::min(Length(b_.velocity) / 694.5388f, 1.0f);
  float rate = std::clamp(kLeanRate * std::abs(lean - b_.lean.value), 0.1f, kLeanMostRate);
  if (Deep(b_.kind)) rate *= kLeanPowder;
  b_.lean.To(lean, rate * kStep);
}

// cRider::setupCrouchBrake: one has to be over before the other begins.
void Riding::CrouchAndBrake(float crouch, float brake) {
  if (crouch > 0.0f && b_.brake.value != 0.0f) {
    b_.brake.To(0.0f, 0.041662414f);
    return;
  }
  if (brake > 0.0f && b_.crouch.value != 0.0f) {
    b_.crouch.To(0.0f, 0.10000183f);
    return;
  }
  const float far = std::abs(crouch - b_.crouch.value);
  b_.crouch.To(crouch, far >= 0.1f ? far * 0.10000183f : 0.010000183f);
  if (brake > 0.0f && (b_.crouch.value > 0.0f || Dot(b_.velocity, b_.slip) < 0.0f)) brake = 0.0f;
  // It slides round to the side it already leans or brakes to.
  if ((std::abs(b_.brake.value) <= 0.1f && b_.lean.value < 0.0f) || (b_.brake.value < -0.1f && b_.lean.value < 0.1f)) brake = -brake;
  b_.brake.To(brake, std::clamp(std::abs(brake - b_.brake.value), 0.1f, 1.0f) * 0.041662414f);
}

// cRider::setupBoostWarp: the fuller the bar as it starts, the stronger the boost, which then
// empties it.
void Riding::SetBoost(bool held) {
  if (!held || !(b_.boostBar > 0.0f)) {
    b_.boost = 0.0f;
  } else if (b_.boost == 0.0f) {
    b_.boost = b_.boostBar > 0.6666667f ? 1.0f : b_.boostBar > 0.33333334f ? 0.625f : 0.25f;
  }
  if (b_.boost > 0.0f && uber_ < 10) b_.boostBar = std::max(b_.boostBar - 0.0015067994f, 0.0f);
}

// cRider::applyJumpPop; a strength below 0 is running off an edge.
void Riding::Jump(float strength) {
  const bool backwards = b_.fakie != b_.goofy, wasGoofy = b_.goofy;
  bool pipe = false;
  const float speed = Length(b_.velocity);
  const Vec3 before = b_.velocity;
  float pop = kNaturalPop * kKmh;
  if (strength >= 0.0f) {
    pop = strength * strength * (kMinPop + std::min(speed / (kMaxPopSpeed * kKmh), 1.0f) * (kMaxPop - kMinPop)) * kKmh;
    pop = std::clamp(pop, kMinPop * kKmh, kMaxPop * kKmh);
  }
  const float cosMin = std::cos(Radians(50.0f)), cosMax = std::cos(Radians(70.0f));
  const float steep = (b_.normal.z - cosMin) / (cosMax - cosMin);
  const Vec3 normal = Normalised(b_.normal + b_.slip * 0.2f);
  if (b_.slip.z < 0.0f || steep < 0.0f || b_.velocity.z < 0.0f) {
    b_.velocity = b_.velocity + normal * pop;
  } else {  // up a steep wall, such as a halfpipe's: along it rather than off it
    pipe = true;
    const Vec3 across = Normalised(Vec3{b_.normal.x, b_.normal.y, 0.0f});
    const Vec3 slip = Normalised(Along(b_.slip, across)), direction = Normalised(Along(b_.velocity, across));
    const float blend = std::clamp(steep * slip.z / std::sin(Radians(20.0f)), 0.0f, 0.95f);
    const Vec3 up = Normalised(normal * (1.0f - blend) + slip * blend);
    b_.velocity = b_.velocity * (1.0f - blend) + direction * (blend * speed) + up * (pop * 0.5f);
  }
  PowerUp(scoring_.TakeOff(backwards, pipe, wasGoofy));
  // Near level ground a jump doesn't slow a fast rider down.
  if (b_.normal.z > cosMax + 0.02f) {
    const Vec3 start{before.x, before.y, 0.0f}, change{b_.velocity.x - before.x, b_.velocity.y - before.y, 0.0f};
    if (Dot(start, change) < 0.0f && b_.topSpeed > 0.0f) {
      b_.velocity = b_.velocity - change * std::clamp((speed / b_.topSpeed - 0.5f) / 0.2f, 0.0f, 1.0f);
    }
  }
  Vec3 out = Normalised(Vec3{b_.lastNormal.x, b_.lastNormal.y, 0.0f});
  if (out == Vec3{}) out = {1, 0, 0};
  pipeNormal_ = out;
  if (std::abs(b_.lastNormal.z) < 0.05f) {  // off an upright wall: straight up, and clear of it
    b_.velocity = Along(b_.velocity, out);
    b_.at.offset = b_.at.offset + out * 4.0f;
    if (b_.patch >= ground_.Count() || !ground_.Patch(b_.patch).lip) b_.velocity = b_.velocity * kMissedLip;
  }
  if (const float now = Length(b_.velocity); now > b_.topSpeed) b_.velocity = b_.velocity * (b_.topSpeed / now);
  if (strength >= 0.0f && !InHalfpipe()) {  // hopping along costs speed
    const float grounded = static_cast<float>(step_ - b_.groundedAt) * kStep;
    const float part = std::clamp((grounded - kMinHopTime) / (kMaxHopTime - kMinHopTime), 0.0f, 1.0f);
    b_.velocity = b_.velocity * (part + (1.0f - part) * kHopPenalty);
  }
  jumped_ = JumpOf(b_.velocity, b_.normal);
}

// cRider::isChangeFakieGround: who slides backwards turns to ride the other way round.
bool Riding::TurnRound() {
  if (b_.brake.value != 0.0f || Dot(b_.velocity, b_.slip) > -4.0f * kKmh) return false;
  SwapEnds();
  return true;
}

void Riding::SwapEnds() {
  b_.at.x = b_.at.x * -1.0f;
  b_.at.y = b_.at.y * -1.0f;
  SwapStance();
}

// cRider::doChangeFakie: the rider counts as facing the other way; whoever calls this turns what they face along.
void Riding::SwapStance() {
  b_.fakie = !b_.fakie;
  b_.slip = b_.slip * -1.0f;
  b_.dig = b_.dig * -1.0f;
  for (Slider* s : {&b_.lean, &b_.brake}) s->value = -s->value, s->target = -s->target;
  BodyTurnedRound();
}

// cRider::rotateOrientation
void Riding::Turn(Vec3 axis, float angle) {
  const Vec3 z = Rotated(b_.at.z, axis, angle);
  b_.at.y = Normalised(Rotated(b_.at.y, axis, angle));
  b_.at.x = Normalised(Cross(b_.at.y, z));
  b_.at.z = Cross(b_.at.x, b_.at.y);
}

void Riding::Steer(const Ask& input) {
  // The pad's five bits and a sign each way (tCruiseCmd).
  const auto stick = [](float v) { return std::isfinite(v) ? std::trunc(std::clamp(v, -1.0f, 1.0f) * 31.0f) / 31.0f : 0.0f; };
  const float turn = stick(input.x), up = stick(input.y), spin = stick(input.trickX), flip = stick(input.trickY);
  if (b_.control == Control::Reset) {  // cResetControl::update
    resetPart_ = Towards(resetPart_, 1.0f, 1.5f * kStep);
    if (resetPart_ > 0.5f && !putBack_) {
      putBack_ = true;
      Vec3 place = goodPlace_, heading = goodDirection_, found;
      if (online::FindResetPlace(route_, b_.at.offset * kMetres, found, heading)) place = found * 100.0f;
      PutAt(place, heading, 200.0f);
      PowerUp(scoring_.Reset(askedBack_, b_.boostBar));
      b_.velocity = b_.at.y * (30.0f * kKmh);
      b_.velocity.z = 0.0f;
      b_.motion = Motion::Still;
    }
    if (resetPart_ >= 1.0f) {
      b_.control = Control::Air;
      ToAir();
    }
    return;
  }
  if (input.reset) {
    StartReset(true);
    return;
  }
  if (input.phase == online::RidePhase::Waiting && b_.control == Control::Cruise) {
    b_.control = Control::Gate;
    b_.motion = Motion::Still;
    b_.velocity = {};
    gate_ = {};
    PlayIfNew(static_cast<int>(Anim::GateRock));
  }
  // cRider::checkForFinishLine
  if (input.phase == online::RidePhase::Finished && (b_.control == Control::Cruise || b_.control == Control::WindUp || b_.control == Control::Bump) && b_.motion == Motion::Ground) {
    LeaveRail();
    b_.control = Control::Finish;
    stopping_ = Length(b_.velocity) > 10.0f * kKmh || b_.normal.z < 0.8f ? Stopping::Brake : Stopping::Settle;
  }
  if (input.phase == online::RidePhase::Finished) {
    scoring_.Finish();
    camera_.Finish();
  }
  const bool pressed = input.boost && !boostHeld_;
  boostHeld_ = input.boost;
  if (pressed && b_.boostBar <= 0.0f && (b_.control == Control::Cruise || b_.control == Control::WindUp || b_.control == Control::Bump || b_.control == Control::Rail)) Heard(RideNoise::NoBoost);
  switch (b_.control) {
    case Control::Bump:  // cBumpControl::update
      if (b_.motion == Motion::Air) {
        SetBoost(false);
        LeanTo(0.0f);
      } else {
        SetBoost(input.boost);
        LeanTo(Dot(b_.velocity, b_.slip) < 0.0f ? -turn : turn);
      }
      CrouchAndBrake(0.0f, 0.0f);
      if (TouchRail()) break;
      if (BumpOver()) b_.control = b_.motion == Motion::Air ? Control::Air : b_.motion == Motion::Rail ? Control::Rail : Control::Cruise;
      break;
    case Control::Crash: SteerCrash(pressed); break;
    case Control::Cruise:  // cCruiseControl::update
      if (b_.motion == Motion::Air) {
        b_.control = Control::Air;
      } else if (TouchRail()) {
        break;
      } else if (input.jump) {
        b_.control = Control::WindUp;
      } else {
        SetBoost(input.boost);
        LeanTo(turn);
        CrouchAndBrake(std::max(up, 0.0f), Dot(b_.velocity, b_.slip) < 0.0f ? 0.0f : std::max(-up, 0.0f));
        CruiseBody(turn, std::max(up, 0.0f));
      }
      break;
    case Control::WindUp:  // cPrewindControl::update
      if (TouchRail()) break;
      if (!input.jump) {
        LetGo();
      } else {
        SetBoost(input.boost);
        CrouchAndBrake(1.0f, 0.0f);
        SteerWindUp(std::clamp(turn, -0.5f, 0.5f), flip, spin);
      }
      break;
    case Control::Air:  // cNaturalAirControl::update: until they are upright again
      if (TouchRail()) break;
      SetBoost(false);
      for (Slider* s : {&b_.lean, &b_.crouch, &b_.brake}) s->To(0.0f, 3.0f * kStep);
      AirBody();
      if (b_.lean.value == 0.0f && b_.crouch.value == 0.0f && b_.brake.value == 0.0f) BeginTrick();
      break;
    case Control::Trick:
      if (!TouchRail()) SteerTrick(input, turn, up, flip, spin);
      break;
    case Control::Rail: SteerRail(input, turn, spin); break;
    case Control::Gate: SteerGate(up, input.phase != online::RidePhase::Waiting); break;
    case Control::Finish: SteerFinish(); break;
    case Control::Reset: break;
  }
}

// cGateControl: who already leans forward as the gate opens is off sooner. Rocking back and then forward pushes harder too,
// though with the game's numbers never by more than everyone gets.
void Riding::SteerGate(float push, bool open) {
  constexpr float kMostLean = 0.62f, kLeastRate = 0.2f, kRate = 4.5f, kSlowest = 20.0f * kKmh;
  SetBoost(false);
  if (gate_.open) {
    gate_.lean = Towards(gate_.lean, 1.0f, kRate * kLeastRate * kStep);
    CrouchAndBrake(1.0f, 0.0f);
    if (b_.motion == Motion::Still && gate_.lean >= kMostLean) {
      b_.velocity = b_.at.y * gate_.speed;
      ToGround();
      b_.velocity = b_.at.y * gate_.speed;
    }
    if (gate_.lean == 1.0f) {
      PlayIfNew(static_cast<int>(Anim::Crouch));
      b_.control = b_.motion == Motion::Air ? Control::Air : Control::Cruise;
      return;
    }
  } else {
    const float target = push > 0.0f ? kMostLean : push < 0.0f ? 0.0f : kMostLean * 0.5f, before = gate_.lean;
    gate_.lean = Towards(gate_.lean, target, kRate * std::max(std::abs(target - gate_.lean), kLeastRate) * kStep);
    gate_.still += kStep;
    if (before != gate_.lean) {
      gate_.still = 0.0f;
      (before < gate_.lean ? gate_.most : gate_.least) = gate_.lean;
    }
    if (open) {
      gate_.speed = kSlowest;
      if (target > 0.5f && gate_.still < 0.4f) {
        gate_.speed = std::max(73.0f * kKmh * (gate_.most - gate_.least) * (1.0f - gate_.lean) / (gate_.still + 1.0f), kSlowest);
      }
      gate_.open = true;
    }
  }
  GateBody(gate_.lean);
}

// cFinishLineControl
void Riding::SteerFinish() {
  if (b_.motion == Motion::Air) return;
  SetBoost(false);
  switch (stopping_) {
    case Stopping::Brake:
      if (BodyAnim() == static_cast<int>(Anim::ChangeFakie) || (tricks_.spinSpeed == 0.0f && TurnRound())) {
        PlayIfNew(static_cast<int>(Anim::ChangeFakie));
        CrouchAndBrake(0.0f, 0.0f);
        break;
      }
      LeanTo(b_.lean.value > 0.0f ? 0.1f : -0.1f);
      PlayIfNew(static_cast<int>(Anim::Brake));
      tricks_.spinSpeed = 0.0f;
      if (b_.normal.z < 0.8f) {  // too steep to stand
        CrouchAndBrake(0.0f, 0.0f);
        break;
      }
      b_.velocity = b_.velocity * 0.97f;
      if (std::abs(b_.brake.value) == 1.0f || Length(b_.velocity) < 10.0f * kKmh) stopping_ = Stopping::Settle;
      else CrouchAndBrake(0.0f, 1.0f);
      break;
    case Stopping::Settle:
      CrouchAndBrake(0.0f, 0.0f);
      LeanTo(0.0f);
      b_.velocity = b_.velocity * 0.93f;
      if (std::abs(b_.brake.value) < 0.2f && std::abs(b_.lean.value) < 0.001f) {
        stopping_ = Stopping::Done;
        b_.motion = Motion::Still;
        PlayIfNew(static_cast<int>(Anim::IntoStand));
      }
      break;
    case Stopping::Done: b_.velocity = {}; break;
  }
}

// cRider::updateAIPath: facing along the course is what boosting wants.
void Riding::FollowRoute(bool look) {
  if (!line_.Line()) return;
  line_.Step(b_.at.offset * kMetres, b_.velocity * kMetres, look);
  const Vec3 way = line_.Heading();
  const float off = std::abs(std::remainder(std::atan2(b_.at.y.y, b_.at.y.x) - std::atan2(way.y, way.x), 2.0f * kPi));
  b_.onPath = std::max(1.0f - off / (kPi * 0.5f), 0.0f);
}

void Riding::StartReset(bool asked, bool offLimits) {
  EndTrick();
  if (offLimits) scoring_.OffLimits();
  Heard(RideNoise::PutBack);
  askedBack_ = asked;
  b_.control = Control::Reset;
  b_.motion = Motion::Still;
  b_.velocity = {};
  b_.boost = 0.0f;
  resetPart_ = 0.0f;
  putBack_ = false;
}

// --- The whole ---

// cRider::putAt
void Riding::PutAt(Vec3 place, Vec3 direction, float height) {
  const Body old = b_;
  b_ = {};
  b_.boostBar = old.boostBar;
  rail_ = {};
  tricks_ = {};
  b_.goofy = b_.fakie = old.goofy;
  b_.control = old.control;
  GroundHit hit;
  if (NearestHit(ground_, place - kUp * 7000.0f, place + kUp * 200.0f, 7050.0f / 7200.0f, hit)) {
    place = hit.place;
    b_.patch = hit.patch;
    b_.kind = ground_.Patch(hit.patch).kind;
  } else {
    hit.normal = kUp;
  }
  b_.at.offset = place + kUp * height;
  const float heading = std::atan2(direction.y, direction.x);
  b_.at.y = {std::cos(heading), std::sin(heading), 0.0f};
  b_.at.x = Cross(b_.at.y, kUp);
  b_.at.z = kUp;
  const Vec3 axis = Cross(kUp, hit.normal);
  if (const float sine = Length(axis); sine > 0.001f) Turn(axis * (1.0f / sine), std::asin(std::min(sine, 1.0f)));
  b_.normal = b_.lastNormal = hit.normal;
  b_.slip = Normalised(Along(b_.at.y, b_.normal));
  b_.dig = Cross(b_.normal, b_.slip);
  const Surface& s = SurfaceOf(b_.kind);
  b_.depth1 = s.depth1 * abilities_.size;
  b_.depth3 = s.depth3 * abilities_.size;
  camera_.Snap();
  line_.Start(b_.at.offset * kMetres, b_.at.y);
  ResetBody();
}

void Riding::SetNow(const Body& body) {
  b_ = body;
  if (b_.motion == Motion::Air) flight_.Start(b_.at.offset, b_.velocity);
}

void Riding::Move() {
  if (b_.motion == Motion::Ground) {
    GroundStep();
  } else if (b_.motion == Motion::Air) {
    AirStep();
    AirResolve();
  } else if (b_.motion == Motion::Rail) {
    RailStep();
    RailResolve();
  } else if (b_.motion == Motion::Crash) {
    if (b_.crashGround) {
      CrashGroundStep();
    } else {
      flight_.Step(ground_, b_.at.offset, b_.velocity);
      if (flight_.Landing()) AlignTo(flight_.LandingNormal(), {}, flight_.Left() >= kStep ? 1.0f / flight_.Left() : 60.0f, Radians(380.0f));
    }
    CrashResolve();
  }
  ++step_;
}

// In the order of cRider's updateSplit1 to 12.
void Riding::Step(const online::RideInput& input) {
  noise_.happened = 0;
  UpdateTopSpeed();
  Steer(AskFrom(input));
  if ((b_.motion == Motion::Air || (b_.motion == Motion::Crash && !b_.crashGround)) && (flight_.Endless() || (flight_.Landing() && flight_.Left() > 45.0f))) StartReset();
  for (Slider* s : {&b_.lean, &b_.crouch, &b_.brake, &rail_.balance, &rail_.shown, &rail_.reach, &tricks_.windSpin, &tricks_.windFlip, &tricks_.tiltSide, &tricks_.tiltFront}) s->Step();
  if (b_.control == Control::Trick) {
    const float tip = TipOf();
    tricks_.tipped = Towards(tricks_.tipped, tip, std::abs(tricks_.tipped - tip) * 2.0f * kStep);
  }
  NewStep();
  Move();
  CountBoost();
  Animate();
  FollowRoute(step_ % 60 == 0);
  if (!line_.Line() && b_.motion == Motion::Ground && step_ - goodAt_ >= 60 && b_.kind != GroundKind::OffTrack && step_ - b_.groundedAt > 30) {
    goodPlace_ = nextPlace_;
    goodDirection_ = nextDirection_;
    nextPlace_ = b_.at.offset;
    nextDirection_ = Length(b_.velocity) > 200.0f ? b_.velocity : b_.at.y;
    goodAt_ = step_;
  }
  Show();
}

// The light the ground around them sends back (cRenderStateMan::update): the snow's under them while they ride, as it was
// while they are on a rail; in the air it goes towards full light, and near the end of a flight towards that of where they
// will land.
void Riding::LightUp() {
  constexpr float kOnGround = 0.9f, kInAir = 0.02f, kMostLanding = 0.1f, kTaken = 0.5f;  // of the difference, each step
  float target = 1.0f, part = kInAir;
  if (b_.motion == Motion::Rail) {
    target = std::max(sun_, 0.0f), part = 0.0f;
  } else if (b_.motion == Motion::Air || (b_.motion == Motion::Crash && !b_.crashGround)) {
    const float whole = flight_.Whole(), fades = std::min(std::max(whole * 0.5f, 2.0f), whole);
    if (flight_.Landing() && flight_.Left() < fades) {
      target = ground_.Sun(flight_.LandingPlace());
      part = std::clamp((fades - flight_.Left()) / std::max(fades, kStep), 0.0f, kMostLanding);
    }
  } else {
    target = ground_.Sun(b_.at.offset * kMetres), part = kOnGround;
  }
  if (sun_ < 0.0f) {
    sun_ = state_.sun = ground_.Sun(b_.at.offset * kMetres);
    return;
  }
  sun_ += (target - sun_) * part;
  state_.sun += (sun_ - state_.sun) * kTaken;
}

// The track they leave: between the corners of the board that stick out furthest to either side of the way they go
// (visualfx/boardtrailfx.cpp, cBoardTrailFX::shouldPlow and update). Somebody who lies in the snow leaves one as wide as
// they are, where the game takes it from their hands and feet.
online::Pressing Riding::Track() const {
  online::Pressing t;
  const bool lies = b_.motion == Motion::Crash && b_.crashGround;
  if (b_.motion != Motion::Ground && !lies) return t;
  switch (b_.kind) {
    case GroundKind::PackedSnow: case GroundKind::LooseSnow: case GroundKind::Powder: case GroundKind::DeepPowder:
    case GroundKind::Water: case GroundKind::Slush: case GroundKind::Sand: case GroundKind::OffTrack: break;
    default: return t;
  }
  constexpr float kHalfLength = 87.5f, kHalfWidth = 17.5f, kLying = 45.0f, kPushed = 2.9f;
  const Vec3 up = b_.normal, on = b_.at.offset - up * b_.snow;
  const Vec3 flat = b_.velocity - up * Dot(b_.velocity, up);
  const float speed = Length(b_.velocity);
  const Vec3 way = Normalised(Length(flat) > 1.0f ? flat : b_.slip), aside = Normalised(Cross(way, up));
  float left = 0.0f, right = 0.0f, leftAlong = 0.0f, rightAlong = 0.0f;
  if (lies) {
    left = -kLying, right = kLying;
  } else {
    const Board board = BoardNow();
    for (const Vec2 corner : {Vec2{1, 1}, Vec2{1, -1}, Vec2{-1, 1}, Vec2{-1, -1}}) {
      const Vec3 from = board.place + board.along * (kHalfLength * corner.x) + board.side * (kHalfWidth * corner.y) - on;
      const float across = Dot(from, aside);
      if (corner.x == 1.0f && corner.y == 1.0f) left = right = across, leftAlong = rightAlong = Dot(from, way);
      if (across < left) left = across, leftAlong = Dot(from, way);
      if (across > right) right = across, rightAlong = Dot(from, way);
    }
  }
  // The further the board is turned, up to half way across, the further back its edges cut.
  const float angle = std::atan2(std::abs(rightAlong), std::abs(right)) * 1.2732394f;  // 1 at 45 degrees
  const float pull = std::clamp(angle > 1.0f ? 2.0f - angle : angle, 0.0f, 1.0f) * std::min(speed * 0.0036f, 1.0f);
  const Vec3 middle = on + way * (pull * std::min(leftAlong, rightAlong));
  t.on = true;
  t.left = (middle + aside * left) * kMetres;
  t.right = (middle + aside * right) * kMetres;
  t.up = up;
  t.aside = kPushed * (std::abs(std::min(b_.snow, 0.0f)) + 10.0f) * kMetres;
  return t;
}

// Where a rider without bones is once they fall: lying on the snow, and rolling about the hips, which are lower the more
// they lie.
static online::Placement Fallen(const online::Placement& stood, float down, float tumble) {
  if (down <= 0.0f) return stood;
  const float angle = down * (1.5707963f + tumble), c = std::cos(angle), s = std::sin(angle);
  online::Placement p = stood;
  p.y = stood.y * c - stood.z * s;
  p.z = stood.z * c + stood.y * s;
  constexpr float kHips = 0.8f;
  p.offset = stood.offset + stood.z * (kHips + (0.35f - kHips) * down) - p.z * kHips;
  return p;
}

float JumpOf(Vec3 velocity, Vec3 normal) { return Dot(velocity, normal) * Length(Cross(Normalised(Cross(kUp, velocity)), normal)); }

void SeeFlight(const Flight& flight, Filmed& out) {
  out.landing = flight.Landing(), out.flight = flight.Whole(), out.flown = flight.Flown();
  out.landNormal = flight.LandingNormal(), out.landVelocity = flight.LandingVelocity();
}

// What the camera goes by.
Filmed Riding::Seen() const {
  Filmed f;
  Vec3 spine;
  HipsNow(f.hips, spine);
  f.at = b_.at, f.velocity = b_.velocity, f.normal = b_.normal, f.lastNormal = b_.lastNormal, f.pipeNormal = pipeNormal_;
  f.kind = b_.kind;
  f.motion = b_.motion == Motion::Air ? Filmed::Motion::Air : b_.motion == Motion::Rail ? Filmed::Motion::Rail : b_.motion == Motion::Crash ? Filmed::Motion::Crash : Filmed::Motion::Ground;
  f.slides = f.motion == Filmed::Motion::Crash && FallNow() != RideNoise::Fall::None;
  f.boost = b_.boost, f.crouch = b_.crouch.value, f.lean = b_.lean.value, f.jump = jumped_;
  SeeFlight(flight_, f);
  return f;
}

// What the picture needs, in metres.
void Riding::Show() {
  state_.board = Root();
  // The board carves beside the rider's way and rolls onto its edge (cRider::doLeanPoseAdjust).
  const float lean = std::copysign(std::max(std::abs(b_.lean.value) - std::abs(b_.brake.value) * 2.0f, 0.0f), b_.lean.value);
  const online::Placement root = state_.board;
  state_.board.x = Rotated(root.x, root.y, Radians(45.0f) * lean);
  state_.board.z = Rotated(root.z, root.y, Radians(45.0f) * lean);
  state_.board.offset = (root.offset + b_.dig * (45.0f * b_.lean.value * abilities_.size)) * kMetres;
  ShowBones();
  state_.pressing = Track();
  LightUp();
  state_.velocity = b_.velocity * kMetres;
  const std::shared_ptr<RideShow> show = scoring_.Show();
  show->boost = b_.boostBar;
  show->uberLeft = uberLeft_;
  show->boostComing = std::min(b_.boostBar + scoring_.Power(), 1.0f);
  show->backwards = b_.fakie != b_.goofy;
  state_.inAir = b_.motion == Motion::Air || (b_.motion == Motion::Crash && !b_.crashGround);
  state_.onRail = b_.motion == Motion::Rail;
  if (b_.motion == Motion::Crash) {
    const int since = step_ - b_.crashedAt;
    show->down = std::min(static_cast<float>(b_.upAt >= 0 ? b_.upAt - step_ : since) / 25.0f, 1.0f);
  }
  if (state_.bones.empty()) state_.board = Fallen(state_.board, show->down, b_.tumble);
  ShowNoise(*show);
  state_.details = show;
  state_.fade = b_.control == Control::Reset ? 1.0f - std::abs(resetPart_ * 2.0f - 1.0f) : 0.0f;

  camera_.Step(Seen());
  state_.camera = camera_.View();
}

// What the rider can be heard by (cGroundMotion::resolve). A rail, a fall and the air leave it as the ground had it.
void Riding::ShowNoise(RideShow& show) {
  RideNoise& n = noise_;
  n.pace = Length(b_.velocity);
  if (b_.motion == Motion::Ground) {
    n.speed = std::min(n.pace / 3333.3335f, 1.0f);
    n.edging = std::abs(b_.lean.value);
    n.braking = std::abs(b_.brake.value);
  }
  using On = RideNoise::On;
  n.on = b_.motion == Motion::Ground ? On::Ground : b_.motion == Motion::Rail ? On::Rail : b_.motion == Motion::Air ? On::Air : b_.motion == Motion::Crash ? On::Crash : On::None;
  n.kind = b_.kind;
  n.fall = FallNow();
  n.boosts = b_.boost > 0.0f;
  n.ubers = scoring_.Ubers();
  n.flight = n.flown = n.rises = 0.0f;
  if (b_.motion == Motion::Air) {
    n.flight = flight_.Landing() ? flight_.Whole() : 0.0f;
    n.flown = flight_.Whole() - flight_.Left();
    n.rises = std::max(b_.velocity.z, 0.0f) / 980.0f;
  }
  show.noise = n;
}

// The game's own controls on the pad it was made for, as it has them to begin with.
Ask AskFrom(const online::RideInput& in) {
  using enum online::PadButton;
  constexpr float kPulled = 0.4f;  // of a trigger
  Ask ask;
  ask.x = in.left.x, ask.y = in.left.y;
  ask.jump = in.Down(South);
  ask.boost = in.Down(West);
  ask.reset = in.Down(Back);
  ask.trickX = (in.Down(Right) ? 1.0f : 0.0f) - (in.Down(Left) ? 1.0f : 0.0f);
  ask.trickY = (in.Down(Up) ? 1.0f : 0.0f) - (in.Down(Down) ? 1.0f : 0.0f);
  if (in.Down(LeftShoulder)) ask.grips |= 1;
  if (in.leftTrigger > kPulled) ask.grips |= 2;
  if (in.Down(RightShoulder)) ask.grips |= 4;
  if (in.rightTrigger > kPulled) ask.grips |= 8;
  ask.phase = in.phase;
  return ask;
}

namespace {

class Ssx3Style final : public online::Style {
public:
  Ssx3Style(std::string filesDir, OnlineOptions options) : filesDir_(std::move(filesDir)), options_(std::move(options)) {}
  const char* GameId() const override { return "ssx3"; }
  double StepSeconds() const override { return 1.0 / 60.0; }
  double StartSeconds() const override { return 4.5; }  // a look around, then three that are counted

  std::unique_ptr<online::RideSounds> LoadSounds(std::string_view courseId, std::string_view characterId, std::string* error) const override {
    return MakeSounds(filesDir_, courseId, characterId, error);
  }

  std::unique_ptr<online::Hud> LoadHud(std::string* error) const override {
    std::array<std::vector<u8>, 4> files;
    constexpr std::array<const char*, 4> kPaths{"DATA/UI/OV.LUI", "DATA/UI/OV_1.SSH", "DATA/FONTS/HUDFONT.SFN", "DATA/FONTS/FEFONT.SFN"};
    for (size_t i = 0; i < files.size(); ++i) {
      if (platform::ReadFile(platform::JoinPath(filesDir_, kPaths[i]), files[i])) continue;
      if (error) *error = std::format("{} is missing", kPaths[i]);
      return nullptr;
    }
    const bool exact = std::any_of(options_.begin(), options_.end(), [](const auto& o) { return o.first == "time_milliseconds" && (o.second == "true" || o.second == "1"); });
    std::vector<u8> effects;
    (void)platform::ReadFile(platform::JoinPath(filesDir_, "DATA/TEXTURES/PARTICLE.SSH"), effects);
    return MakeHud({files[0], files[1], files[2], files[3], effects}, exact, error);
  }

  bool Do(std::string_view what, online::RideInput& in) const override {
    using enum online::PadButton;
    if (what == "grab2") in.leftTrigger = 1.0f;
    else if (what == "grab4") in.rightTrigger = 1.0f;
    else {
      constexpr std::pair<std::string_view, online::PadButton> kWords[] = {
          {"jump", South}, {"boost", West}, {"reset", Back}, {"spin-left", Left}, {"spin-right", Right},
          {"flip-forward", Up}, {"flip-back", Down}, {"grab1", LeftShoulder}, {"grab3", RightShoulder}};
      const auto* word = std::find_if(std::begin(kWords), std::end(kWords), [&](const auto& w) { return w.first == what; });
      if (word == std::end(kWords)) return false;
      in.Press(word->second);
    }
    return true;
  }
  std::unique_ptr<online::Rider> NewRider(const online::Ground& ground, const online::CourseRoute& route, std::shared_ptr<const online::Moves> moves, Vec3 start, Vec3 direction) const override {
    // Moves of this game are RiderMoves: its content makes no others.
    const bool ours = moves && std::string_view(moves->GameId()) == GameId();
    return std::make_unique<Riding>(ground, route, ours ? std::static_pointer_cast<const RiderMoves>(std::move(moves)) : nullptr, start, direction);
  }

private:
  std::string filesDir_;
  OnlineOptions options_;
};

}  // namespace

std::unique_ptr<online::Style> MakeOnlineStyle(std::string filesDir, OnlineOptions options) {
  return std::make_unique<Ssx3Style>(std::move(filesDir), std::move(options));
}

}  // namespace ssx::online::ssx3
