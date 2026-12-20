// Sliding along rails: getting onto one, staying on it, turning on it and coming off. Ported from the decomp's
// ai/motion/railslidemotion.cpp, ai/control/railslidecontrol.cpp, ai/ridercollide.cpp (checkRailBoardCollisions and what it
// asks, checkRailBodyCollisions) and ai/ridercontrol.cpp (setupRailBalance, doRailslideModeOrientation).
//
// Not here yet: grinds, presses, and rails that move or bend.
#include "animator.h"
#include "riding.h"
#include "riding_math.h"

namespace ssx::online::ssx3 {
namespace {

constexpr float kLooksAround = 300.0f;  // cm
constexpr float kSteep = 0.92f;
constexpr float kQuarter = kPi * 0.5f;

bool NearestRail(const online::Ground& ground, Vec3 place, online::RailHit& hit) {
  if (!ground.NearestRail(place * kMetres, kLooksAround * kMetres, hit)) return false;
  hit.place = hit.place * 100.0f;
  return true;
}

bool Sideways(Riding::Stance s) { return s == Riding::Stance::Front || s == Riding::Stance::Back; }

}  // namespace

// cRider::isRailBoardIntersect: whether the board, as a thick line, meets the rail through `place`.
bool Riding::OnRail(Vec3 place, Vec3 direction) const {
  const Board board = BoardNow();
  const float part = rail_.reach.value;
  const float close = part * 50.0f + (1.0f - part) * 30.0f, half = part * 170.0f + (1.0f - part) * 100.0f - close;
  const auto onto = [&](float at) { return std::clamp(at, -std::abs(half), std::abs(half)); };
  if (Length(board.place + board.along * onto(Dot(board.along, place - board.place)) - place) <= close) return true;
  const float same = Dot(direction, board.along), across = 1.0f - same * same;
  if (across < 0.001f) return false;
  const Vec3 off = (board.place - place) * (1.0f / across);
  const Vec3 point = board.place + board.along * onto(Dot(off, direction * same - board.along));
  online::RailHit hit;
  return NearestRail(ground_, point, hit) && Length(point - hit.place) <= close;
}

// cRider::isRailLandSuccess
bool Riding::MeetsRail(online::RailHit& hit) const {
  if (b_.motion != Motion::Ground && b_.motion != Motion::Air) return false;
  const Vec3 place = BoardNow().place;
  if (!NearestRail(ground_, place, hit)) return false;
  const float speed = Length(b_.velocity);
  if (speed > 0.001f && Dot(hit.place - place, b_.velocity) < speed * -0.2f) return false;
  return !HandsFull() && OnRail(hit.place, hit.direction);
}

// cRider::checkRailBoardCollisions: which way round they are on it goes by how the board lies across the rail.
bool Riding::TouchRail() {
  online::RailHit hit;
  if (!MeetsRail(hit)) return false;
  float along = Dot(b_.velocity, hit.direction);
  if (along < 0.0f) {
    along = -along;
    hit.direction = hit.direction * -1.0f;
  }
  const float speed = std::min(Length(b_.velocity), std::max(along, 20.0f * kKmh));
  b_.velocity = hit.direction * speed;
  b_.velocity.z *= 0.1f;

  const Board board = BoardNow();
  const float y = Dot(board.side, hit.direction), angle = std::atan2(y, Dot(board.along, hit.direction));
  const Stance before = rail_.stance;
  if (board.up.z < 0.0f) rail_.stance = y < 0.0f ? Stance::Back : Stance::Front;
  else if (std::abs(angle) > Radians(150.0f)) rail_.stance = Stance::Fakie;
  else if (std::abs(angle) < Radians(30.0f)) rail_.stance = Stance::Riding;
  else rail_.stance = angle < 0.0f ? Stance::Back : Stance::Front;
  b_.kind = ground_.Rail(hit.rail).kind;
  Landed(rail_.stance);

  const bool fromAir = b_.control == Control::Air || b_.control == Control::Trick;
  EndTrick();
  ToRail();
  if (fromAir || b_.control == Control::Cruise) {
    FaceStance();
    const int which = static_cast<int>(rail_.stance) - static_cast<int>(Stance::Front) + 1;
    PlayIfNew(static_cast<int>(After(fromAir ? Anim::RailLand : Anim::Rail, std::max(which, 0))));
    b_.control = Control::Rail;
  } else if (before != rail_.stance) {
    StandStraight(before);
    FaceStance();
  }
  // cRailslideMotion::setCrookedAngle
  const Vec3 up = RailUp(hit.direction);
  rail_.crooked = std::clamp(std::atan2(Dot(b_.at.y, Cross(up, hit.direction)), Dot(b_.at.y, hit.direction)), -Radians(45.0f), Radians(45.0f));
  return true;
}

// cRailslideMotion::gainFocus
void Riding::ToRail() {
  StraightenUp();
  tricks_.spinSpeed = 0.0f;
  b_.motion = Motion::Rail;
  const Slider reach{rail_.reach.value, 0.0f, 3.0f * kStep};
  rail_ = {.stance = rail_.stance, .before = b_.at.offset, .balance = rail_.balance, .shown = rail_.shown, .reach = reach};
  rail_.shown.To(0.0f, 4.0f * kStep);
}

// cRider::doRailslideModeOrientation: turned sideways, the rider still counts as facing along the rail, and their animations
// are turned instead.
void Riding::FaceStance() {
  if ((rail_.stance == Stance::Fakie) != b_.fakie) SwapEnds();
  if (!Sideways(rail_.stance)) return;
  const float turn = rail_.stance == Stance::Back ? kQuarter : -kQuarter;
  Turn(b_.at.z, turn);
  TurnBody(turn);
  FaceBody(b_.fakie, turn);
}

// And the other way round, for a rider who stands on the ground or falls.
void Riding::StandStraight(Stance from) {
  if (!Sideways(from)) return;
  const float turn = from == Stance::Back ? -kQuarter : kQuarter;
  Turn(b_.at.z, turn);
  TurnBody(turn);
  FaceBody(b_.fakie, 0.0f);
}

// cRider::undoRailslideModeOrientation
void Riding::LeaveRail() {
  if (rail_.stance == Stance::None) return;
  if (b_.motion == Motion::Ground) {
    StandStraight(rail_.stance);
    PlayIfNew(static_cast<int>(Anim::Cruise));
  } else {
    if (Sideways(rail_.stance)) FaceBody(b_.fakie, 0.0f);
    PlayIfNew(static_cast<int>(rail_.stance == Stance::Front ? Anim::FrontInto : rail_.stance == Stance::Back ? Anim::BackInto : Anim::IntoAir));
  }
  rail_.stance = Stance::None;
}

// cRailslideMotion::getRailUpNorm: up from the rail, on whichever side the rider is.
Riding::Vec3 Riding::RailUp(Vec3 direction) const {
  if (std::abs(direction.z) <= kSteep) {
    const Vec3 up = Normalised(kUp - direction * direction.z);
    return Dot(up, b_.at.z) < 0.0f ? up * -1.0f : up;
  }
  const Vec3 side = Normalised(Cross(b_.at.z, direction));
  return Cross(direction, side) * std::cos(rail_.lean) - side * std::sin(rail_.lean);
}

// cRailslideMotion::step
void Riding::RailStep() {
  if (const float speed = Length(b_.velocity); speed > b_.topSpeed) b_.velocity = b_.velocity * (b_.topSpeed / speed);
  rail_.off = true;
  const Vec3 board = BoardNow().place;
  online::RailHit hit;
  if (!NearestRail(ground_, board, hit)) return;
  const online::CourseRail& rail = ground_.Rail(hit.rail);
  b_.kind = rail.kind;
  const float speed = Length(b_.velocity), quick = speed < 20.0f * kKmh ? 0.5f : speed / (40.0f * kKmh);
  constexpr float kNew = 0.6f;  // seconds in which a rider is held on
  if (rail_.time < kNew) rail_.reach.value = 2.0f;

  if (!OnRail(hit.place, hit.direction)) {  // past its end, or fallen off: away from it
    Vec3 push = board - hit.place;
    const float far = Length(push);
    push = far < 0.001f ? hit.direction : push * (1.0f / far);
    if (std::abs(Dot(push, hit.direction)) > 0.5f) push = hit.direction;
    if (const float into = Dot(b_.velocity, push); into < 0.0f) {
      if (speed < 0.001f) {
        push = hit.direction;
      } else {
        const Vec3 aside = push - b_.velocity * (into / speed);
        const float size = Length(aside);
        push = size > 0.001f ? aside * (1.0f / size) : b_.velocity * (1.0f / speed);
      }
    }
    b_.velocity = b_.velocity + push * (10.0f * kKmh);
    return;
  }

  rail_.off = false;
  rail_.time += kStep;
  float along = Dot(b_.velocity, hit.direction);
  if (along < 0.0f) {
    along = -along;
    hit.direction = hit.direction * -1.0f;
  }
  rail_.direction = hit.direction;

  // Up or down onto it, and the way turned to go along it without losing speed.
  const Vec3 off = hit.place - board;
  const float aside = Dot(b_.at.x, off);
  b_.at.offset = b_.at.offset + b_.at.z * std::clamp(Dot(b_.at.z, off), -1000.0f * kStep, 1000.0f * kStep);
  b_.velocity = hit.direction * (along * 0.5f) + b_.velocity * 0.5f;
  if (const float now = Length(b_.velocity); now > 0.001f) b_.velocity = b_.velocity * (speed / now);
  b_.velocity = b_.velocity + hit.direction * ((hit.direction.z * -980.0f + b_.boost * 2450.0f) * kStep);
  b_.at.offset = b_.at.offset + b_.velocity * kStep;

  // Leaning slides the rider across it. Without that they come back to its middle at first, and drift off it later.
  const bool upsideDown = b_.at.z.z < 0.0f, sideways = Sideways(rail_.stance);
  float slide = (upsideDown ? -rail_.balance.value : rail_.balance.value) * std::clamp(quick, 0.5f, 2.0f) * 180.0f;
  float drift = -5.0f;
  if (rail_.time >= kNew && std::abs(hit.direction.z) <= kSteep) {
    drift = sideways ? 1.8f : 0.3f;
    if (rail.slippery) drift *= 2.0f;
    else if (std::abs(aside) < 2.5f) drift = std::min(drift, -1.0f);
    drift /= abilities_.balance * 1.650076150894165f + 1.0f;
  }
  slide -= (drift >= 0.0f ? std::clamp(aside, -20.0f, 20.0f) : aside) * drift * std::clamp(1.0f / (quick * quick), 1.0f, 4.0f);
  if (upsideDown && std::abs(aside) < 20.0f) slide = aside > 0.0f ? std::min(slide, -360.0f) : std::max(slide, 360.0f);
  b_.at.offset = b_.at.offset + b_.at.x * (slide * kStep);

  // Leaning over the further they are off its middle, and lying across it as they came onto it.
  rail_.aside = std::clamp(aside / (sideways ? 70.0f : 30.0f), -1.0f, 1.0f);
  const float lean = rail_.aside * Radians(sideways ? 30.0f : 20.0f), most = Radians(sideways ? 40.0f : 20.0f);
  rail_.lean = Towards(rail_.lean, upsideDown ? -lean : lean, kStep * 300.0f);
  const Vec3 up = RailUp(hit.direction), side = Cross(up, hit.direction);
  b_.normal = b_.lastNormal = up;
  const Vec3 leaning = up * std::cos(rail_.lean) + side * std::sin(rail_.lean);
  const float crooked = std::clamp(rail_.crooked, -most, most);
  const Vec3 front = Normalised(Cross(side * std::cos(crooked) - hit.direction * std::sin(crooked), leaning));
  const float facing = Dot(front, b_.at.y) * 0.5f + 0.5f;
  AlignTo(leaning, front, facing * 15.0f + (1.0f - facing), 1e10f);
}

// cRailslideMotion::resolve
void Riding::RailResolve() {
  PlaceBody();
  if (rail_.off) {
    rail_.balance.To(0.0f, 2.0f * kStep);
    b_.slip = Normalised(Along(b_.at.y, b_.normal));
    Jump(-1.0f);
  }
  MeetThings(nullptr);
  if (b_.motion == Motion::Rail) RailMeetsGround();
  if (rail_.off && b_.motion == Motion::Rail) ToAir();
  if (const float speed = Length(b_.velocity); speed > b_.topSpeed) b_.velocity = b_.velocity * (b_.topSpeed / speed);
}

// cRailslideMotion::checkTerrainCollisions: along the ground rather than off it, and on again for who gets stuck.
void Riding::RailMeetsGround() {
  std::vector<online::Touch> touches;
  ground_.TouchesGround({around_, std::span(balls_).first(2)}, {}, touches);
  const online::Touch* touch = Deepest(touches);
  if (!touch) return;
  Vec3 normal = touch->normal;
  const float facing = Dot(b_.normal, normal);
  if (facing < -0.9999f) return;
  if (facing < 0.0f) normal = Normalised(normal - b_.normal * facing);
  Push(normal * (1.1f * touch->depth * 100.0f));
  const float moved = Length(rail_.before - b_.at.offset);
  rail_.before = b_.at.offset;
  rail_.stuck = moved > 2.0f ? 0.0f : rail_.stuck + kStep;
  if (rail_.stuck > 0.5f) {
    const float into = Dot(b_.at.y, normal);
    b_.velocity = (into < -0.999f ? b_.at.y : Normalised(b_.at.y - normal * into)) * (40.0f * kKmh);
  }
  const float speed = -Dot(normal, b_.velocity);
  if (speed < 0.0f) return;
  const float bounce = std::max(speed * 0.5f, kKmh);
  b_.velocity = b_.velocity + normal * (speed + bounce);
  React({touch->place * 100.0f, normal, {}, bounce});
}

// cRider::checkRailBodyCollisions: a rail against the hips pushes the body away, unless the board can land on it.
void Riding::RailAgainstBody() {
  if (b_.motion == Motion::Rail || b_.motion == Motion::Still) return;
  Vec3 hips, spine;
  HipsNow(hips, spine);
  online::RailHit hit;
  if (!NearestRail(ground_, hips, hit)) return;
  const float speed = Length(b_.velocity);
  if (speed > 0.001f && Dot(hit.place - hips, b_.velocity) < speed * -0.2f) return;
  constexpr float kThick = 50.0f;
  const Vec3 off = hips + spine * std::clamp(Dot(spine, hit.place - hips), -kThick, kThick) - hit.place;
  if (Length(off) > kThick) return;
  if (online::RailHit landing; MeetsRail(landing)) return;
  float along = Dot(b_.velocity, hit.direction);
  if (along < 0.0f) {
    along = -along;
    hit.direction = hit.direction * -1.0f;
  }
  const bool grounded = b_.motion == Motion::Ground || (b_.motion == Motion::Crash && b_.crashGround);
  Vec3 push = Along(hips - hit.place, hit.direction);
  if (grounded) push = Along(push, b_.normal);
  push = Length(push) < 0.001f ? hit.direction : Normalised(push);
  if (const float depth = Dot(off, push); depth < kThick) Push(push * (kThick - depth));
  b_.velocity = b_.velocity + push * (std::max(-Dot(push, b_.velocity), 0.0f) + 2.0f * kKmh);
  if (b_.motion == Motion::Ground) TurnAlong(push);
  React({hit.place, push, {}, along});
}

// cRider::setupRailBalance
void Riding::Balance(float to) {
  rail_.balance.To(to, std::clamp(7.0f * std::abs(to - rail_.balance.value), 0.1f, 8.0f) * kStep);
}

// cRailslideControl::update. `turn` is the stick's, `spin` that of what makes tricks.
void Riding::SteerRail(const Ask& input, float turn, float spin) {
  const bool turning = figure_ && BodyKind() == AnimKind::RailSpin && !BodyPassed(0);
  if (b_.motion == Motion::Air && !turning) {
    LeaveRail();
    if (spin != 0.0f) BeginTrick();
    else b_.control = Control::Air;
    return;
  }
  if (b_.motion == Motion::Ground) {
    LeaveRail();
    b_.control = Control::Cruise;
    return;
  }
  if (input.jump) {
    rail_.shown.To(0.0f, 4.0f * kStep);
    b_.control = Control::WindUp;
    return;
  }
  SetBoost(input.boost);
  Balance(turn);
  CrouchAndBrake(0.0f, 0.0f);
  if (turning) return;
  if (spin != 0.0f && b_.motion == Motion::Rail && step_ >= rail_.turnsAgain) {
    rail_.shown.To(0.0f, 4.0f * kStep);
    TurnOnRail(spin < 0.0f);
  } else if (BodyKind() == AnimKind::Land) {
    rail_.shown.To(0.0f, 4.0f * kStep);
  } else if (BodyKind() != AnimKind::RailSpin) {
    rail_.shown.To(std::clamp(rail_.aside * 1.2f, -1.0f, 1.0f), 4.0f * kStep);
    PlayIfNew(static_cast<int>(rail_.stance == Stance::Front ? Anim::RailFront : rail_.stance == Stance::Back ? Anim::RailBack : Anim::Rail));
  }
}

// cRailslideControl::chooseRailSpin: a quarter turn, from one way of sliding to the next.
void Riding::TurnOnRail(bool left) {
  constexpr int kTurnTakes = 20;  // steps, about as long as the game's animations, for a rider who has none
  if (!figure_) rail_.turnsAgain = step_ + kTurnTakes;
  rail_.turned += left ? -kQuarter : kQuarter;
  const auto to = [&](Stance stance, Anim anim, bool fakie, float heading) {
    if (fakie != b_.fakie) {
      b_.fakie = fakie;
      rail_.shown.value = -rail_.shown.value;
      rail_.shown.target = -rail_.shown.target;
    }
    rail_.stance = stance;
    FaceBody(fakie, heading);
    if (figure_) PlayBody(static_cast<int>(anim), 1.0f);
  };
  const float side = left ? -kQuarter : kQuarter;
  switch (rail_.stance) {
    case Stance::Riding: to(left ? Stance::Front : Stance::Back, left ? Anim::RegularToFront : Anim::RegularToBack, false, side); break;
    case Stance::Fakie: to(left ? Stance::Back : Stance::Front, left ? Anim::FakieToBack : Anim::FakieToFront, false, -side); break;
    case Stance::Front: to(left ? Stance::Fakie : Stance::Riding, Anim::FrontToRegular, left, left ? kPi : 0.0f); break;
    case Stance::Back: to(left ? Stance::Riding : Stance::Fakie, Anim::BackToRegular, !left, left ? 0.0f : kPi); break;
    case Stance::None: break;
  }
  scoring_.TurnedOnRail(rail_.turned, static_cast<int>(rail_.stance));
}

}  // namespace ssx::online::ssx3
