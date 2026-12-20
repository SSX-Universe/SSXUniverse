// What a rider's body does while they ride: which animation plays, and where that puts the bones. Ported from the decomp's
// ai/control/ (which animation), ai/rider.cpp (updateSkeleton, updateAnimSpeeds) and ai/motion/groundmotion.cpp (knees, and
// how the board lies on the snow).
#include "animator.h"
#include "riding.h"
#include "riding_math.h"
#include "surfaces.h"

#include <algorithm>
#include <cmath>

namespace ssx::games::ssx3 {
namespace {

constexpr float kFollow = 1.0f / 30.0f;  // how fast the body follows the board's lean, per step
constexpr Graph kPowderTilt{{{{0.0f, 0.2f}, {40.5176f, 0.805553f}, {50.9451f, 0.356078f}, {120.0f, 0.250163f}}}};

bool Powder(GroundKind k) { return k == GroundKind::Powder || k == GroundKind::DeepPowder; }

// Which of the ten ways down a hit throws a rider (playWipeoutHitTransitionAnim), from GroundRollRight on.
int WayDown(Anim hit) {
  constexpr std::array<int, 10> kWays{0, 1, 2, 6, 4, 5, 8, 9, 3, 7};
  if (hit >= Anim::HitLeft && hit <= Anim::AirHitFrontBackDown) return kWays[static_cast<size_t>(Between(Anim::HitLeft, hit) % 10)];
  switch (hit) {
    case Anim::OnHead: return 2;
    case Anim::OnFeetCart: return 4;
    case Anim::TiltedBack: return 7;
    case Anim::OnFeetBack: return 9;
    case Anim::OnBack: return 8;
    case Anim::OnLeft: return 1;
    case Anim::OnRight: return 0;
    default: return 6;
  }
}

}  // namespace

// The rest of a rider who has a figure.
struct Riding::Figure {
  explicit Figure(std::shared_ptr<const RiderMoves> m) : moves(std::move(m)), anim(*moves) {}

  std::shared_ptr<const RiderMoves> moves;
  Animator anim;
  Slider lean, knee, flat, tilt;  // what the animations lean by; the knees (cm); how flat the board lies on the snow; leaning back in powder
  float onBoard = 1.0f;           // how much the feet are held on the board
  Vec3 ground{0, 0, 1};           // which way up it is, evened out
  float chatterTurn = 0.0f, chatter = 0.0f;
  float rise = 0.0f;  // how far the rider went up in this step, off the ground's plane
  bool animated = false;
  std::vector<ssx3::Pose> placed;  // the bones, in centimetres

  enum class Fall { Thrown, Air, Ground, Up, Stuck };
  Fall fall = Fall::Thrown;
  int way = 0;
  float spin = 0.0f;  // radians a second
  bool landed = false;
  Vec3 landedAt;      // how fast, as it met the ground
  Quat hipsBefore;
  float partBefore = 0.0f;

  Quat Hips() const { return moves->hips >= 0 && !placed.empty() ? placed[static_cast<size_t>(moves->hips)].turn : Quat{}; }
};

Riding::~Riding() = default;

Riding::Riding(const online::Ground& ground, const online::CourseRoute& route, std::shared_ptr<const RiderMoves> moves, Vec3 start, Vec3 direction)
    : ground_(ground), route_(route), line_(route.lines) {
  if (moves) {
    figure_ = std::make_unique<Figure>(std::move(moves));
    abilities_.size = figure_->moves->size;
    b_.goofy = figure_->moves->goofy;
  }
  // Tall riders stand a little further forward (cRider::getStartGateHorizOffset).
  PutAt(start * 100.0f + Normalised(direction) * ((abilities_.size - 1.0f) * 90.0f), direction, 0.0f);
  goodPlace_ = nextPlace_ = b_.at.offset;
  goodDirection_ = nextDirection_ = b_.at.y;
  Animate();
  Show();
}

// As everyone on the course sees the same ride, what the game leaves to chance goes by the step here.
int Riding::OneOf(int count) const {
  u32 x = static_cast<u32>(step_) * 2654435761u + 12345u;
  x ^= x >> 15;
  x *= 2246822519u;
  x ^= x >> 13;
  return static_cast<int>(x % static_cast<u32>(count));
}

void Riding::ResetBody() {
  if (!figure_) return;
  Figure& f = *figure_;
  f.lean = f.knee = f.flat = f.tilt = {};
  f.onBoard = 1.0f;
  f.ground = b_.normal;
  f.chatterTurn = f.chatter = f.rise = 0.0f;
  f.anim.Reset(b_.fakie);
  f.anim.Play(Anim::Cruise);
}

void Riding::BodyMet() {
  if (figure_) figure_->ground = b_.normal;
}

void Riding::BodyRose(Vec3 by) {
  if (figure_) figure_->rise = Dot(by, figure_->ground);
}

void Riding::BodyTurnedRound() {
  if (!figure_) return;
  for (Slider* s : {&figure_->lean, &figure_->tilt}) s->value = -s->value, s->target = -s->target;
  figure_->anim.TurnRound(b_.fakie);
}

void Riding::PlayLanding(bool turned, float closing) {
  const bool hard = closing < -80.0f * kKmh;
  if (hard) tricks_.spinSpeed = 0.0f;
  if (!figure_) return;
  if (turned) figure_->anim.Play(hard ? Anim::LandFakieHard : Anim::LandFakie);
  else if (!hard && std::abs(tricks_.spinSpeed) > kPi) figure_->anim.Play(tricks_.spinSpeed < 0.0f ? Anim::LandSpinLeft : Anim::LandSpinRight);
  else figure_->anim.Play(hard ? Anim::LandHard : closing < -45.0f * kKmh ? Anim::LandMedium : Anim::Land);
}

// cCruiseControl::update, from the choice of the animation on. `turn` and `crouch` are the stick's.
void Riding::CruiseBody(float turn, float crouch) {
  if (!figure_) {
    TurnRound();
    return;
  }
  Figure& f = *figure_;
  const Anim now = f.anim.Now();
  Anim wanted = now;
  if (now == Anim::GetGoing) {
    f.lean.To(0.0f, kFollow);
    b_.brake.To(0.0f, kFollow);
    b_.crouch.To(0.0f, kFollow);
  } else if (now == Anim::ChangeFakie || TurnRound()) {
    wanted = Anim::ChangeFakie;
    f.lean.To(0.0f, kFollow);
    b_.brake.To(0.0f, kFollow);
  } else if (f.anim.Kind() == AnimKind::Land) {
    f.lean.To(0.0f, kFollow);
  } else if (f.anim.Kind() == AnimKind::Bobble) {
    f.lean.To(b_.lean.value, kFollow);
    b_.brake.To(0.0f, kFollow);
  } else {
    const float speed = Length(b_.velocity), lean = std::abs(b_.lean.value), brake = b_.brake.value;
    const bool upright = b_.crouch.value <= (1.0f - lean) * 0.5f;
    if (brake == 0.0f) {
      f.lean.To(b_.lean.value, kFollow);
      if (speed < 30.0f * kKmh && (crouch > 0.0f || std::abs(turn) > 0.2f)) wanted = Anim::GetGoing;
      else if (b_.kind == GroundKind::Ice) wanted = upright ? Anim::Ice : b_.boost > 0.0f && lean < 0.3f ? Anim::Fast : Anim::CrouchIce;
      else if (std::abs(f.lean.value) > 0.6f && std::abs(b_.dig.z) > 0.7f && OneOf(2) == 0) wanted = (b_.fakie ? -f.lean.value : f.lean.value) < 0.0f ? Anim::BobbleHeels : Anim::BobbleToes;
      else if (upright) wanted = Anim::Cruise;
      else if (b_.boost > 0.0f) wanted = Anim::Fast;
      else wanted = speed < 60.0f * kKmh || Powder(b_.kind) ? Anim::CrouchSlow : Anim::Crouch;
    } else {
      f.lean.To(0.0f, kFollow);
      const bool stopping = now == Anim::BrakeStopToes || now == Anim::BrakeStopHeels;
      if (speed > (stopping ? 35.0f : 25.0f) * kKmh || std::abs(brake) < 0.8f) wanted = Anim::Brake;
      else wanted = (brake > 0.0f) == b_.fakie ? Anim::BrakeStopToes : Anim::BrakeStopHeels;
    }
  }
  if (wanted != now) f.anim.Play(wanted);
}

void Riding::PlayIfNew(int anim) {
  if (figure_ && figure_->anim.Now() != static_cast<Anim>(anim)) figure_->anim.Play(static_cast<Anim>(anim));
}

void Riding::PlayBody(int anim, float speed) {
  if (!figure_) return;
  figure_->anim.Play(static_cast<Anim>(anim));
  figure_->anim.SetSpeed(Animator::Body, speed);
}

void Riding::SetBodyPace(float speed) {
  if (figure_) figure_->anim.SetSpeed(Animator::Body, speed);
}

int Riding::BodyAnim() const { return static_cast<int>(figure_ ? figure_->anim.Now() : Anim::None); }
AnimKind Riding::BodyKind() const { return figure_ ? figure_->anim.Kind() : AnimKind::None; }
bool Riding::BodyPassed(size_t mark) const { return figure_ && figure_->anim.Passed(mark); }
bool Riding::BodyEnded() const { return !figure_ || figure_->anim.Ended(); }
float Riding::BodyLength(int anim) const { return figure_ ? figure_->anim.LengthOf(static_cast<Anim>(anim)) : 0.0f; }
bool Riding::TurningRound() const { return figure_ && (figure_->anim.Now() == Anim::ChangeFakie || figure_->anim.Now() == Anim::SwitchInAir); }

// Where the hips are from where the rider is.
Vec3 Riding::HipsFromBoard() const {
  if (figure_ && figure_->moves->hips >= 0 && !figure_->anim.Bones().empty()) return figure_->anim.Bones()[static_cast<size_t>(figure_->moves->hips)].place;
  return Vec3{0, 0, 90} * abilities_.size;
}

void Riding::HipsNow(Vec3& place, Vec3& spine) const {
  if (figure_ && figure_->moves->hips >= 0 && !figure_->placed.empty()) {
    const ssx3::Pose& hips = figure_->placed[static_cast<size_t>(figure_->moves->hips)];
    place = hips.place;
    spine = hips.turn.Turn({0, 1, 0});
    return;
  }
  const online::Placement root = Root();
  place = root.Point(HipsFromBoard());
  spine = root.z;
}

Riding::Board Riding::BoardNow() const {
  if (figure_ && figure_->moves->board >= 0 && !figure_->placed.empty()) {
    const ssx3::Pose& board = figure_->placed[static_cast<size_t>(figure_->moves->board)];
    return {board.place, board.turn.Turn({1, 0, 0}), board.turn.Turn({0, 1, 0}), board.turn.Turn({0, 0, 1})};
  }
  const online::Placement root = Root();
  const bool across = rail_.stance == Stance::Front || rail_.stance == Stance::Back;
  Vec3 along = across ? root.x : root.y;
  if (b_.fakie || rail_.stance == Stance::Back) along = along * -1.0f;
  return {root.offset, along, root.z, Cross(along, root.z)};
}

void Riding::TurnBody(float heading) {
  if (figure_) figure_->anim.Turned(heading);
}

void Riding::FaceBody(bool mirrored, float heading) {
  if (figure_) figure_->anim.Face(mirrored, heading);
}

void Riding::StraightenUp() {
  if (figure_) {
    b_.at = ToPlacement(Leaning());
    figure_->tilt = {};
  }
  b_.lean = {};
}

// cAirMotion::resolve: coming down on anything but the board, with a hand still on it, or too far tipped over.
int Riding::LandsWrong(Vec3 normal) const {
  constexpr float kTipped = 0.69996232f, kSkilled = 0.299991f;
  const float side = Dot(b_.at.x, normal), front = Dot(b_.at.y, normal), up = Dot(b_.at.z, normal);
  Anim anim = Anim::None;
  if (HandsFull() || up < 0.0f) {
    if (std::abs(front) > std::abs(side) && std::abs(front) > std::abs(up)) anim = front < 0.0f ? Anim::OnFace : Anim::OnBack;
    else if (std::abs(up) <= std::abs(side)) anim = side < 0.0f ? Anim::OnRight : Anim::OnLeft;
    else if (up < 0.0f) anim = Anim::OnHead;
    else {
      constexpr std::array<Anim, 4> kFeet{Anim::OnFeetBack, Anim::OnFeetFront, Anim::OnFeetCart, Anim::OnFeetCart};
      anim = kFeet[static_cast<size_t>(OneOf(Length(b_.velocity) > 80.0f * kKmh ? 4 : 2))];
    }
  } else if (const float tipped = Dot(b_.at.z, b_.slip), most = kTipped * (abilities_.landing * kSkilled + 1.0f); std::abs(tipped) > most) {
    anim = tipped > 0.0f ? Anim::TiltedFront : Anim::TiltedBack;
  }
  return anim == Anim::None ? -1 : static_cast<int>(anim);
}

void Riding::GateBody(float lean) {
  if (!figure_) return;
  Figure& f = *figure_;
  if (f.anim.Now() == Anim::GateRock) f.anim.SetPart(lean);
  f.knee.value = f.knee.target = f.moves->size * -90.0f + 75.0f;  // cRider::getStartGateKneeOffset
  f.knee.rate = 0.0f;
}

// cNaturalAirControl::update
void Riding::AirBody() {
  if (!figure_) return;
  Figure& f = *figure_;
  f.lean.To(b_.lean.value, 3.0f * kStep);
  if (f.anim.Kind() == AnimKind::IntoAir) return;
  Anim wanted = Anim::Air;
  if (b_.crouch.value != 0.0f || b_.brake.value != 0.0f || b_.lean.value != 0.0f) {
    wanted = b_.crouch.value <= (1.0f - std::abs(b_.lean.value)) * 0.5f ? Anim::AirCruise : Anim::AirCrouch;
  }
  if (f.anim.Now() != wanted) f.anim.Play(wanted);
}

// cRider::doBump. True with a figure, whose animation then says when the bump is over.
bool Riding::BumpBody(Vec3 normal, float speed) {
  if (!figure_) return false;
  const float ahead = Dot(b_.at.y, normal), side = Dot(b_.at.x, normal) * (b_.fakie ? -1.0f : 1.0f);
  const bool hard = speed < 1111.1111f && Length(b_.velocity) > 1388.8889f;
  Anim anim = side < 0.0f ? (hard ? Anim::BumpHardToes : Anim::BumpToes) : (hard ? Anim::BumpHardHeels : Anim::BumpHeels);
  if (ahead > 0.70710677f) anim = Anim::BumpBehind;
  else if (ahead < -0.70710677f) anim = Anim::BumpFront;
  figure_->anim.Play(anim);
  return true;
}

bool Riding::BumpOver() {
  if (!figure_) return step_ >= b_.bumpEnds;
  figure_->lean.To(0.0f, kFollow);
  return figure_->anim.Ended();
}

// --- Crashing ---

// The animation starts with the body where it is: the rider's middle moves to suit, and what still plays moves back.
void Riding::StartFall(int anim) {
  Figure& f = *figure_;
  const Anim next = static_cast<Anim>(anim);
  const float size = f.moves->size;
  ssx3::Pose hips = f.moves->hips >= 0 && !f.anim.Bones().empty() ? f.anim.Bones()[static_cast<size_t>(f.moves->hips)] : ssx3::Pose{};
  hips.place = hips.place * (1.0f / size);
  const ssx3::Pose by = hips * f.anim.RootOf(next).Inverse();
  const ssx3::Pose at = ToPose(b_.at) * ssx3::Pose{by.turn, by.place * size};
  b_.at = ToPlacement({at.turn.Unit(), at.place});
  f.anim.MoveRoot(by);
  f.anim.Play(next);
}

// cRider::flagEventWipeout, with reactToCollision's choice of how the rider is thrown.
void Riding::CrashBody(const Hit* hit, int fall) {
  if (!figure_) return;
  Figure& f = *figure_;
  Anim anim = Anim::HitBackSlide;
  if (fall >= 0) {
    anim = static_cast<Anim>(fall);
  } else if (hit) {
    const float side = Dot(b_.at.x, hit->normal), front = Dot(b_.at.y, hit->normal), up = Dot(b_.at.z, hit->normal);
    const bool air = b_.motion == Motion::Air, fast = Length(b_.velocity) > 80.0f * kKmh;
    const bool fromFront = std::abs(front) > std::abs(side) && std::abs(front) > std::abs(up), fromUp = !fromFront && std::abs(up) > std::abs(side);
    if (fromUp) {
      anim = Anim::OnHead;
    } else if (air && hit->normal.z > 0.8f) {
      anim = fromFront ? (front < 0.0f ? Anim::OnFace : Anim::OnBack) : side < 0.0f ? Anim::OnRight : Anim::OnLeft;
    } else {
      if (!fromFront) {
        anim = side < 0.0f ? Anim::HitRight : Anim::HitLeft;
      } else if (front >= 0.0f) {
        anim = OneOf(2) == 0 ? Anim::HitBackRoll : Anim::HitBackSlide;
      } else if (fast && Dot(hit->place - b_.at.offset, b_.at.z) < 60.0f) {
        anim = Anim::HitLow;
      } else {
        constexpr std::array<Anim, 6> kFront{Anim::HitFrontUp, Anim::HitFrontBackUp, Anim::HitFrontBackDown, Anim::HitFrontCart, Anim::HitFrontRoll, Anim::HitFrontRoll};
        anim = kFront[static_cast<size_t>(OneOf(fast ? 6 : 3))];
      }
      if (air) anim = After(anim, Between(Anim::HitLeft, Anim::AirHitLeft));
    }
  }
  const ssx3::Pose leaning = Leaning();
  b_.at = ToPlacement(leaning);
  for (Slider* s : {&f.lean, &f.tilt, &f.knee, &f.flat}) *s = {};
  StartFall(static_cast<int>(anim));
  f.fall = Figure::Fall::Thrown;
  f.way = WayDown(anim);
  f.spin = 0.0f;
  f.landed = false;
  f.hipsBefore = f.Hips();
  f.partBefore = 0.0f;
}

void Riding::FallLanded(Vec3 velocity) {
  if (!figure_) return;
  figure_->landed = true;
  figure_->landedAt = velocity;
}

bool Riding::SlidesDown() const { return !figure_ || KindOf(figure_->anim.Now()) == AnimKind::Slide; }

// cWipeoutControl::update: thrown, then down on the ground or in the air until slow enough or shaken awake, then up again.
void Riding::SteerFall(bool shaken) {
  using Fall = Figure::Fall;
  Figure& f = *figure_;
  const float speed = Length(b_.velocity);
  const bool slides = f.way >= 6;
  // As fast as the body turns over (chooseTumbleAnimRate).
  const auto pace = [&] {
    const AnimKind kind = f.anim.Kind();
    if (kind == AnimKind::Roll) f.anim.SetSpeed(Animator::Body, std::max(std::clamp(f.spin * f.anim.Length() / (2.0f * kPi), 0.5f, 2.0f), shaken ? 2.0f : 0.0f));
  };
  const auto down = [&](bool ground) {
    f.fall = ground ? Fall::Ground : Fall::Air;
    const Anim anim = After(ground ? Anim::GroundRollRight : Anim::AirRollRight, f.way);
    if (f.anim.Now() != anim) f.anim.Play(anim);
    pace();
  };
  const auto stuck = [&] {
    StartFall(static_cast<int>(Anim::Stuck));
    f.fall = Fall::Stuck;
  };
  switch (f.fall) {
    case Fall::Thrown: {
      const float part = f.anim.Part();
      if (f.anim.Ended()) {  // it goes on turning as it did at the end
        const Quat now = f.Hips(), by = Quat{now.x - f.hipsBefore.x, now.y - f.hipsBefore.y, now.z - f.hipsBefore.z, now.w - f.hipsBefore.w} * now.Inverse();
        const float seconds = (part - f.partBefore) * f.anim.Length();
        f.spin = seconds > 0.0f ? Length({by.x, by.y, by.z}) * 2.0f / seconds : 0.0f;
        down(b_.crashGround);
      } else if (part < 0.95f) {
        f.partBefore = part;
        f.hipsBefore = f.Hips();
      }
      break;
    }
    case Fall::Ground:
      pace();
      if (f.landed) {
        f.landed = false;
      } else if (f.anim.Ended() || slides) {
        if (speed < (slides ? 25.0f : 60.0f) * kKmh || shaken) {
          if (b_.kind == GroundKind::Hazard) {  // no place to stand up
            if (shaken) {
              StartReset();
              PowerUp(scoring_.Recover(true));
            }
            else if (speed < 10.0f * kKmh) stuck();
          } else {
            f.fall = Fall::Up;
            f.anim.Play(After(Anim::UpRollRight, f.way));
            PowerUp(scoring_.Recover(shaken));
          }
        } else if (!b_.crashGround || f.anim.Ended()) {
          down(b_.crashGround);
        }
      }
      break;
    case Fall::Air:
      pace();
      if (f.landed) {
        f.landed = false;
        if (!b_.crashGround) break;
        if (b_.normal.z > 0.9f && Dot(f.landedAt, b_.normal) < Length(f.landedAt) * -0.9f) {  // flat into the snow
          stuck();
          b_.velocity = b_.normal * Dot(b_.normal, b_.velocity);
        } else if (slides) {
          f.fall = Fall::Ground;
          f.anim.Play(After(Anim::ImpactFaceDown, f.way - 6));
        } else {
          const float part = f.anim.Part();
          down(true);
          f.anim.SetPart(part);
        }
      } else if (f.anim.Ended() || slides) {
        if (shaken) {
          f.fall = Fall::Up;
          f.anim.Play(After(Anim::AirUpRollRight, f.way));
          PowerUp(scoring_.Recover(true));
        } else {
          down(b_.crashGround);
        }
      }
      break;
    case Fall::Up:
      if (f.anim.Ended()) {
        f.anim.Play(b_.crashGround ? Anim::Cruise : Anim::Air);
        EndCrash();
      }
      break;
    case Fall::Stuck:
      if (f.anim.Ended() || shaken) {
        StartReset();
        PowerUp(scoring_.Recover(shaken));
      }
      break;
  }
}

int Riding::Who() const { return figure_ ? figure_->moves->who : 0; }
bool Riding::GettingUp() const { return figure_ ? figure_->fall == Figure::Fall::Up : b_.upAt >= 0; }

// --- Where the bones are ---

// cRider::doLeanPoseAdjust: the board rolls onto its edge, and carves beside the rider's way.
ssx3::Pose Riding::Leaning() const {
  const Figure& f = *figure_;
  const auto less = [&](float v) { return std::copysign(std::max(std::abs(v) - std::abs(b_.brake.value) * 2.0f, 0.0f), v); };
  ssx3::Pose at = SpunPose();
  const float tilt = less(f.tilt.value), lean = less(b_.lean.value);
  if ((tilt != 0.0f || lean != 0.0f) && f.moves->board >= 0 && !f.anim.Bones().empty()) {
    const Vec3 centre = f.anim.Bones()[static_cast<size_t>(f.moves->board)].place;
    at = at * ssx3::Pose{{}, centre} * ssx3::Pose{Quat::About({1, 0, 0}, Radians(30.0f) * tilt), {}} *
         ssx3::Pose{Quat::About({0, 1, 0}, Radians(45.0f) * lean), {}} * ssx3::Pose{{}, centre * -1.0f};
  }
  at.place = at.place + b_.dig * (f.moves->size * 45.0f * b_.lean.value);
  return at;
}

// cRider::updateAnimSpeeds: hair and loose clothes go by the wind.
void Riding::BlowLoose() {
  Figure& f = *figure_;
  const float speed = Length(b_.velocity);
  for (size_t i = 0; i < f.moves->loose.size(); ++i) {
    const RiderMoves::Loose& l = f.moves->loose[i];
    const Animator::Layer layer = static_cast<Animator::Layer>(Animator::Hair + i);
    if (!l.worn || f.placed.empty()) continue;
    f.anim.SetSpeed(layer, std::clamp(speed / (60.0f * kKmh), 0.5f, 2.0f));
    if (step_ % 6 != 0 && f.anim.Now(layer) != Anim::None) continue;
    int way = 0;  // still
    if (speed > 5.0f * kKmh) {
      const Quat frame = f.placed[static_cast<size_t>(l.bone)].turn * (b_.fakie ? l.fakie : l.usual);
      const float side = Dot(b_.velocity, frame.Turn({1, 0, 0})), front = Dot(b_.velocity, frame.Turn({0, 1, 0})), up = Dot(b_.velocity, frame.Turn({0, 0, 1}));
      if (std::abs(up) > 32.0f * kKmh && std::abs(up) > std::abs(side)) way = up > 0.0f ? 1 : 2;
      else if (std::abs(side) > 15.0f * kKmh) way = side < 0.0f ? 4 : 3;
      else way = front < 0.0f ? 6 : 5;
    }
    const Anim anim = After(Anim::HairStill, static_cast<int>(i) * 7 + way);
    if (anim != f.anim.Now(layer)) f.anim.Play(anim);
  }
}

// cRider::updateAnimation and updateSkeleton, once in each step.
void Riding::Animate() {
  if (!figure_ || figure_->animated) return;
  Figure& f = *figure_;
  f.animated = true;
  const RiderMoves& m = *f.moves;

  const AnimKind kind = f.anim.Kind();
  const bool busy = kind == AnimKind::Land || kind == AnimKind::Bobble || f.anim.Now() == Anim::GetGoing;
  f.onBoard = std::min(f.onBoard + 3.0f * kStep, 1.0f);
  if (b_.motion == Motion::Ground) {
    const float speed = Length(b_.velocity);
    // The knees soak up the ground's ups and downs.
    const float knee = std::clamp((f.knee.value - f.rise * 10.0f) * (1.0f - kStep * 20.0f), (1.0f - b_.crouch.value) * -20.0f, b_.crouch.value * 10.0f);
    f.knee.To(busy ? 0.0f : knee * m.size, kStep * 100.0f);
    const bool powder = Powder(b_.kind);
    const float tilt = powder ? kPowderTilt.At(speed / kKmh) : 0.0f;
    f.tilt.To(tilt, (powder ? std::abs(f.tilt.value - tilt) : 1.0f) * kStep * 3.0f);
    f.flat.To(powder || busy ? 0.0f : 1.0f, kStep * 3.0f);
    const float amount = std::min(speed * 0.00036f, 1.0f) * (std::abs(b_.lean.value) + std::abs(b_.brake.value) + 0.1f);
    f.chatterTurn = std::fmod(f.chatterTurn + amount * 2.65f, 2.0f * kPi);
    f.chatter = amount * std::cos(f.chatterTurn) * 7.5f;
  } else {
    if (b_.control != Control::Gate) f.knee.To(0.0f, kStep * 100.0f);
    f.tilt.To(0.0f, kStep * 3.0f);
    f.flat.To(0.0f, kStep * 3.0f);
  }
  f.rise = 0.0f;
  for (Slider* s : {&f.lean, &f.knee, &f.tilt, &f.flat}) s->Step();
  BlowLoose();
  f.anim.Step(kStep, {b_.fakie ? -f.lean.value : f.lean.value, b_.fakie ? b_.brake.value : -b_.brake.value,
                      b_.fakie ? -rail_.shown.value : rail_.shown.value, std::max(std::abs(tricks_.tiltSide.value), std::abs(tricks_.tiltFront.value)),
                      std::max(std::abs(tricks_.windSpin.value), std::abs(tricks_.windFlip.value))});

  const std::vector<ssx3::Pose>& bones = f.anim.Bones();
  const ssx3::Pose at = Leaning();
  m.Place(bones, at * ssx3::Pose{{}, {0, 0, f.knee.value}}, at, f.placed);
  if (m.board < 0 || m.boardMiddle < 0) return;
  if (b_.motion == Motion::Ground || f.flat.value != 0.0f) {
    ssx3::Pose& board = f.placed[static_cast<size_t>(m.board)];
    const Vec3 side = board.turn.Turn({1, 0, 0}), axis = Cross(f.ground, side);
    if (const float sine = Length(axis); sine > 1e-8f) {
      const float angle = kPi * 0.5f - std::asin(std::min(sine, 1.0f));
      board.turn = Quat::About(axis * (1.0f / sine), (Dot(f.ground, side) < 0.0f ? -angle : angle) * f.flat.value) * board.turn;
    }
    if (f.chatter > 0.0f) board.place = board.place + b_.normal * (f.chatter * f.flat.value);
    if (b_.motion == Motion::Ground) KeepBoardOut();
    f.placed[static_cast<size_t>(m.boardMiddle)] = board * bones[static_cast<size_t>(m.boardMiddle)];
  }
  m.StandOnBoard(f.onBoard, f.placed);
  if (b_.motion == Motion::Ground) f.ground = Normalised(f.ground + b_.normal * 0.5f);
}

// As a rider lands or gets going, the game tips the board with the body, one end into the snow, where its trail's trough
// shows it. Nothing cuts a trough here yet, so the board comes up until neither end is under. Powder does cover it.
void Riding::KeepBoardOut() {
  if (Powder(b_.kind)) return;
  Figure& f = *figure_;
  ssx3::Pose& board = f.placed[static_cast<size_t>(f.moves->board)];
  constexpr float kEnd = 70.0f, kOver = 2.5f, kMost = 25.0f;  // cm
  float under = 0.0f;
  for (const float end : {-kEnd, 0.0f, kEnd}) {
    const Vec3 at = board.Point({end * f.moves->size, 0, 0});
    online::GroundHit hit;
    if (!ground_.Nearest((at - b_.normal * 60.0f) * kMetres, (at + b_.normal * 60.0f) * kMetres, 0.5f, hit)) continue;
    under = std::max(under, Dot(hit.place * 100.0f - at, b_.normal) + kOver);
  }
  board.place = board.place + b_.normal * std::min(under, kMost);
}

void Riding::NewStep() {
  if (figure_) figure_->animated = false;
}

void Riding::MoveBones(Vec3 by) {
  if (!figure_) return;
  for (ssx3::Pose& bone : figure_->placed) bone.place = bone.place + by;
}

bool Riding::BodyBalls(std::array<Vec3, 10>& out) const {
  if (!figure_ || figure_->placed.empty()) return false;
  for (size_t i = 0; i < out.size(); ++i) {
    const i32 bone = figure_->moves->balls[i];
    if (bone < 0) return false;
    out[i] = figure_->placed[static_cast<size_t>(bone)].place;
  }
  return true;
}

void Riding::ShowBones() {
  if (!figure_) return;
  const Figure& f = *figure_;
  state_.shapes = f.anim.Shapes();
  state_.bones.resize(f.placed.size());
  for (size_t i = 0; i < f.placed.size(); ++i) {
    online::Placement p = ToPlacement(f.placed[i]);
    p.x = p.x * f.moves->size, p.y = p.y * f.moves->size, p.z = p.z * f.moves->size;
    p.offset = p.offset * kMetres;
    state_.bones[i] = p;
  }
}

}  // namespace ssx::games::ssx3
