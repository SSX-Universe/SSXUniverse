#include "party_wire.h"

#include "ai/boarderstate.h"
#include "ai/riderscore.h"
#include "outside.h"
#include "ssx/net/wire.h"

#include <algorithm>
#include <cmath>

namespace ssx::online::tricky {
namespace {

constexpr size_t kHeader = 16, kCall = 7;  // bytes
constexpr size_t kMostCalls = (RiderState::kMostHeard - kHeader) / kCall;
constexpr size_t kMostTrick = 100;  // letters; cRiderMetrix has room for 112
constexpr int kMostPoints = 99999999;
// Of RiderState::doing. The motion has three bits, the boost and the brakes (1 ahead, 2 back) two each.
enum : u32 { kFinished = 1, kWaits = 2, kPunches = 4, kMotionAt = 4, kTrickBoost = 1 << 7, kSpins = 1 << 8, kBoostsAt = 9, kBrakesAt = 11 };

// What the game lets others hear of a rider. The rest is for the player alone (points, the boost, the announcer, music), or the
// course's, which every machine works out for itself.
bool ForOthers(int what) {
  switch (static_cast<ride::eHeard>(what)) {
    case ride::kHeard_Fade:
    case ride::kHeard_Land:
    case ride::kHeard_Lift:
    case ride::kHeard_Mute:
    case ride::kHeard_Unmute:
    case ride::kHeard_Wall:
    case ride::kHeard_WipeoutHit:
    case ride::kHeard_SlideStart:
    case ride::kHeard_SlideEnd:
    case ride::kHeard_SayPunch:
    case ride::kHeard_SayBumped:
    case ride::kHeard_SayBad:
    case ride::kHeard_SayGood:
    case ride::kHeard_SayUber: return true;
    default: return false;
  }
}

float Within(float v, float low, float high) { return std::isfinite(v) ? std::clamp(v, low, high) : std::clamp(0.0f, low, high); }
// A number between two in two bytes, or in one.
u16 Fine(float v, float low, float high) { return static_cast<u16>(std::lround((Within(v, low, high) - low) / (high - low) * 65535.0f)); }
u8 Rough(float v, float low, float high) { return static_cast<u8>(std::lround((Within(v, low, high) - low) / (high - low) * 255.0f)); }
float Fine(net::Reader& r, float low, float high) { return low + static_cast<float>(r.U16()) / 65535.0f * (high - low); }
float Rough(net::Reader& r, float low, float high) { return low + static_cast<float>(r.U8()) / 255.0f * (high - low); }

constexpr float kTurn = 3.1415927f, kDig = 20000.0f, kFastest = 20000.0f, kLongest = 25.0f, kUber = 60.0f;

int Surface(int s) { return s >= 0 && s < ride::eST_Num ? s : 0; }

// The surface, that of a fall and how long nothing was touched (u8 each), which way they slide, how the board digs in, how they
// lean and the last landing (u16 each), the number of the first call (u16) and how many there are (u8). Each call: what (u8), its
// amount (f32) and number (i16). Whom else it concerns is left out, as riders have other numbers on other machines.
std::vector<u8> PackHeard(const RiderWord& word, u16 first, size_t count) {
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(static_cast<u8>(Surface(word.surface))), w.U8(static_cast<u8>(word.wipeoutSurface >= 0 ? Surface(word.wipeoutSurface) : 255));
  w.U8(Rough(word.sinceTouch, 0.0f, 10.0f));
  w.U16(Fine(word.slip, -kTurn, kTurn)), w.U16(Fine(word.dig, -kDig, kDig)), w.U16(Fine(word.lean, -4.0f, 4.0f)), w.U16(Fine(word.landSpeed, 0.0f, kFastest));
  w.U16(first), w.U8(static_cast<u8>(count));
  return out;
}

// The boost and what is left of an uber (u8 each), whether they ride backwards (u8), their uber tricks (u8), the last trick's
// name (its length as a u8), then what there is on the display: how many (u8), and each: its place and kind (u8 each), value and
// the points it stands for (i32 each), how long it lasts (tenths of a second, 255 for no end) and how far it is (u8 each).
std::vector<u8> PackDisplay(const RiderWord::Display& d) {
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(Rough(d.boost, 0.0f, 1.0f)), w.U8(Rough(d.uberLeft, 0.0f, kUber));
  w.U8(d.fakie ? 1 : 0), w.U8(static_cast<u8>(std::clamp(d.ubers, 0, 255)));
  const std::string_view trick = std::string_view(d.trick).substr(0, kMostTrick);
  w.U8(static_cast<u8>(trick.size())), w.Bytes({reinterpret_cast<const u8*>(trick.data()), trick.size()});
  w.U8(static_cast<u8>(std::count_if(d.events.begin(), d.events.end(), [](const auto& e) { return e.type != ride::kHFX_None; })));
  for (size_t i = 0; i < d.events.size(); ++i) {
    const RiderWord::Display::Event& e = d.events[i];
    if (e.type == ride::kHFX_None) continue;
    w.U8(static_cast<u8>(i)), w.U8(static_cast<u8>(e.type)), w.U32(static_cast<u32>(e.value)), w.U32(static_cast<u32>(e.base));
    const float lasts = Within(e.lasts, 0.1f, kLongest);
    w.U8(e.lasts > 0.0f ? static_cast<u8>(std::lround(lasts * 10.0f)) : 255), w.U8(Rough(e.lasts > 0.0f ? e.since / lasts : 0.0f, 0.0f, 1.0f));
  }
  return out;
}

}  // namespace

void WordSender::Step(const RiderWord& word, RiderState& state) {
  state.doing = (word.finished ? kFinished : 0) | (word.waits ? kWaits : 0) | (word.punches ? kPunches : 0) | static_cast<u32>(std::clamp<int>(word.motion, 0, ride::MS_WipeoutRecover)) << kMotionAt |
                (word.trickBoost ? kTrickBoost : 0) | (word.spins ? kSpins : 0) | static_cast<u32>(std::clamp(word.boosts, 0, 3)) << kBoostsAt | (word.brakes > 0 ? 1u : word.brakes < 0 ? 2u : 0u) << kBrakesAt;
  for (Said& s : said_) ++s.age;
  while (!said_.empty() && said_.front().age > kSaidFor) said_.pop_front();
  for (const RiderWord::Call& call : word.calls) {
    if (!ForOthers(call.what) || !std::isfinite(call.amount)) continue;
    said_.push_back({call}), ++next_;
    if (said_.size() > kMostCalls) said_.pop_front();
  }
  state.heard = PackHeard(word, static_cast<u16>(next_ - said_.size()), said_.size());
  net::Writer w(state.heard);
  for (const Said& s : said_) w.U8(static_cast<u8>(s.call.what)), w.F32(s.call.amount), w.U16(static_cast<u16>(std::clamp(s.call.number, -32768, 32767)));
  state.display = PackDisplay(word.display);
}

bool WordReceiver::Heard(std::span<const u8> data) {
  net::Reader r(data);
  RiderWord n = word_;
  n.surface = Surface(r.U8());
  const u8 fell = r.U8();
  n.wipeoutSurface = fell == 255 ? -1 : Surface(fell);
  n.sinceTouch = Rough(r, 0.0f, 10.0f);
  n.slip = Fine(r, -kTurn, kTurn), n.dig = Fine(r, -kDig, kDig), n.lean = Fine(r, -4.0f, 4.0f), n.landSpeed = Fine(r, 0.0f, kFastest);
  const u16 first = r.U16();
  const size_t count = r.U8();
  if (!r.Ok() || count > kMostCalls) return false;
  std::vector<RiderWord::Call> calls;
  for (size_t i = 0; i < count; ++i) {
    RiderWord::Call c;
    c.what = r.U8(), c.amount = r.F32(), c.number = static_cast<i16>(r.U16());
    if (!r.Ok() || !ForOthers(c.what) || !std::isfinite(c.amount) || std::abs(c.amount) > 1e6f) return false;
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
  word_ = std::move(n);
  return true;
}

bool WordReceiver::Display(std::span<const u8> data) {
  net::Reader r(data);
  RiderWord::Display d;
  d.boost = Rough(r, 0.0f, 1.0f), d.uberLeft = Rough(r, 0.0f, kUber);
  d.fakie = r.U8() != 0, d.ubers = r.U8();
  const std::span<const u8> trick = r.Bytes(r.U8());
  if (trick.size() > kMostTrick || std::any_of(trick.begin(), trick.end(), [](u8 c) { return c < 32 || c > 126; })) return false;
  d.trick.assign(trick.begin(), trick.end());
  for (int count = r.U8(); count > 0 && r.Ok(); --count) {
    const size_t at = r.U8();
    if (at >= d.events.size()) return false;
    RiderWord::Display::Event& e = d.events[at];
    e.type = r.U8();
    e.value = static_cast<i32>(r.U32()), e.base = static_cast<i32>(r.U32());
    const u8 lasts = r.U8();
    const float part = Rough(r, 0.0f, 1.0f);
    if (e.type > ride::kHFX_TrickGoal || lasts == 0 || e.value > kMostPoints || e.value < -kMostPoints || e.base > kMostPoints || e.base < -kMostPoints) return false;
    e.lasts = lasts == 255 ? -1.0f : static_cast<float>(lasts) * 0.1f;
    e.since = lasts == 255 ? 0.0f : part * e.lasts;
  }
  if (!r.Ok() || !r.AtEnd()) return false;
  word_.display = std::move(d);
  return true;
}

const RiderWord& WordReceiver::Step(const RiderState& state, float seconds) {
  word_.calls.clear();
  const u32 motion = state.doing >> kMotionAt & 7, brakes = state.doing >> kBrakesAt & 3;
  word_.trickBoost = (state.doing & kTrickBoost) != 0, word_.spins = (state.doing & kSpins) != 0;
  word_.boosts = static_cast<int>(state.doing >> kBoostsAt & 3), word_.brakes = brakes == 1 ? 1 : brakes == 2 ? -1 : 0;
  word_.motion = motion <= ride::MS_WipeoutRecover ? static_cast<int>(motion) : static_cast<int>(ride::MS_Ground);
  word_.finished = (state.doing & kFinished) != 0, word_.waits = (state.doing & kWaits) != 0, word_.punches = (state.doing & kPunches) != 0;
  if (!state.heard.empty()) (void)Heard(state.heard);
  if (!state.display.empty() && state.display != last_) {
    last_ = state.display;
    if (Display(state.display)) word_.shows = true;
  } else {  // cRiderMetrix::update
    for (RiderWord::Display::Event& e : word_.display.events) {
      if (e.type != ride::kHFX_None && e.lasts > 0.0f && (e.since += seconds) >= e.lasts) e = {};
    }
  }
  return word_;
}

std::vector<u8> PackPunch(const Punch& punch) {
  std::vector<u8> out;
  net::Writer w(out);
  for (const float v : {punch.impulse, punch.way.x, punch.way.y, punch.way.z}) w.F32(v);
  return out;
}

std::optional<Punch> ReadPunch(std::span<const u8> data) {
  constexpr float kHardest = 2500.0f;  // cm/s: more than two riders at full speed make of it (cBoarder::checkOpponentCollisions)
  net::Reader r(data);
  Punch p{.impulse = r.F32()};
  p.way.x = r.F32(), p.way.y = r.F32(), p.way.z = r.F32();
  const float size = Length(p.way);
  if (!r.Ok() || !r.AtEnd() || !std::isfinite(p.impulse) || p.impulse <= 0.0f || !std::isfinite(size) || size < 0.5f || size > 2.0f) return std::nullopt;
  p.impulse = std::min(p.impulse, kHardest);
  p.way = Normalised(p.way);
  return p;
}

}  // namespace ssx::online::tricky
