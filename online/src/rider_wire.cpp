#include "ssx/online/rider_wire.h"

#include "ssx/net/wire.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace ssx::online {
namespace {

constexpr float kFurthest = 1e6f;     // m from the middle of the course
constexpr size_t kMostParts = 1024;   // bones or shapes
constexpr float kWhole = 32767.0f;
constexpr float kTurnSteps = 16383.0f;
constexpr float kFastest = 327.67f;   // m/s
constexpr float kLately = 1.0f;       // s: for how long a jump or a landing is told of, as one message may get lost
constexpr float kLongest = 60.0f;     // s: a flight
constexpr float kNear = 32.0f;        // m: a track's edges from the board

i16 Part(float value) { return static_cast<i16>(std::lround(std::clamp(std::isfinite(value) ? value : 0.0f, -1.0f, 1.0f) * kWhole)); }
float Unpart(u16 value) { return static_cast<float>(static_cast<i16>(value)) / kWhole; }

void Put(net::Writer& w, Vec3 v, float furthest) {
  for (const float part : {v.x, v.y, v.z}) w.U16(static_cast<u16>(Part(part / furthest)));
}
Vec3 Get(net::Reader& r, float furthest) {
  const float x = Unpart(r.U16()), y = Unpart(r.U16()), z = Unpart(r.U16());
  return Vec3{x, y, z} * furthest;
}

// Which way three axes face, in 48 bits: the turn as a quaternion without its biggest part, which follows from the rest.
// The top bit says that they are mirrored.
void PutTurn(net::Writer& w, const Placement& p) {
  const Vec3 x = Normalised(p.x), y = Normalised(p.y);
  const bool mirrored = Dot(Cross(x, y), p.z) < 0.0f;
  const Vec3 z = Normalised(p.z) * (mirrored ? -1.0f : 1.0f);
  // Four times the square of each part; the biggest is never near 0.
  std::array<float, 4> q{1.0f + x.x - y.y - z.z, 1.0f - x.x + y.y - z.z, 1.0f - x.x - y.y + z.z, 1.0f + x.x + y.y + z.z};
  const size_t biggest = static_cast<size_t>(std::max_element(q.begin(), q.end()) - q.begin());
  const float most = std::sqrt(std::max(q[biggest], 1e-6f)), by = 1.0f / most;
  switch (biggest) {
    case 0: q = {most, (x.y + y.x) * by, (z.x + x.z) * by, (y.z - z.y) * by}; break;
    case 1: q = {(x.y + y.x) * by, most, (y.z + z.y) * by, (z.x - x.z) * by}; break;
    case 2: q = {(z.x + x.z) * by, (y.z + z.y) * by, most, (x.y - y.x) * by}; break;
    default: q = {(y.z - z.y) * by, (z.x - x.z) * by, (x.y - y.x) * by, most}; break;
  }
  u64 bits = (mirrored ? u64{1} << 47 : 0) | static_cast<u64>(biggest) << 45;
  int at = 0;
  for (size_t i = 0; i < 4; ++i) {
    if (i == biggest) continue;
    const float part = std::clamp(std::isfinite(q[i]) ? q[i] * 0.5f * 1.41421356f : 0.0f, -1.0f, 1.0f);  // none of the rest is over half the root of 2
    bits |= static_cast<u64>(std::lround(part * kTurnSteps) + 16383) << at;
    at += 15;
  }
  w.U16(static_cast<u16>(bits));
  w.U32(static_cast<u32>(bits >> 16));
}

void GetTurn(net::Reader& r, float size, Placement& p) {
  const u64 low = r.U16(), high = r.U32(), bits = low | high << 16;
  const size_t biggest = static_cast<size_t>(bits >> 45 & 3);
  std::array<float, 4> q{};
  float rest = 1.0f;
  int at = 0;
  for (size_t i = 0; i < 4; ++i) {
    if (i == biggest) continue;
    q[i] = (static_cast<float>(bits >> at & 0x7FFF) - 16383.0f) / kTurnSteps * 0.70710678f;
    rest -= q[i] * q[i];
    at += 15;
  }
  q[biggest] = std::sqrt(std::max(rest, 0.0f));
  const float length = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
  for (float& part : q) part /= length;  // never near 0: where the biggest is, the rest is 1 or more
  const auto [x, y, z, w] = q;
  p.x = Vec3{1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w)} * size;
  p.y = Vec3{2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w)} * size;
  p.z = Vec3{2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)} * ((bits >> 47 & 1) != 0 ? -size : size);
}

u8 Share(float value) { return static_cast<u8>(std::lround(std::clamp(std::isfinite(value) ? value : 0.0f, 0.0f, 1.0f) * 255.0f)); }

}  // namespace

// Flags (u8), how long since they left the ground or landed (ms, u16) and where (f32 x 3), if lately; when (ms, u16) and
// where they come down, if that is known; the board's place (f32 x 3) and turn, velocity, how much sun and white (u8 each), what they are doing (u32), their points (u32); while they press a track,
// its edges from the board, up and how far aside; the shapes (u16 and u8 each); the bones (u16), how big they are and how
// far from the board they get (f32 each), then each one's turn and place. After the points: what there is to hear of them (its length as a u8), and
// what their display shows (its length as a u16).
void WriteRider(const RiderState& rider, std::vector<u8>& out, bool display) {
  net::Writer w(out);
  const Vec3 at = rider.board.offset;
  const RiderFlight& f = rider.flight;
  const bool lately = f.since >= 0.0f && f.since <= kLately, lands = f.landsIn > 0.0f && f.landsIn <= kLongest;
  w.U8(static_cast<u8>((rider.inAir ? 1 : 0) | (rider.onRail ? 2 : 0) | (lately ? 8 : 0) | (lands ? 16 : 0)));
  const auto when = [&w](float seconds, Vec3 place) {
    w.U16(static_cast<u16>(std::lround(seconds * 1000.0f)));
    for (const float part : {place.x, place.y, place.z}) w.F32(part);
  };
  if (lately) when(f.since, f.turnedAt);
  if (lands) when(f.landsIn, f.landsAt);
  for (const float part : {at.x, at.y, at.z}) w.F32(part);
  PutTurn(w, rider.board);
  Put(w, rider.velocity, kFastest);
  w.U8(Share(rider.sun));
  w.U8(Share(rider.inside));
  w.U8(Share(rider.fade));
  w.U8(Share(rider.seen));
  w.U32(rider.doing);
  w.U32(rider.points);
  const size_t heard = rider.heard.size() <= RiderState::kMostHeard ? rider.heard.size() : 0;
  w.U8(static_cast<u8>(heard));
  w.Bytes(std::span(rider.heard).first(heard));
  const size_t shown = display && rider.display.size() <= RiderState::kMostDisplay ? rider.display.size() : 0;
  w.U16(static_cast<u16>(shown));
  w.Bytes(std::span(rider.display).first(shown));
  const size_t shapes = std::min(rider.shapes.size(), kMostParts), bones = std::min(rider.bones.size(), kMostParts);
  w.U16(static_cast<u16>(shapes));
  for (size_t i = 0; i < shapes; ++i) w.U8(Share(rider.shapes[i]));
  w.U16(static_cast<u16>(bones));
  if (bones == 0) return;
  float reach = 0.001f;
  for (size_t i = 0; i < bones; ++i) {
    const Vec3 from = rider.bones[i].offset - at;
    reach = std::max({reach, std::abs(from.x), std::abs(from.y), std::abs(from.z)});
  }
  w.F32(Length(rider.bones[0].y));  // a figure's bones are all as big as each other
  w.F32(reach);
  for (size_t i = 0; i < bones; ++i) {
    PutTurn(w, rider.bones[i]);
    Put(w, rider.bones[i].offset - at, reach);
  }
}

bool ReadRider(std::span<const u8> data, RiderState& out) {
  net::Reader r(data);
  RiderState s;
  const u8 flags = r.U8();
  s.inAir = (flags & 1) != 0;
  s.onRail = (flags & 2) != 0;
  const auto place = [&r](Vec3& to) {
    to.x = r.F32(), to.y = r.F32(), to.z = r.F32();
    return std::abs(to.x) < kFurthest && std::abs(to.y) < kFurthest && std::abs(to.z) < kFurthest;  // not for what isn't a number
  };
  if ((flags & 8) != 0) {
    s.flight.since = static_cast<float>(r.U16()) / 1000.0f;
    if (!place(s.flight.turnedAt)) return false;
  }
  if ((flags & 16) != 0) {
    s.flight.landsIn = static_cast<float>(r.U16()) / 1000.0f;
    if (!place(s.flight.landsAt)) return false;
  }
  Vec3 at;
  if (!place(at)) return false;
  GetTurn(r, 1.0f, s.board);
  s.board.offset = at;
  s.velocity = Get(r, kFastest);
  s.sun = static_cast<float>(r.U8()) / 255.0f;
  s.inside = static_cast<float>(r.U8()) / 255.0f;
  s.fade = static_cast<float>(r.U8()) / 255.0f;
  s.seen = static_cast<float>(r.U8()) / 255.0f;
  s.doing = r.U32();
  s.points = r.U32();
  const std::span<const u8> heard = r.Bytes(r.U8());
  s.heard.assign(heard.begin(), heard.end());
  const std::span<const u8> display = r.Bytes(r.U16());
  if (display.size() > RiderState::kMostDisplay) return false;
  s.display.assign(display.begin(), display.end());
  const size_t shapes = r.U16();
  if (shapes > kMostParts) return false;
  for (const u8 share : r.Bytes(shapes)) s.shapes.push_back(static_cast<float>(share) / 255.0f);
  const size_t bones = r.U16();
  if (bones > kMostParts || !r.Ok()) return false;
  if (bones > 0) {
    const float size = r.F32(), reach = r.F32();
    if (!(size > 0.0f && size < 100.0f) || !(reach > 0.0f && reach < 1000.0f)) return false;
    for (size_t i = 0; i < bones && r.Ok(); ++i) {
      Placement bone;
      GetTurn(r, size, bone);
      bone.offset = Get(r, reach) + at;
      s.bones.push_back(bone);
    }
  }
  if (!r.Ok() || !r.AtEnd()) return false;
  out = std::move(s);
  return true;
}

namespace {

void Move(RiderState& rider, Vec3 by) {
  rider.board.offset = rider.board.offset + by;
  for (Placement& bone : rider.bones) bone.offset = bone.offset + by;
}

constexpr float kGravity = 9.81f;  // m/s², the world's, not a game's: for who doesn't say where they will land
constexpr float kWall = 0.5f;      // the steepest still ridden, as the normal's z
constexpr float kPutElsewhere = 6.0f;  // m: nobody rides that far in one step, nor is guessed that wrong; they were put somewhere else
constexpr Vec3 kUp{0, 0, 1};
Vec3 Flat(Vec3 v) { return {v.x, v.y, 0.0f}; }

// Along the rail that somebody slides on, as far as it goes; `rider` is then in the air where it ends. The seconds left by then.
// They stay as far beside its middle as they are, but come down onto it quickly, as games take hold of them well above it, and
// go on only as fast as they went its way. The course is the same everywhere, so where the rail goes needn't be sent.
float AlongRail(RiderState& rider, float seconds, const Ground& ground) {
  constexpr float kReach = 2.0f, kStep = 1.0f / 30.0f, kPast = 0.2f, kDrawn = 10.0f;  // m, s, m, m/s
  RailHit rail;
  if (!ground.NearestRail(rider.board.offset, kReach, rail)) return seconds;
  Vec3 beside = rider.board.offset - rail.place;
  Vec3 at = rail.place, way = rail.direction * (Dot(rail.direction, rider.velocity) < 0.0f ? -1.0f : 1.0f);
  float speed = Dot(rider.velocity, way);
  const Vec3 up = Normalised(kUp - way * way.z);
  float above = std::max(Dot(beside, up), 0.0f);
  beside = beside - up * above;
  while (seconds > 0.0f && !rider.inAir) {
    const float t = std::min(seconds, kStep);
    seconds -= t;
    above = std::max(above - kDrawn * t, 0.0f);
    speed = std::max(speed - kGravity * way.z * t, 0.0f);
    const Vec3 to = at + way * (speed * t);
    if (!ground.NearestRail(to, kReach, rail) || Dot(to - rail.place, way) > kPast) {
      at = to, rider.inAir = true, rider.onRail = false, rider.flight = {};
    } else {
      at = rail.place, way = rail.direction * (Dot(rail.direction, way) < 0.0f ? -1.0f : 1.0f);
    }
  }
  rider.board.offset = at + beside + up * above, rider.velocity = way * speed;
  return seconds;
}

// When somebody who flies, or comes off the snow, comes down on a rail that goes their way, in seconds from now, if they do before `seconds` are over.
std::optional<float> MeetsRail(const RiderState& rider, Vec3 pull, float seconds, const Ground& ground) {
  constexpr float kStep = 1.0f / 60.0f, kReach = 0.6f, kSameWay = 0.7f, kFalls = 2.0f;  // s, m, and m/s towards it
  const auto at = [&](float t) { return rider.board.offset + rider.velocity * t + pull * (0.5f * t * t); };
  for (float t = 0.0f; t < seconds; t += kStep) {
    const float next = std::min(t + kStep, seconds);
    RailHit rail;
    const Vec3 to = at(next), way = rider.velocity + pull * next;
    if (!ground.NearestRail(to, kReach, rail) || std::abs(Dot(Normalised(Flat(rail.direction)), Normalised(Flat(way)))) < kSameWay) continue;
    const Vec3 up = Normalised(kUp - rail.direction * rail.direction.z);
    if (Dot(way, up) < -kFalls && Dot(to - rail.place, up) <= 0.0f && Dot(at(t) - rail.place, up) > -0.1f) return next;
  }
  return std::nullopt;
}

// How far somebody gets in `seconds`, as far as the ground lets them.
// On the snow: along it, as far above it as they are now, but no lower than falling would take them in that time (where it
// falls away faster, they fly on). In the air: on the curve that brings them to where they say they will land, and from
// there, or wherever they meet the snow before that, along it. And no further than what stands in the way.
Vec3 Guessed(const RiderState& rider, float seconds, const Ground* ground) {
  constexpr float kChest = 0.9f, kAbove = 2.0f, kBelow = 4.0f, kKeptOff = 0.3f;  // m
  constexpr float kHardest = 60.0f;  // m/s²: a flight that would take more of a pull isn't believed
  const Vec3 from = rider.board.offset;
  if (!(seconds > 0.0f)) return {};
  if (rider.onRail && ground && ground->RailCount() > 0) {
    RiderState slides = rider;
    slides.bones.clear();
    const float left = AlongRail(slides, seconds, *ground);
    return slides.board.offset + (slides.inAir && left > 0.0f ? Guessed(slides, left, ground) : Vec3{}) - from;
  }
  const auto along = [&](Vec3 start, Vec3 velocity, float t) {
    Vec3 to = start + velocity * t;
    const auto under = [&](Vec3 at, GroundHit& hit) { return ground->Nearest(at + kUp * kAbove, at - kUp * kBelow, kAbove / (kAbove + kBelow), hit); };
    GroundHit here, there;
    if (ground && under(start, here) && under(to, there) && there.normal.z >= kWall) {
      to.z = std::max(start.z + there.place.z - here.place.z, to.z - 0.5f * kGravity * t * t);
    }
    return to;
  };
  const auto ontoRail = [&](Vec3 pull) -> std::optional<Vec3> {
    if (!ground || ground->RailCount() == 0) return std::nullopt;
    const std::optional<float> meets = MeetsRail(rider, pull, seconds, *ground);
    if (!meets) return std::nullopt;
    RiderState slides;
    slides.board.offset = from + rider.velocity * *meets + pull * (0.5f * *meets * *meets);
    slides.velocity = rider.velocity + pull * *meets, slides.onRail = true;
    (void)AlongRail(slides, seconds - *meets, *ground);
    return slides.board.offset - from;
  };
  Vec3 to = from + rider.velocity * seconds;
  if (rider.inAir) {
    const float left = rider.flight.landsIn;
    Vec3 pull = kUp * -kGravity;
    if (left > 0.05f) {
      const Vec3 needed = (rider.flight.landsAt - from - rider.velocity * left) * (2.0f / (left * left));
      if (Length(needed) < kHardest) pull = needed;
    }
    if (const std::optional<Vec3> on = ontoRail(pull)) return *on;
    to = to + pull * (0.5f * seconds * seconds);
    GroundHit hit;
    if (ground && ground->Nearest(from + kUp * 0.1f, to, 0.0f, hit) && hit.normal.z >= kWall && Dot(to - from, hit.normal) < 0.0f) {
      const float t = seconds * std::clamp(hit.along, 0.0f, 1.0f);
      const Vec3 falling = rider.velocity + pull * t;
      to = along(hit.place, falling - hit.normal * Dot(falling, hit.normal), seconds - t);
    }
  } else if (!rider.onRail) {
    if (const std::optional<Vec3> on = ontoRail({})) return *on;
    to = along(from, rider.velocity, seconds);
  }
  if (!ground || !(Length(to - from) > 1e-3f)) return to - from;
  std::vector<GroundHit> hits;
  ground->Hits(from + kUp * kChest, to + kUp * kChest, hits);
  ground->HitsThings(from + kUp * kChest, to + kUp * kChest, hits);
  const Vec3 way = to - from;
  float stop = 1.0f;
  for (const GroundHit& hit : hits) {
    if (hit.normal.z < kWall && Dot(hit.normal, way) < 0.0f) stop = std::min(stop, hit.along);
  }
  if (stop < 1.0f) to = from + way * std::max(stop - kKeptOff / std::max(Length(way), kKeptOff), 0.0f);
  return to - from;
}

// How high a place is over the snow nearest to it. Nothing where there is none.
std::optional<float> Height(Vec3 place, const Ground* ground) {
  constexpr float kAround = 3.0f;  // m
  GroundHit hit;
  if (!ground || !ground->Nearest(place + kUp * kAround, place - kUp * kAround, 0.5f, hit) || hit.normal.z < kWall) return std::nullopt;
  return place.z - hit.place.z;
}

// Turns somebody who stands as they did somewhere else on a rail the way it goes where they are now.
void TurnWithRail(RiderState& rider, Vec3 stood, Vec3 now, const Ground& ground) {
  constexpr float kReach = 2.0f;  // m
  RailHit then, here;
  if (!ground.NearestRail(stood, kReach, then) || !ground.NearestRail(now, kReach, here)) return;
  const Vec3 from = then.direction, to = here.direction * (Dot(then.direction, here.direction) < 0.0f ? -1.0f : 1.0f);
  // The shortest turn from the one to the other: v + c x v + c x (c x v) / (1 + cos), c being their cross product.
  const Vec3 c = Cross(from, to);
  const float by = 1.0f / (1.0f + Dot(from, to));  // never near 0, as they go the same way
  const auto turned = [&](Vec3 v) { return v + Cross(c, v) + Cross(c, Cross(c, v)) * by; };
  const Vec3 middle = rider.board.offset;
  const auto turn = [&](Placement& p) { p.x = turned(p.x), p.y = turned(p.y), p.z = turned(p.z), p.offset = middle + turned(p.offset - middle); };
  turn(rider.board);
  for (Placement& bone : rider.bones) turn(bone);
}

// As they were between two that are known. What is either so or not stays as it was until the second.
RiderState Within(const RiderState& a, const RiderState& b, float part) {
  RiderState s = Between(a, b, part);
  if (part < 1.0f) s.inAir = a.inAir, s.onRail = a.onRail, s.doing = a.doing, s.heard = a.heard, s.display = a.display, s.flight = a.flight;
  return s;
}

}  // namespace

// A jump, a landing, getting onto a rail or off it or being put back on the course hardly waits for its turn, and is told again soon, as the first word may get lost: the sooner the
// others know, the less they have to guess.
bool RiderPace::Due(const RiderState& rider, double clock) {
  put_ = put_ || Length(rider.board.offset - at_) > kPutElsewhere;
  at_ = rider.board.offset;
  const bool turned = put_ || rider.inAir != inAir_ || rider.onRail != onRail_;
  if (clock < (turned ? next_ - kEvery * 0.7 : next_)) return false;
  put_ = false;
  next_ = clock + kEvery * (turned ? 0.3 : 1.0) - 0.001;
  inAir_ = rider.inAir, onRail_ = rider.onRail;
  return true;
}

void RemoteRider::Add(double clock, double now, RiderState state) {
  constexpr size_t kMostKnown = 64;
  if (!std::isfinite(clock) || std::abs(clock - now) > 5.0) return;  // clocks that don't agree: nothing to go by
  if (!known_.empty() && clock <= known_.back().clock) return;
  if (!known_.empty()) every_ += (std::clamp(clock - known_.back().clock, 0.01, 0.5) - every_) * 0.1;
  late_ = std::max(now - clock, late_ - 0.002);  // the latest of them, forgotten slowly
  // Where and when they jumped, landed or got onto a rail between the last two is known as well: how they stood then is not, but in between.
  bool turned = false;
  if (!known_.empty() && (known_.back().state.inAir != state.inAir || known_.back().state.onRail != state.onRail)) {
    const Known& last = known_.back();
    const double then = clock - state.flight.since;
    if (then > last.clock + 0.001 && then < clock - 0.001) {
      RiderState s = Between(last.state, state, static_cast<float>((then - last.clock) / (clock - last.clock)));
      Move(s, state.flight.turnedAt - s.board.offset);
      known_.push_back({then, std::move(s), true});
    } else {
      turned = true;
    }
  }
  known_.push_back({clock, std::move(state), turned});
  while (known_.size() > kMostKnown) known_.erase(known_.begin());
}

const RiderState* RemoteRider::At(double now, const Ground* ground) {
  constexpr double kLeast = 0.03, kMost = 0.5, kCarriedOn = 0.25;  // seconds
  constexpr double kSlower = 0.1, kSlowerAfter = 0.3, kHurry = 2.0;  // how much of the time that passes the delay changes by
  if (known_.empty()) return nullptr;
  // One and a half sendings behind the latest: one may get lost before there is nothing to show. Changed a little at a
  // time, or they would jump.
  const double wanted = std::clamp(late_ + every_ * 1.5, kLeast, kMost), passed = std::clamp(now - shownAt_, 0.0, 0.1);
  if (shownAt_ < -1e8) delay_ = wanted;
  // Where they are is shown as of now, how they stand as of then. While they jump or land in between, the two don't go
  // together: they would fly off still winding up, or ride along as they fell. So that is hurried through.
  bool turns = false;
  for (const Known& k : known_) turns = turns || (k.turns && k.clock > now - delay_);
  // A landing they foresee is got ready for, so that it shows as soon as word of it comes.
  if (const Known& last = known_.back(); last.state.inAir && last.state.flight.landsIn > 0.0f) turns = turns || last.clock + last.state.flight.landsIn < now + 0.05;
  if (turns) {
    delay_ -= passed * kHurry;
    delay_ = std::max(delay_, std::max(now - known_.back().clock, 0.0));
  } else {
    delay_ += std::clamp(wanted - delay_, -passed * kSlower, passed * (delay_ < wanted * 0.8 ? kSlowerAfter : kSlower));
  }
  shownAt_ = now;
  const double at = now - delay_;
  const Known& latest = known_.back();
  const auto between = [this](double clock) {
    size_t next = 0;
    while (next < known_.size() && known_[next].clock < clock) ++next;
    if (next == 0) return known_.front().state;
    if (next == known_.size()) return known_.back().state;
    const Known &a = known_[next - 1], &b = known_[next];
    return Within(a.state, b.state, static_cast<float>((clock - a.clock) / (b.clock - a.clock)));
  };
  // Where they are: between what is known where that reaches so far, and on from the latest of it where not. Two who ride
  // side by side have to see each other where they are, or they would never touch.
  const auto place = [&](double clock) {
    const double ahead = clock - latest.clock;
    if (ahead <= 0.0) return between(clock).board.offset;
    return latest.state.board.offset + Guessed(latest.state, static_cast<float>(std::min(ahead, late_ + every_ + kCarriedOn)), ground);
  };
  shown_ = between(at);
  // What turned out to be guessed wrong is taken back smoothly.
  Vec3 here = place(now);
  constexpr double kTakenBack = 0.08;  // seconds
  if (passed < 0.1) {
    const Vec3 wrong = lastAt_ - place(now - passed);
    if (Length(wrong) < kPutElsewhere) here = here + wrong * static_cast<float>(std::exp(-passed / kTakenBack));
  }
  lastAt_ = here;  // without what follows, or it would add up from picture to picture
  // Never further into the snow than they were themselves. More than a bit is another floor, over their heads.
  constexpr float kLifted = 1.5f;  // m
  if (!shown_.onRail) {
    const float deepest = std::min(Height(shown_.board.offset, ground).value_or(0.0f), 0.0f);
    if (const std::optional<float> height = Height(here, ground); height && *height < deepest && deepest - *height < kLifted) here.z += deepest - *height;
  }
  if (shown_.onRail && ground && ground->RailCount() > 0) TurnWithRail(shown_, shown_.board.offset, here, *ground);
  Move(shown_, here - shown_.board.offset);
  while (known_.size() > 2 && known_[1].clock < at) known_.erase(known_.begin());
  return &shown_;
}

}  // namespace ssx::online
