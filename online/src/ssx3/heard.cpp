#include "heard.h"

#include "ssx/net/wire.h"
#include "ssx/online/style.h"

#include "ai/rider.h"
#include "outside.h"
#include "util/surfprop.h"

#include <algorithm>
#include <cmath>

namespace ssx::online::ssx3 {
namespace {

constexpr size_t kHeader = 11, kCall = 12;  // bytes
constexpr size_t kMostCalls = (RiderState::kMostHeard - kHeader) / kCall;
constexpr float kHardest = 10000.0f;  // cm/s: a landing

// What the game lets others hear of a rider. The rest is for the player alone (points, meters, the announcer), or the
// course's, which every machine works out for itself.
bool ForOthers(int what) {
  switch (static_cast<game::eSoundCall>(what)) {
    case game::kSC_Lift:
    case game::kSC_Land:
    case game::kSC_Wipeout:
    case game::kSC_WipeoutHit:
    case game::kSC_WipeoutSlideStart:
    case game::kSC_WipeoutSlideEnd:
    case game::kSC_WipeoutTumbleStart:
    case game::kSC_WipeoutTumbleEnd:
    case game::kSC_WallCollision:
    case game::kSC_Punch:
    case game::kSC_RiderCollision:
    case game::kSC_KnockdownSFX:
    case game::kSC_HandPlantSound:
    case game::kSC_PlayerResetEvent:
    case game::kSC_PlayAniTag:
    case game::kSC_PlayGrunt:
    case game::kSC_PlayBumpGrunt:
    case game::kSC_TurboOn:
    case game::kSC_TurboOff:
    case game::kSC_Tweak:
    case game::kSC_StartUberSpin:
    case game::kSC_EndUberSpin:
    case game::kSC_LandedUberTrick:
    case game::kSC_PlayReactionSpeech:
    case game::kSC_PlayWipeoutEndSpeech:
    case game::kSC_PlayBoardPressWipeoutSpeech:
    case game::kSC_PlayBumpSpeech: return true;
    default: return false;
  }
}

u8 Share(float v) { return static_cast<u8>(std::lround(std::clamp(std::isfinite(v) ? v : 0.0f, 0.0f, 1.0f) * 255.0f)); }

}  // namespace

void HeardSender::Step(const RideNoise& noise) {
  for (Said& s : said_) ++s.age;
  while (!said_.empty() && said_.front().age > kSaidFor) said_.pop_front();
  for (const RideNoise::Call& call : noise.calls) {
    if (!ForOthers(call.what)) continue;
    said_.push_back({call}), ++next_;
    if (said_.size() > kMostCalls) said_.pop_front();
  }
  now_ = noise;
  now_.calls.clear();
}

// The surface (u8), speed, pressure, edging and braking (u8 each), the last landing (cm/s, u16), who they are (u8), the
// number of the first call (u16) and how many there are (u8). Each call: what, motion, surface and uber (u8 each), a (f32),
// b (u32). Whom else it concerns is left out, as riders have other numbers on other machines.
std::vector<u8> HeardSender::Pack() const {
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(static_cast<u8>(now_.surface));
  for (const float v : {now_.speed, now_.pressure, now_.edging, now_.braking}) w.U8(Share(v));
  w.U16(static_cast<u16>(std::clamp(std::isfinite(now_.landed) ? std::abs(now_.landed) : 0.0f, 0.0f, kHardest)));
  w.U8(static_cast<u8>(std::clamp(now_.identity, 0, 255)));
  w.U16(static_cast<u16>(next_ - said_.size()));
  w.U8(static_cast<u8>(said_.size()));
  for (const Said& s : said_) {
    for (const int v : {s.call.what, s.call.motion, s.call.surface, s.call.uber}) w.U8(static_cast<u8>(v));
    w.F32(s.call.a);
    w.U32(static_cast<u32>(s.call.b));
  }
  return out;
}

bool HeardReceiver::Read(std::span<const u8> data, RideNoise& noise) {
  net::Reader r(data);
  RideNoise n = noise;
  const auto surface = [](u8 v) { return v < game::eST_Num ? static_cast<int>(v) : static_cast<int>(game::eST_Snow_Packed); };
  n.surface = surface(r.U8());
  for (float* v : {&n.speed, &n.pressure, &n.edging, &n.braking}) *v = static_cast<float>(r.U8()) / 255.0f;
  n.landed = std::min(static_cast<float>(r.U16()), kHardest);
  n.identity = std::min<int>(r.U8(), 10);  // a number past the game's ten for others
  const u16 first = r.U16();
  const size_t count = r.U8();
  if (!r.Ok() || count > kMostCalls) return false;
  std::vector<RideNoise::Call> calls;
  for (size_t i = 0; i < count; ++i) {
    RideNoise::Call c;
    c.what = r.U8();
    c.motion = std::min<int>(r.U8(), game::MS_Num - 1);
    c.surface = surface(r.U8());
    c.uber = std::min<int>(r.U8(), game::eUS_UltraUber);
    c.a = r.F32();
    c.b = static_cast<i32>(r.U32());
    // Nothing here is ever louder or goes on for longer for a bigger number than these.
    if (!r.Ok() || !ForOthers(c.what) || !std::isfinite(c.a) || std::abs(c.a) > 1e6f || std::abs(static_cast<i64>(c.b)) > 0xFFFF) return false;
    calls.push_back(c);
  }
  if (!r.AtEnd()) return false;
  const u16 after = static_cast<u16>(first + count);
  for (size_t i = 0; i < count; ++i) {
    // Of who is seen for the first time, what sounded before doesn't sound now.
    if (knows_ && static_cast<i16>(static_cast<u16>(first + i) - next_) >= 0) n.calls.push_back(calls[i]);
  }
  if (!knows_ || static_cast<i16>(after - next_) > 0) next_ = after;
  knows_ = true;
  noise = std::move(n);
  return true;
}

}  // namespace ssx::online::ssx3
