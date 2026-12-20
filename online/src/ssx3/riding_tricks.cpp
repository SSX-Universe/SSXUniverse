// Spins, flips and grabs, and the boost they earn. Ported from the decomp's ai/control/prewindcontrol.cpp (winding up),
// ai/control/spincontrol.cpp (turning and grabbing in the air), ai/ridercontrol.cpp (isChangeFakieAir), ai/riderevent.cpp
// and ai/rider.cpp (boost and ubers), with the grabs and ubers of be/all_in_one_be.cpp and be/beintbagt.cpp. What they are worth is
// in scoring.cpp.
//
// Not here yet: handplants and presses, and the small movements while a grab or uber is held.
#include "animator.h"
#include "riding.h"
#include "riding_math.h"

#include <array>

namespace ssx::online::ssx3 {
namespace {

// confman/cmphysics.h and ai/all_in_one_ai.cpp, by their names there.
constexpr float kMaxSpin = 7.0003848f, kMaxLateSpin = 4.4996614f, kMaxLateFlip = 2.99977445602417f, kMinSpin = 2.9995594f;
constexpr float kMinOutOf0 = 7.5002689f, kMinOutOf360 = 4.9999924f, kSpinDecay = 0.79995173f, kFlipDecay = 0.6399227976799011f;
constexpr float kStall = 2.0001318f, kLandSpinout = 0.75003803f, kWindUpRate = 5.0000272f, kWindDown = 0.0833337903f;
constexpr float kOutOf = Radians(45.0f), kIntoAbort = Radians(5.0f), kMostAdjust = Radians(100.0f), kMostForward = Radians(45.0f);
constexpr float kHalf = kPi, kFull = 2.0f * kPi, kNoDecay = 2.0f * kPi;
constexpr float kPaceOf = 0.14284929633140564f;  // an animation made for 7 radians a second
constexpr float kSettled = 0.3f;                 // seconds without the stick until a trick stops where it can

// The rate a spin or flip slows to over its last stretch, and how it eases off at the very end.
float Settling(float left, float rate) {
  const float t = left / kFull, slowest = t * kMinOutOf360 + (1.0f - t) * kMinOutOf0;
  rate = std::max(slowest, rate);
  return left <= kOutOf ? rate * (left / kOutOf * 0.8f + 0.2f) : rate;
}

Way WayOf(float flip, float spin) {
  const float angle = std::atan2(flip, spin), eighth = kPi / 8.0f;
  if (std::abs(angle) > 7 * eighth) return Way::SpinFront;
  if (angle > 5 * eighth) return Way::MistyFront;
  if (angle > 3 * eighth) return Way::FlipFront;
  if (angle > eighth) return Way::MistyBack;
  if (angle < -5 * eighth) return Way::RodeoFront;
  if (angle < -3 * eighth) return Way::FlipBack;
  if (angle < -eighth) return Way::RodeoBack;
  return Way::SpinBack;
}

Anim With(Anim first, Way way) { return After(first, static_cast<int>(way)); }

// cRider::snapAxisIncrement: to the nearest eighth of a turn.
void Snap(float& y, float& x, float least) {
  if (std::abs(x) <= least) x = 0.0f;
  if (std::abs(y) <= least) y = 0.0f;
  const float length = std::hypot(x, y);
  if (length == 0.0f) return;
  const float angle = std::round(std::atan2(y, x) / (kPi / 4.0f)) * (kPi / 4.0f);
  x = std::clamp(std::cos(angle) * length, -1.0f, 1.0f);
  y = std::clamp(std::sin(angle) * length, -1.0f, 1.0f);
  if (std::abs(x) < 0.001f) x = 0.0f;
  if (std::abs(y) < 0.001f) y = 0.0f;
}

// Which grab the held buttons make, in the order of Anim::Grab (config/INPUT.MAP's Trick1 to 15). -1 for none.
int GrabOf(u8 grips) {
  constexpr std::array<i8, 16> kGrabs{-1, 0, 1, 4, 2, 5, 7, 10, 3, 6, 8, 11, 9, 12, 13, 14};
  return kGrabs[grips & 15];
}
constexpr std::array<u8, 15> kGrabNames{4, 5, 6, 3, 7, 12, 9, 11, 17, 8, 16, 13, 10, 15, 14};  // where each is in the list of names; tweaks are 16 further on
constexpr float kUberLasts = 20.0f;  // seconds
constexpr int kMostUbers = 10;       // eUS_SuperUberMax

// The uber a rider does from a grab: its animation from Anim::Uber on, and its name.
struct UberTrick {
  int anim = -1, name = 0;
};
UberTrick UberOf(int who, int grab, bool second) {
  if (grab > 4 && grab != 9) return {};
  // Which of a grab's ubers are each rider's first and second (initDefaultUberVariants); the last is for everyone else.
  constexpr u8 kTheirs[10][6][2] = {
      {{1, 3}, {0, 2}, {0, 2}, {1, 2}, {0, 7}, {1, 3}}, {{0, 2}, {0, 2}, {1, 3}, {0, 3}, {1, 2}, {0, 9}},
      {{1, 3}, {1, 3}, {0, 2}, {0, 2}, {0, 8}, {1, 3}}, {{1, 2}, {0, 3}, {0, 3}, {1, 2}, {0, 2}, {1, 6}},
      {{1, 3}, {1, 2}, {0, 2}, {1, 2}, {1, 10}, {1, 3}}, {{0, 2}, {0, 3}, {0, 2}, {0, 2}, {0, 3}, {1, 7}},
      {{0, 2}, {0, 2}, {1, 3}, {0, 3}, {1, 2}, {0, 8}}, {{1, 3}, {1, 2}, {0, 2}, {1, 3}, {0, 9}, {0, 2}},
      {{1, 3}, {1, 2}, {0, 3}, {1, 2}, {0, 3}, {0, 10}}, {{0, 2}, {1, 3}, {0, 3}, {1, 3}, {1, 6}, {1, 2}}};
  constexpr std::array<int, 6> kFamily{1, 2, 3, 0, 4, 5}, kNames{47, 53, 35, 41, 65, 59}, kOrder{0, 3, 1, 4, 2, 5};
  const size_t from = grab == 9 ? 5 : static_cast<size_t>(grab);
  const int which = kTheirs[who >= 0 && who < 9 ? who : 9][from][second ? 1 : 0];
  if (which >= 6) return from == 4 ? UberTrick{41 + which - 6, 71 + which - 6} : UberTrick{36 + which - 6, 76 + which - 6};
  return {kFamily[from] * 6 + kOrder[static_cast<size_t>(which)], kNames[from] + which};
}

float Sign(float v) { return v > 0.0f ? 1.0f : v < 0.0f ? -1.0f : 0.0f; }

}  // namespace

// --- Winding up ---

// cPrewindControl::update, while the jump is held: the way the rider will spin or flip.
void Riding::SteerWindUp(float turn, float flip, float spin) {
  const bool rail = rail_.stance != Stance::None;
  const auto stay = [&] {
    tricks_.windSpin.To(0.0f, kWindDown);
    tricks_.windFlip.To(0.0f, kWindDown);
  };
  if (BodyKind() == AnimKind::Land) {
    if (rail) Balance(turn);
    else LeanTo(turn);
    stay();
    return;
  }
  if (TurningRound()) {
    LeanTo(0.0f);
    stay();
    return;
  }
  if (!rail && tricks_.spinSpeed == 0.0f && b_.motion == Motion::Ground && TurnRound()) {
    PlayIfNew(static_cast<int>(Anim::ChangeFakie));
    return;
  }
  const auto whole = [](float v) { return std::abs(v) > 0.2f ? Sign(v) : 0.0f; };
  spin = whole(spin), flip = whole(flip);
  tricks_.windSpin.To(spin, kWindUpRate * std::abs(spin - tricks_.windSpin.value) * kStep);
  tricks_.windFlip.To(flip, kWindUpRate * std::abs(flip - tricks_.windFlip.value) * kStep);
  if (rail) Balance(turn);
  else LeanTo(turn);
  PlayWound(false);
}

// The jump is let go: off they go, turning as they wound up for.
void Riding::LetGo() {
  Snap(tricks_.windFlip.value, tricks_.windSpin.value, 0.2f);
  if (rail_.stance == Stance::Front || rail_.stance == Stance::Back) FaceBody(b_.fakie, 0.0f);
  PlayWound(true);
  rail_.stance = Stance::None;
  if (b_.motion != Motion::Air) {
    if (b_.motion == Motion::Rail) b_.slip = Normalised(Along(b_.at.y, b_.normal));
    Jump(b_.crouch.value);
    ToAir();
  }
  LeanTo(0.0f);
  CrouchAndBrake(0.0f, 0.0f);
  BeginTrick();
}

// cPrewindControl::setupPrewind, with its tables.
void Riding::PlayWound(bool into) {
  if (!figure_) return;
  const float spin = tricks_.windSpin.value, flip = tricks_.windFlip.value;
  const bool front = rail_.stance == Stance::Front, back = rail_.stance == Stance::Back;
  Anim anim;
  if (spin == 0.0f && flip == 0.0f) {
    anim = front ? (into ? Anim::FrontInto : Anim::FrontWindUp) : back ? (into ? Anim::BackInto : Anim::BackWindUp) : into ? Anim::IntoAir : Anim::WindUp;
  } else {
    const Way way = WayOf(flip, b_.fakie ? -spin : spin);
    constexpr std::array<int, 8> kFour{0, 0, 2, 1, 0, 3, 1, 1};  // a spin to the front, to the back, a flip back and one forward
    const int four = kFour[static_cast<size_t>(way)];
    if (front) anim = After(into ? Anim::FrontInto : Anim::FrontWindUp, 1 + four);
    else if (back) anim = After(into ? Anim::BackInto : Anim::BackWindUp, 1 + (four >= 2 ? 5 - four : four));
    else if (rail_.stance != Stance::None && !into && (way == Way::SpinFront || way == Way::SpinBack || way == Way::FlipBack || way == Way::FlipFront)) anim = After(Anim::RailWindUp, four);
    else anim = With(into ? Anim::IntoWays : Anim::WindUpWays, way);
  }
  PlayIfNew(static_cast<int>(anim));
}

// --- In the air ---

// cSpinControl::gainFocus
void Riding::BeginTrick() {
  const float spin = tricks_.windSpin.value, flip = tricks_.windFlip.value;
  tricks_ = {.windSpin = tricks_.windSpin, .windFlip = tricks_.windFlip, .tiltSide = tricks_.tiltSide, .tiltFront = tricks_.tiltFront};
  b_.control = Control::Trick;
  if (spin == 0.0f && flip == 0.0f) return;
  tricks_.turn = Tricks::Turn::Into;
  tricks_.stick = Tricks::Stick::Spin;
  const float wound = std::max(std::abs(spin), std::abs(flip)), fastest = std::max(wound * kMaxSpin, kMaxLateSpin);
  if (spin != 0.0f) tricks_.spinSpeed = tricks_.mostSpin = fastest;
  if (flip != 0.0f) tricks_.flipSpeed = tricks_.mostFlip = fastest * (2.0f / 3.0f);
  tricks_.tipped = TipOf();
  WantTurns(flip, spin);
  if (figure_) SetBodyPace((abilities_.spin * 0.5002591609954834f + 1.0f) * std::max(tricks_.flipSpeed, tricks_.spinSpeed) * kPaceOf);
}

// cSpinControl::loseFocus: the rider is now turned as the trick had turned them.
void Riding::EndTrick() {
  if (b_.control != Control::Trick) return;
  b_.at = ToPlacement(SpunPose());
  b_.control = Control::Air;
  tricks_.windSpin = tricks_.windFlip = {};
  tricks_.tiltFront.To(0.0f, kStep);
  tricks_.tiltSide.To(0.0f, kStep);
  const float left = tricks_.spinSpeed * kLandSpinout;
  tricks_.spinSpeed = left > Radians(270.0f) ? Radians(450.0f) : left > Radians(180.0f) ? Radians(270.0f) : left > 0.0f ? Radians(90.0f) : 0.0f;
  if (tricks_.spin > tricks_.wantSpin) tricks_.spinSpeed = -tricks_.spinSpeed;
  tricks_.flipSpeed = 0.0f;
  tricks_.doneSpin = tricks_.doneFlip = tricks_.adjustSpin = tricks_.adjustFlip = 0.0f;
}

// cSpinControl::initDesSpin: half a turn, or a whole flip, the way they point.
void Riding::WantTurns(float flip, float spin) {
  Tricks& t = tricks_;
  t.wantSpin = Sign(spin) * kHalf;
  t.wantFlip = Sign(flip) * kFull;
  t.spin += t.adjustSpin;
  t.flip += t.adjustFlip;
  t.doneSpin += t.adjustSpin;
  t.doneFlip += t.adjustFlip;
  t.adjustSpin = t.adjustFlip = 0.0f;
}

// cSpinControl::calcFlipAxisWeight: how far a flip's axis is tipped over to that of a roll, most with both as fast.
float Riding::TipOf() const {
  constexpr float kStart = 0.3f;
  const float speed = std::hypot(tricks_.spinSpeed, tricks_.flipSpeed) * kPaceOf;
  const float angle = std::atan2(std::abs(tricks_.flipSpeed), std::abs(tricks_.spinSpeed));
  return std::clamp(speed - kStart, 0.0f, 1.0f - kStart) / (1.0f - kStart) * (1.0f - std::abs(angle - kPi / 4.0f) / (kPi / 4.0f));
}

// cSpinControl::applyFlipSpinAngle: turned about the hips.
ssx3::Pose Riding::SpunPose() const {
  ssx3::Pose at = ToPose(b_.at);
  const Tricks& t = tricks_;
  const float spin = t.doneSpin + t.adjustSpin, flip = t.doneFlip + t.adjustFlip;
  if (b_.control != Control::Trick || (spin == 0.0f && flip == 0.0f)) return at;
  const Vec3 hips = HipsFromBoard(), axis = Normalised(Vec3{0, 1, 0} * t.tipped - Vec3{1, 0, 0} * (1.0f - t.tipped));
  at.place = at.Point(hips);
  at.turn = (at.turn * Quat::About({0, 0, 1}, -spin) * Quat::About(axis, flip)).Unit();
  at.place = at.Point(hips * -1.0f);
  return at;
}

online::Placement Riding::Root() const { return b_.control == Control::Trick ? ToPlacement(SpunPose()) : b_.at; }

// cRider::isChangeFakieAir: who comes down backwards turns round to ride the other way.
bool Riding::TurnRoundInAir() {
  if (!flight_.Landing()) return false;
  const online::Placement at = Root();
  const bool bad = ground_.Patch(flight_.LandingPatch()).resets || ground_.Patch(flight_.LandingPatch()).kind == GroundKind::Hazard;
  const Vec3 normal = bad ? at.z : flight_.LandingNormal(), velocity = bad ? b_.velocity : flight_.LandingVelocity();
  if (Dot(at.z, normal) < 0.0f || Dot(at.y, b_.velocity) > 10.0f * kKmh || Dot(at.y, normal) > 0.9f) return false;
  if (Dot(Normalised(Along(at.y, normal)), Normalised(Along(velocity, normal))) >= 0.0f) return false;
  Vec3 hips = HipsFromBoard();
  hips.z = 0.0f;
  b_.at.offset = b_.at.offset + (b_.at.x * hips.x + b_.at.y * hips.y) * 2.0f;
  SwapStance();  // the trick's spin makes the half turn
  flight_.Start(b_.at.offset, b_.velocity);
  Tricks& t = tricks_;
  t.doneSpin = std::remainder(t.doneSpin + kPi, kFull);
  t.doneFlip = -t.doneFlip;
  t.adjustFlip = -t.adjustFlip;
  t.flip = -t.flip;
  t.wantFlip = -t.wantFlip;
  PlayIfNew(static_cast<int>(Anim::SwitchInAir));
  return true;
}

// cSpinControl::update. `adjustX` and `adjustY` tilt the rider, `spin` and `flip` start whole turns.
void Riding::SteerTrick(const Ask& input, float adjustX, float adjustY, float flip, float spin) {
  using Turn = Tricks::Turn;
  using Stick = Tricks::Stick;
  Tricks& t = tricks_;
  if (t.stick != Stick::Adjust && t.stick != Stick::Spin && (spin != 0.0f || flip != 0.0f)) t.stick = Stick::Adjust;
  if (t.stick == Stick::Spin) {  // the stick that tilts goes on with a spin too, until it is let go for a while
    if (adjustX == 0.0f && adjustY == 0.0f && t.letGo > kSettled) t.stick = Stick::Adjust;
    if (spin == 0.0f) spin = adjustX;
    if (flip == 0.0f) flip = adjustY;
    adjustX = adjustY = 0.0f;
  }
  const bool grabbing = SteerGrab(GrabOf(input.grips), input.boost);
  if (!grabbing && t.stick == Stick::None) t.stick = Stick::Adjust;
  SetBoost(false);

  const Turn before = t.turn;
  const bool swapping = TurningRound();
  if (grabbing) {
    adjustX = adjustY = 0.0f;
    if (t.stick == Stick::Adjust) t.stick = Stick::None;
  } else if (t.turn == Turn::None && !swapping && !TurnRoundInAir() && (spin != 0.0f || flip != 0.0f)) {
    Snap(flip, spin, 0.0f);
    WantTurns(flip, spin);
    t.totalSpin = t.totalFlip = 0.0f;
    t.mostSpin = t.spinSpeed = kMaxLateSpin;
    t.mostFlip = t.flipSpeed = kMaxLateFlip;
    t.turn = Turn::Into;
    scoring_.TurnLate(b_.fakie != b_.goofy);
  }

  if (t.turn == Turn::Into) {
    if (t.wantSpin == 0.0f && t.wantFlip == 0.0f) {  // called off: back to where it began
      spin = flip = 0.0f;
      if (t.spin == 0.0f && t.flip == 0.0f) t.turn = Turn::None;
    } else if (std::abs(t.spin - t.wantSpin) < kHalf - kIntoAbort && std::abs(t.flip - t.wantFlip) < kFull - kIntoAbort) {
      t.turn = Turn::Going;
    } else if (spin == 0.0f && flip == 0.0f) {
      t.wantSpin = t.wantFlip = 0.0f;
    }
  } else if (t.turn == Turn::Going) {
    if (spin == 0.0f && flip == 0.0f) {
      t.letGo += kStep;
      const auto sooner = [](float want, float now, float part) { return std::abs(want - now) > part ? want + (want < 0.0f ? part : -part) : want; };
      const float wantSpin = sooner(t.wantSpin, t.spin, kHalf), wantFlip = sooner(t.wantFlip, t.flip, kFull);
      float close = 0.0f;
      if (t.letGo > kSettled) t.wantSpin = wantSpin, t.wantFlip = wantFlip, close = kOutOf;
      if (std::abs(wantSpin - t.spin) <= close && std::abs(wantFlip - t.flip) <= close) t.turn = Turn::OutOf;
    } else {
      t.letGo = 0.0f;
      t.spinHeld = spin == 0.0f ? 0.0f : t.spinHeld + kStep;
      t.flipHeld = flip == 0.0f ? 0.0f : t.flipHeld + kStep;
      // Held on, another half turn or flip follows, slower after the first.
      const auto more = [&](float& want, float now, float held, float stick, float part, float& most, float decay) {
        if (std::abs(now - want) > kOutOf || held <= (want == 0.0f ? 0.2f : 0.0f)) return;
        if (want == 0.0f) t.partly = true;
        want += (want == 0.0f ? stick : want) < 0.0f ? -part : part;
        if (std::abs(want) > kNoDecay) most = std::max(most * decay, kMinSpin);
      };
      more(t.wantSpin, t.spin, t.spinHeld, spin, kHalf, t.mostSpin, kSpinDecay);
      more(t.wantFlip, t.flip, t.flipHeld, flip, kFull, t.mostFlip, kFlipDecay);
      if (grabbing) t.partly = true;
    }
  } else if (t.turn == Turn::OutOf) {
    t.stick = Stick::Adjust;
    spin = flip = 0.0f;
    if (t.spin == t.wantSpin && t.flip == t.wantFlip) {
      t.turn = Turn::None;
      t.spin = t.flip = t.wantSpin = t.wantFlip = 0.0f;
      t.partly = false;
    } else if (!grabbing && !swapping) {
      TurnRoundInAir();
    } else if (t.flip * adjustY < 0.0f && t.wantFlip != t.flip) {
      adjustY = -adjustY;
    }
  }

  t.pullSpin = spin, t.pullFlip = flip;
  const float skill = abilities_.spin * 0.5002591609954834f + 1.0f, stall = kStall / (abilities_.spin * 0.349495530128479f + 1.0f);
  const auto pace = [&](float now, float want, float stick, float other, float most) {
    if (want == now) return 0.0f;
    if (stick * want < 0.0f) return std::min(most, stall);  // pulled the other way
    if (stick != 0.0f) return most * skill;
    const float left = std::abs(now - want);
    if (other == 0.0f) return Settling(left, most) * skill;
    return (left <= kOutOf ? most * (left / kOutOf * 0.8f + 0.2f) : most) * skill;
  };
  t.spinSpeed = pace(t.spin, t.wantSpin, spin, flip, t.mostSpin);
  t.flipSpeed = pace(t.flip, t.wantFlip, flip, spin, t.mostFlip);

  const float startSpin = t.spin, startFlip = t.flip;
  const auto turn = [](float stick, float most, float rate, float& adjusted, float& now, float want, float speed, float& done) {
    if (std::abs(stick) < 0.2f) stick = 0.0f;
    const float was = adjusted, target = stick < 0.0f ? -kMostAdjust : stick > 0.0f ? most : was;
    adjusted = Towards(was, target, (std::abs(stick) * 0.5f + 0.5f) * std::clamp(std::abs(target - was) * 10.0f / kMostAdjust, 0.1f, 1.0f) * rate);
    if (now < want) now = std::min(want, now + adjusted - was);
    else if (now > want) now = std::max(want, now + adjusted - was);
    const float old = now;
    now = Towards(now, want, speed * kStep);
    done += now - old;
  };
  turn(adjustX, kMostAdjust, 0.04999711737036705f, t.adjustSpin, t.spin, t.wantSpin, t.spinSpeed, t.doneSpin);
  turn(adjustY, kMostForward, 0.05000609531998634f, t.adjustFlip, t.flip, t.wantFlip, t.flipSpeed, t.doneFlip);
  t.totalSpin += t.spin - startSpin;
  t.totalFlip += t.flip - startFlip;
  scoring_.Turned(t.totalSpin, t.totalFlip);
  t.tiltSide.To(t.adjustSpin / kMostAdjust, 1.0f / 6.0f);
  t.tiltFront.To(t.adjustFlip / kMostAdjust, 1.0f / 6.0f);
  if (figure_ && !grabbing && !TurningRound()) TrickBody(before, flip, spin);
}

// What the body does in all that (the second half of cSpinControl::update).
void Riding::TrickBody(Tricks::Turn before, float flip, float spin) {
  using Turn = Tricks::Turn;
  const Tricks& t = tricks_;
  const Anim now = static_cast<Anim>(BodyAnim());
  const float skill = abilities_.spin * 0.5002591609954834f + 1.0f, side = b_.fakie ? -1.0f : 1.0f;
  Anim anim = now;
  float speed = 1.0f;
  if (t.adjustSpin != 0.0f || t.adjustFlip != 0.0f) {
    if (BodyKind() != AnimKind::IntoAir) anim = With(Anim::Adjust, WayOf(t.tiltFront.value, t.tiltSide.value * side));
  } else if (before == Turn::None && (t.turn == Turn::Into || t.turn == Turn::Going)) {
    anim = With(Anim::IntoWays, WayOf(flip, spin * side));
    speed = skill * std::max(t.flipSpeed, t.spinSpeed) * kPaceOf;
  } else if (t.turn == Turn::Into && t.wantSpin == 0.0f && t.wantFlip == 0.0f) {
    anim = Anim::Air;
  } else if (t.turn == Turn::Going) {
    if (t.partly && BodyKind() == AnimKind::Air && !(t.spin == t.wantSpin && t.flip == t.wantFlip) && (BodyEnded() || anim == Anim::Air)) {
      constexpr std::array<Way, 8> kTurns{Way::MistyFront, Way::RodeoFront, Way::RodeoFront, Way::RodeoBack, Way::MistyFront, Way::MistyBack, Way::MistyBack, Way::RodeoBack};
      anim = With(Anim::TurnWays, kTurns[static_cast<size_t>(WayOf(Sign(t.wantFlip - t.flip), Sign(t.wantSpin - t.spin) * side))]);
    }
  } else if (before != Turn::OutOf && t.turn == Turn::OutOf) {
    if (now >= Anim::IntoWays && now <= Anim::IntoLast) anim = After(Anim::OutWays, Between(Anim::IntoWays, now));
    else if (now >= Anim::TurnWays && now <= Anim::TurnLast) anim = After(Anim::OutWays, Between(Anim::TurnWays, now));
    else if (now > Anim::FrontInto && now <= Anim::BackIntoLast && now != Anim::BackInto) {
      const bool back = now > Anim::BackInto;
      constexpr std::array<Way, 4> kWays{Way::SpinFront, Way::SpinBack, Way::FlipBack, Way::FlipFront};
      const Way way = kWays[static_cast<size_t>(Between(back ? Anim::BackInto : Anim::FrontInto, now) - 1)];
      anim = With(Anim::OutWays, back && way == Way::FlipBack ? Way::FlipFront : way);
    } else {
      anim = Anim::Air;
    }
    if (anim == now) return;
    // As fast as the rest of the turn takes.
    const auto time = [](float left, float most) { return left / std::max(left / kFull * kMinOutOf360 + (1.0f - left / kFull) * kMinOutOf0, most); };
    const float seconds = std::max(time(std::abs(t.spin - t.wantSpin), t.mostSpin), time(std::abs(t.flip - t.wantFlip), t.mostFlip)) / skill;
    speed = seconds > 0.001f ? std::min(BodyLength(static_cast<int>(anim)) / seconds, 2.0f) : 2.0f;
  } else if (flight_.Landing()) {
    const float left = flight_.Left(), length = BodyLength(static_cast<int>(Anim::OutOfAir));
    if (anim == Anim::Air && length >= left) {
      anim = Anim::OutOfAir;
      speed = left > 0.001f ? std::min(length / left, 2.0f) : 1.0f;
    } else if (anim == Anim::OutOfAir && length < left) {
      anim = Anim::Air;
    }
  }
  if (anim != now) PlayBody(static_cast<int>(anim), speed);
}

// cSpinControl::isGrabPlaying: reach for the board, hold on, let go; and the same for a tweak of it. True while a hand is out.
bool Riding::SteerGrab(int grab, bool tweak) {
  if (!figure_) return false;
  using Grab = Tricks::Grab;
  Tricks& t = tricks_;
  const float speed = abilities_.trick * 0.29988325f + 1.0f;
  const auto play = [&](Anim first) { PlayBody(static_cast<int>(After(first, t.grab)), speed); };
  const auto uber = [&] { return UberOf(Who(), t.grab, uber_ >= kMostUbers / 2); };
  const auto name = [&] { return kGrabNames[static_cast<size_t>(t.grab)]; };
  // What the tweak that plays is called: the plain one, or an uber.
  const auto tweaked = [&] { return BodyKind() == AnimKind::Uber ? uber().name : name() + 16; };
  if (t.grabbing == Grab::Reach) {
    if (grab == -1) {
      if (t.grab != -1) {
        PlayBody(static_cast<int>(Anim::Air), 1.0f);
        t.grab = -1;
      }
    } else if (t.grab != grab) {
      t.grab = grab;
      play(Anim::Grab);
    } else if (BodyPassed(0)) {
      t.grabbing = Grab::Close;
    }
  }
  if (t.grabbing == Grab::Close && BodyPassed(1)) {
    scoring_.Hold(name());
    SetBodyPace(0.0f);
    t.grabbing = Grab::Hold;
  }
  if (t.grabbing == Grab::Hold) {
    if (grab != t.grab) {
      scoring_.Release(name());
      SetBodyPace(speed);
      t.grabbing = Grab::Over;
    } else if (tweak) {
      if (uberLeft_ > 0.0f && uber().anim >= 0) PlayBody(static_cast<int>(After(Anim::Uber, uber().anim)), speed);
      else play(Anim::Tweak);
      Heard(RideNoise::Tweaks);
      t.grabbing = Grab::TweakClose;
    }
  }
  if (t.grabbing == Grab::TweakClose) {
    if (grab == t.grab && tweak && BodyPassed(1)) {
      scoring_.Hold(tweaked());
      SetBodyPace(0.0f);
      t.grabbing = Grab::TweakHold;
    } else if (BodyPassed(1) || BodyPassed(2) || BodyPassed(3)) {
      scoring_.Hold(tweaked());
      scoring_.Release(tweaked());
      t.grabbing = Grab::Over;
    }
  }
  if (t.grabbing == Grab::TweakHold && (grab != t.grab || !tweak)) {
    scoring_.Release(tweaked());
    SetBodyPace(speed);
    t.grabbing = Grab::Over;
  }
  const AnimKind kind = BodyKind();
  if (t.grabbing == Grab::Over && (kind == AnimKind::Air || BodyPassed(3))) {
    if (kind == AnimKind::Uber && tweak && grab != -1 && (t.grab = grab, uber().anim >= 0)) {  // one uber after the other
      PlayBody(static_cast<int>(After(Anim::Uber, uber().anim)), speed);
      t.grabbing = Grab::TweakClose;
    } else {
      t.grabbing = Grab::Reach;
      t.grab = -1;
    }
  }
  return kind == AnimKind::Grab || kind == AnimKind::Tweak || kind == AnimKind::Uber;
}

// Whether a hand holds the board, or is on its way: no way to land.
bool Riding::HandsFull() const {
  const AnimKind kind = BodyKind();
  return !BodyPassed(2) && (kind == AnimKind::Tweak || kind == AnimKind::Uber || (kind == AnimKind::Grab && BodyPassed(0)));
}

// --- What tricks earn ---

// cRider::flagEventBoostPowerUp: a bar that becomes full gives a while to do ubers in.
void Riding::PowerUp(float amount) {
  if (amount == 0.0f) return;
  Heard(RideNoise::Earns);
  b_.boostBar = std::clamp(b_.boostBar + amount, 0.0f, 1.0f);
  if (b_.boostBar == 1.0f && amount > 0.0f) {
    uber_ = std::max(uber_, 1);
    if (uber_ < kMostUbers) uberLeft_ = std::max(uberLeft_, kUberLasts);
  } else if (amount < 0.0f && uber_ < kMostUbers) {
    uberLeft_ = 0.0f;
  }
}

// cRider::flagEventLand: every uber they land lights another letter; with all of them boost doesn't run out for a minute.
void Riding::Landed(Stance stance) {
  if (b_.motion == Motion::Air) Heard(RideNoise::Lands);
  const int before = scoring_.Ubers();
  const bool pipe = stance == Stance::None && b_.normal.z < 0.7f;
  const float earned = scoring_.Land(b_.fakie != b_.goofy, pipe, static_cast<int>(stance), b_.goofy);
  if (const int landed = scoring_.Ubers() - before; landed > 0 && uber_ < kMostUbers) {
    uber_ = std::min(uber_ + landed, kMostUbers);
    if (uber_ == kMostUbers) uberLeft_ = 60.0f;
  }
  PowerUp(earned);
}

// cRider::updateBoost, cRiderMetrix::update: the bar leaks, time for ubers passes, and what goes on adds up.
void Riding::CountBoost() {
  constexpr float kLeak = 0.005f;
  if (uberLeft_ > 0.0f && !(b_.motion == Motion::Air && uberLeft_ <= kStep)) uberLeft_ = std::max(uberLeft_ - kStep, 0.0f);
  if (uber_ == kMostUbers) {
    b_.boostBar = 1.0f;
    if (uberLeft_ == 0.0f) uber_ = kMostUbers / 2, uberLeft_ = kUberLasts;
  } else if (b_.control != Control::Gate) {
    b_.boostBar = std::max(b_.boostBar - kLeak * kStep, 0.0f);
  }
  const Tricks& t = tricks_;
  const auto sign = [](float v) { return v > 0.0f ? 1.0f : v < 0.0f ? -1.0f : 0.0f; };
  Scoring::Now now{.speed = Length(b_.velocity), .upsideDown = Root().z.z < 0.0f, .onGround = b_.motion == Motion::Ground, .windingUp = b_.control == Control::WindUp};
  if (b_.control == Control::Crash && !GettingUp()) now.recovered = b_.recovered;
  if (b_.control == Control::Trick && (t.spin != 0.0f || t.flip != 0.0f)) {
    now.turning = true;
    now.turnWay = std::atan2(sign(t.flip), sign(t.spin));
    now.pulling = t.pullSpin != 0.0f || t.pullFlip != 0.0f;
    now.stickWay = std::atan2(t.pullFlip, t.pullSpin);
    now.inverted = std::max(std::abs(std::remainder(t.flip, kFull)) / kPi - 0.5f, 0.0f) * 2.0f;
    const float side = std::abs(std::remainder(t.spin, kFull)) * 2.0f / kPi;
    now.offAxis = std::max((side > 1.0f ? 2.0f - side : side) - 0.25f, 0.0f) / 0.75f;
  }
  now.boost = b_.boostBar;
  now.uber = uber_;
  now.uberLeft = uberLeft_;
  scoring_.Step(now);
}

}  // namespace ssx::online::ssx3
