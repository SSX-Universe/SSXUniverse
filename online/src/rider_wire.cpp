#include "ssx/online/rider_wire.h"

#include "ssx/net/wire.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ssx::online {
namespace {

constexpr float kFurthest = 1e6f;     // m from the middle of the course
constexpr size_t kMostParts = 1024;   // bones or shapes
constexpr float kWhole = 32767.0f;
constexpr float kTurnSteps = 16383.0f;
constexpr float kFastest = 327.67f;   // m/s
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

// Flags (u8), the board's place (f32 x 3) and turn, velocity, how much sun and white (u8 each), what they are doing (u32), their points (u32); while they press a track,
// its edges from the board, up and how far aside; the shapes (u16 and u8 each); the bones (u16), how big they are and how
// far from the board they get (f32 each), then each one's turn and place.
void WriteRider(const RiderState& rider, std::vector<u8>& out) {
  net::Writer w(out);
  const Vec3 at = rider.board.offset;
  w.U8(static_cast<u8>((rider.inAir ? 1 : 0) | (rider.onRail ? 2 : 0) | (rider.pressing.on ? 4 : 0)));
  for (const float part : {at.x, at.y, at.z}) w.F32(part);
  PutTurn(w, rider.board);
  Put(w, rider.velocity, kFastest);
  w.U8(Share(rider.sun));
  w.U8(Share(rider.inside));
  w.U8(Share(rider.fade));
  w.U32(rider.doing);
  w.U32(rider.points);
  if (rider.pressing.on) {
    Put(w, rider.pressing.left - at, kNear);
    Put(w, rider.pressing.right - at, kNear);
    Put(w, rider.pressing.up, 1.0f);
    w.U16(static_cast<u16>(Part(rider.pressing.aside / kNear)));
  }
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
  s.pressing.on = (flags & 4) != 0;
  const float x = r.F32(), y = r.F32(), z = r.F32();
  if (!(std::abs(x) < kFurthest) || !(std::abs(y) < kFurthest) || !(std::abs(z) < kFurthest)) return false;
  const Vec3 at{x, y, z};
  GetTurn(r, 1.0f, s.board);
  s.board.offset = at;
  s.velocity = Get(r, kFastest);
  s.sun = static_cast<float>(r.U8()) / 255.0f;
  s.inside = static_cast<float>(r.U8()) / 255.0f;
  s.fade = static_cast<float>(r.U8()) / 255.0f;
  s.doing = r.U32();
  s.points = r.U32();
  if (s.pressing.on) {
    s.pressing.left = Get(r, kNear) + at;
    s.pressing.right = Get(r, kNear) + at;
    s.pressing.up = Get(r, 1.0f);
    s.pressing.aside = std::max(Unpart(r.U16()) * kNear, 0.0f);
  }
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
  rider.pressing.left = rider.pressing.left + by;
  rider.pressing.right = rider.pressing.right + by;
}

// How far somebody gets going `by` from where they are, as far as the ground lets them: along the snow if they ride on it,
// as far above it as they are now, but no lower than falling would take them in that time (where it falls away faster,
// they fly on), and no further than what stands in the way.
Vec3 Guessed(const RiderState& rider, Vec3 by, const Ground* ground) {
  constexpr float kChest = 0.9f, kAbove = 2.0f, kBelow = 4.0f, kKeptOff = 0.3f, kWall = 0.5f;  // m, and the steepest still ridden
  constexpr float kGravity = 9.81f;  // m/s², the world's, not a game's
  if (!ground || !(Length(by) > 1e-3f)) return by;
  const Vec3 up{0, 0, 1}, from = rider.board.offset;
  Vec3 to = from + by;
  if (!rider.inAir && !rider.onRail) {
    const auto under = [&](Vec3 at, GroundHit& hit) { return ground->Nearest(at + up * kAbove, at - up * kBelow, kAbove / (kAbove + kBelow), hit); };
    GroundHit here, there;
    if (under(from, here) && under(to, there) && there.normal.z >= kWall) {
      const float speed = Length(rider.velocity), t = speed > 0.1f ? Length(by) / speed : 0.0f;
      to.z = std::max(from.z + there.place.z - here.place.z, to.z - 0.5f * kGravity * t * t);
    }
  }
  std::vector<GroundHit> hits;
  ground->Hits(from + up * kChest, to + up * kChest, hits);
  ground->HitsThings(from + up * kChest, to + up * kChest, hits);
  const Vec3 way = to - from;
  float stop = 1.0f;
  for (const GroundHit& hit : hits) {
    if (hit.normal.z < kWall && Dot(hit.normal, way) < 0.0f) stop = std::min(stop, hit.along);
  }
  if (stop < 1.0f) to = from + way * std::max(stop - kKeptOff / std::max(Length(way), kKeptOff), 0.0f);
  return to - from;
}

}  // namespace

void RemoteRider::Add(double clock, double now, RiderState state) {
  constexpr size_t kMostKnown = 64;
  if (!std::isfinite(clock) || std::abs(clock - now) > 5.0) return;  // clocks that don't agree: nothing to go by
  if (!known_.empty() && clock <= known_.back().clock) return;
  if (!known_.empty()) every_ += (std::clamp(clock - known_.back().clock, 0.01, 0.5) - every_) * 0.1;
  late_ = std::max(now - clock, late_ - 0.002);  // the latest of them, forgotten slowly
  known_.push_back({clock, std::move(state)});
  if (known_.size() > kMostKnown) known_.erase(known_.begin());
}

const RiderState* RemoteRider::At(double now, const Ground* ground) {
  constexpr double kLeast = 0.03, kMost = 0.5, kCarriedOn = 0.25;  // seconds
  if (known_.empty()) return nullptr;
  // One and a half sendings behind the latest: one may get lost before there is nothing to show. Changed a little at a
  // time, or they would jump.
  const double wanted = std::clamp(late_ + every_ * 1.5, kLeast, kMost), passed = std::clamp(now - shownAt_, 0.0, 0.1);
  delay_ = shownAt_ < -1e8 ? wanted : delay_ + std::clamp(wanted - delay_, -passed * 0.1, passed * 0.1);
  shownAt_ = now;
  const double at = now - delay_;
  size_t next = 0;
  while (next < known_.size() && known_[next].clock < at) ++next;
  if (next == 0) {
    shown_ = known_.front().state;
  } else if (next < known_.size()) {
    const Known &a = known_[next - 1], &b = known_[next];
    shown_ = Between(a.state, b.state, static_cast<float>((at - a.clock) / (b.clock - a.clock)));
    known_.erase(known_.begin(), known_.begin() + static_cast<std::ptrdiff_t>(next - 1));
  } else {
    shown_ = known_.back().state;
    Move(shown_, Guessed(shown_, shown_.velocity * static_cast<float>(std::min(at - known_.back().clock, kCarriedOn)), ground));
    shown_.pressing.on = false;
  }
  // On from there to where they have got to since, going on as they went: two who ride side by side have to see each other
  // there, or they would never touch. The way is taken up smoothly, so that a crash, or a guess the ground changes, doesn't
  // throw them about.
  const Vec3 wantedLead = Guessed(shown_, shown_.velocity * static_cast<float>(delay_), ground);
  constexpr double kTakesUp = 0.08;  // seconds
  const bool moved = Length(shown_.board.offset - lastAt_) > 20.0f;  // put somewhere else
  lastAt_ = shown_.board.offset;
  lead_ = passed >= 0.1 || moved ? wantedLead : lead_ + (wantedLead - lead_) * static_cast<float>(std::min(passed / kTakesUp, 1.0));
  Move(shown_, lead_);
  return &shown_;
}

}  // namespace ssx::online
