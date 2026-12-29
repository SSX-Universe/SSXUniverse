#include "wire_check.h"

#include "ssx/core/log.h"
#include "ssx/online/ground.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace ssx::app {
namespace {

constexpr const char* kNames[] = {"on the snow", "in the air", "on rails", "getting on rails"};

float Most(std::vector<float> all, float share) {
  if (all.empty()) return 0.0f;
  const size_t at = std::min(static_cast<size_t>(static_cast<float>(all.size()) * share), all.size() - 1);
  std::nth_element(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(at), all.end());
  return all[at];
}
float Mean(const std::vector<float>& all) { return all.empty() ? 0.0f : std::accumulate(all.begin(), all.end(), 0.0f) / static_cast<float>(all.size()); }

// How far the lower end of a board is over the ground, or under it.
float LowerEnd(const online::Placement& board, const online::Ground& ground) {
  constexpr float kHalf = 0.75f, kAround = 3.0f;  // m
  float lowest = kAround;
  for (const float end : {-kHalf, 0.0f, kHalf}) {
    const online::Vec3 at = board.offset + online::Normalised(board.y) * end;
    online::GroundHit hit;
    if (ground.Nearest(at + online::Vec3{0, 0, kAround}, at - online::Vec3{0, 0, kAround}, 0.5f, hit)) lowest = std::min(lowest, at.z - hit.place.z);
  }
  return lowest;
}

}  // namespace

void WireCheck::Step(size_t rider, const online::RiderState& real, double clock, const online::Ground& ground) {
  if (rider >= riders_.size()) riders_.resize(rider + 1);
  Rider& r = riders_[rider];
  const auto chance = [this] { return static_cast<double>(random_()) / static_cast<double>(std::mt19937::max()); };
  if (r.teller.Due(real, clock)) {
    Sent s{clock + trouble_.delay + trouble_.jitter * chance(), clock, {}};
    if (const online::BoneLinks* links = r.teller.NewLinks()) {
      std::vector<u8> told;
      online::WriteLinks(*links, told);
      (void)r.seen.AddLinks(told), (void)r.watched.AddLinks(told);
    }
    r.teller.Write(real, s.data, false);
    ++sent_, bytes_ += s.data.size();
    if (chance() >= trouble_.loss) r.onItsWay.push_back(std::move(s));
  }
  std::stable_sort(r.onItsWay.begin(), r.onItsWay.end(), [](const Sent& a, const Sent& b) { return a.arrives < b.arrives; });
  while (!r.onItsWay.empty() && r.onItsWay.front().arrives <= clock) {
    (void)r.seen.Add(r.onItsWay.front().clock, clock, r.onItsWay.front().data);
    (void)r.watched.Add(r.onItsWay.front().clock, clock, r.onItsWay.front().data);
    r.onItsWay.erase(r.onItsWay.begin());
  }
  r.was.emplace_back(clock, real);
  if (r.was.size() > 90) r.was.erase(r.was.begin());
  if (const online::RiderState* const w = r.watched.At(clock, &ground, true)) {
    const auto then = std::min_element(r.was.begin(), r.was.end(), [&](const auto& a, const auto& b) { return online::Length(a.second.board.offset - w->board.offset) < online::Length(b.second.board.offset - w->board.offset); });
    const online::RiderState& real = then->second;
    const Kind kind = real.onRail ? kRail : real.inAir ? kAir : kSnow;
    if (online::Length(real.velocity) > 3.0f && real.fade <= 0.0f && real.bones.size() == w->bones.size() && !real.bones.empty()) {
      float sum = 0.0f;
      for (size_t i = 0; i < real.bones.size(); ++i) sum += online::Length(w->bones[i].offset - w->board.offset - (real.bones[i].offset - real.board.offset));
      bodies_[kind].push_back(sum / static_cast<float>(real.bones.size()));
      const float by = std::acos(std::clamp(online::Dot(online::Normalised(w->board.y), online::Normalised(real.board.y)), -1.0f, 1.0f)) * 57.29578f;
      turned_[kind].push_back(by > 150.0f ? 180.0f - by : by);
    }
  }
  const online::RiderState* const s = r.seen.At(clock, &ground);
  if (!s) return;
  const Kind now = real.onRail ? kRail : real.inAir ? kAir : kSnow;
  if (now != r.last) r.last = now, r.turnedAt = clock;
  // Being put back on the course is a jump for the real one, too.
  const online::Vec3 went = s->board.offset - r.before, really = real.board.offset - r.realBefore;
  const bool put = real.fade > 0.0f || online::Length(really) > 3.0f;
  r.before = s->board.offset, r.realBefore = real.board.offset;
  std::vector<online::Vec3> bonesOff;
  if (s->bones.size() == real.bones.size()) {
    for (size_t i = 0; i < real.bones.size(); ++i) bonesOff.push_back(s->bones[i].offset - real.bones[i].offset);
  }
  r.offBefore.swap(bonesOff);
  if (!std::exchange(r.shown, !put) || put) return;
  const float sunk = std::max(std::min(LowerEnd(real.board, ground), 0.0f) - std::min(LowerEnd(s->board, ground), 0.0f), 0.0f);
  const Kind as = s->onRail ? kRail : s->inAir ? kAir : kSnow;
  if (const float off = online::Length(s->board.offset - real.board.offset), slower = online::Length(real.velocity - s->velocity); off > 3.0f) {
    log::Detail("SSX Online: rider {} at {:.2f} s, {}: seen {:.1f} m off ({:.1f} up), {}; went {:.2f} m in this step at {:.1f} m/s, {:.1f} m/s otherwise than was last known", rider, clock, kNames[now], off, s->board.offset.z - real.board.offset.z, kNames[as],
                online::Length(really), online::Length(real.velocity), slower);
  }
  const auto count = [&](Off& off) {
    off.metres.push_back(online::Length(s->board.offset - real.board.offset));
    off.jumps.push_back(online::Length(went - really));
    // Nearly half a turn is the same board with its other end counted as the front, which nobody sees.
    const float turned = std::acos(std::clamp(online::Dot(online::Normalised(s->board.y), online::Normalised(real.board.y)), -1.0f, 1.0f)) * 57.29578f;
    off.degrees.push_back(turned > 150.0f ? 180.0f - turned : turned);
    if (const size_t bones = real.bones.size(); bones > 0 && s->bones.size() == bones) {
      float sum = 0.0f;
      for (size_t i = 0; i < bones; ++i) sum += online::Length(s->bones[i].offset - s->board.offset - (real.bones[i].offset - real.board.offset));
      off.limbs.push_back(sum / static_cast<float>(bones));
    }
    off.sunk.push_back(sunk);
    if (!bonesOff.empty() && bonesOff.size() == r.offBefore.size()) {
      float sum = 0.0f;
      for (size_t i = 0; i < bonesOff.size(); ++i) sum += online::Length(r.offBefore[i] - bonesOff[i]);
      off.shakes.push_back(sum / static_cast<float>(bonesOff.size()));
    }
    off.otherwise += as != now;
  };
  count(off_[now]);
  if (clock - r.turnedAt < 0.25 && (now == kRail || as == kRail)) count(off_[kTurns]);
}

void WireCheck::Log() const {
  if (!sent_) return;
  log::Info("SSX Online: what another machine would see, {:.0f} ms away: {} sendings of {} bytes", trouble_.delay * 1000.0, sent_, bytes_ / sent_);
  for (size_t i = 0; i < kKinds; ++i) {
    const Off& o = off_[i];
    if (!o.metres.empty()) {
      log::Info("SSX Online:   {}, {} steps: off by {:.3f} m, 1 in 100 {:.2f}, at most {:.2f}; jumping by {:.3f}, 1 in 100 {:.2f}, at most {:.2f}; board turned {:.1f} degrees, 1 in 100 {:.0f}; body {:.3f} m, 1 in 100 {:.2f}; an end of the board deeper by {:.3f}, 1 in 100 {:.2f}; body shaking by {:.4f}, 1 in 100 {:.3f}; stood otherwise in {}", kNames[i],
                o.metres.size(), Mean(o.metres), Most(o.metres, 0.99f), Most(o.metres, 1.0f), Mean(o.jumps), Most(o.jumps, 0.99f), Most(o.jumps, 1.0f), Mean(o.degrees), Most(o.degrees, 0.99f), Mean(o.limbs), Most(o.limbs, 0.99f), Mean(o.sunk), Most(o.sunk, 0.99f), Mean(o.shakes), Most(o.shakes, 0.99f), o.otherwise);
    }
    if (const auto& b = bodies_[i]; !b.empty()) {
      log::Info("SSX Online:   {}, to who only watches: body {:.3f} m, 1 in 100 {:.2f}; board turned {:.1f} degrees, 1 in 100 {:.0f}", kNames[i], Mean(b), Most(b, 0.99f), Mean(turned_[i]), Most(turned_[i], 0.99f));
    }
  }
}

}  // namespace ssx::app
