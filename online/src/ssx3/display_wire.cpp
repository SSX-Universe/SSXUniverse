#include "display_wire.h"

#include "ssx/net/wire.h"
#include "ssx/online/style.h"

#include "ai/ridermetrix.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

namespace ssx::online::ssx3 {
namespace {

constexpr size_t kMostText = 48;  // letters; a line of the display has room for 50
constexpr float kLongest = 25.0f;  // seconds
constexpr int kMostSlots = 44;     // cRiderMetrix::linkToRider
enum : u8 { kTimed = 1, kNumber = 2, kData = 4, kMore = 8, kText = 16 };

// Only these say something in words. The text of the rest is their number (cHUDFX::set).
bool HasWords(int id) { return id == game::kHFX_TrickName || id == game::kHFX_StyleLabel; }

i32 Within(i32 v, i32 most) { return std::clamp(v, -most, most); }
u16 Part(float v) { return static_cast<u16>(std::lround(std::clamp(std::isfinite(v) ? v : 0.0f, 0.0f, 1.0f) * 65535.0f)); }

std::optional<std::vector<Effect>> ReadEffects(net::Reader& r) {
  std::vector<Effect> effects;
  for (int count = r.U8(); count > 0; --count) {
    Effect e;
    e.slot = r.U8(), e.id = r.U8();
    const u8 has = r.U8();
    const float part = static_cast<float>(r.U16()) / 65535.0f;
    e.lasts = (has & kTimed) != 0 ? static_cast<float>(r.U8()) * 0.1f : -1.0f;
    if ((has & kNumber) != 0) e.number = Within(static_cast<i32>(r.U32()), 99999999);
    if ((has & kData) != 0) e.data = static_cast<i16>(r.U16());
    if ((has & kMore) != 0) e.more = static_cast<i16>(r.U16());
    if ((has & kText) != 0) {
      const std::span<const u8> text = r.Bytes(r.U8());
      e.text.assign(text.begin(), text.end());
    } else if (!HasWords(e.id)) {
      e.text = std::to_string(e.number);
    }
    if (!r.Ok() || e.slot >= kMostSlots || e.id >= game::kHFX_Null || e.lasts == 0.0f || e.text.size() > kMostText || ((has & kText) != 0 && !HasWords(e.id))) return std::nullopt;
    if (std::any_of(e.text.begin(), e.text.end(), [](char c) { return static_cast<u8>(c) < 32; })) return std::nullopt;
    // How many letters of UBER are lit: there are nine.
    if (e.id == game::kHFX_BuildUber || e.id == game::kHFX_AirUber) e.data = std::clamp(e.data, 0, 9);
    e.age = part * e.lasts;
    effects.push_back(std::move(e));
  }
  return effects;
}

}  // namespace

// How full the boost is and whether they ride backwards (u8 each), how many things there are (u8), and each: its slot, what
// it is and what follows (u8 each), how far through it is (u16), then, if it isn't nothing, how long it lasts (tenths of a
// second, u8), its number (u32), the two others (i16) and its words (their length as a u8).
std::vector<u8> PackDisplay(const RideShow& show) {
  std::vector<u8> all;
  u8 count = 0;
  for (const Effect& e : show.effects) {
    if (e.slot < 0 || e.slot >= kMostSlots || e.id < 0 || e.id >= game::kHFX_Null) continue;
    std::vector<u8> one;
    net::Writer w(one);
    const bool words = HasWords(e.id) && !e.text.empty(), timed = e.lasts > 0.0f;
    w.U8(static_cast<u8>(e.slot)), w.U8(static_cast<u8>(e.id));
    w.U8(static_cast<u8>((timed ? kTimed : 0) | (e.number ? kNumber : 0) | (e.data ? kData : 0) | (e.more ? kMore : 0) | (words ? kText : 0)));
    w.U16(Part(e.Part()));
    if (timed) w.U8(static_cast<u8>(std::clamp(std::lround(std::min(e.lasts, kLongest) * 10.0f), 1L, 255L)));
    if (e.number) w.U32(static_cast<u32>(e.number));
    if (e.data) w.U16(static_cast<u16>(Within(e.data, 32767)));
    if (e.more) w.U16(static_cast<u16>(Within(e.more, 32767)));
    if (words) {
      const std::string_view text = std::string_view(e.text).substr(0, kMostText);
      w.U8(static_cast<u8>(text.size()));
      w.Bytes({reinterpret_cast<const u8*>(text.data()), text.size()});
    }
    if (3 + all.size() + one.size() > RiderState::kMostDisplay) break;
    all.insert(all.end(), one.begin(), one.end());
    ++count;
  }
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(static_cast<u8>(std::lround(std::clamp(std::isfinite(show.boost) ? show.boost : 0.0f, 0.0f, 1.0f) * 255.0f)));
  w.U8(show.backwards ? 1 : 0);
  w.U8(count);
  w.Bytes(all);
  return out;
}

void DisplayReceiver::Step(std::span<const u8> data, float seconds, RideShow& show) {
  if (!data.empty() && !std::equal(data.begin(), data.end(), last_.begin(), last_.end())) {
    last_.assign(data.begin(), data.end());
    net::Reader r(data);
    const float boost = static_cast<float>(r.U8()) / 255.0f;
    const bool backwards = r.U8() != 0;
    std::optional<std::vector<Effect>> effects = ReadEffects(r);
    if (effects && r.Ok() && r.AtEnd()) effects_ = std::move(*effects), boost_ = boost, backwards_ = backwards;
  } else {  // cHUDFX::update
    for (Effect& e : effects_) {
      if (e.lasts > 0.0f) e.age += seconds;
    }
    std::erase_if(effects_, [](const Effect& e) { return e.lasts > 0.0f && e.age >= e.lasts; });
  }
  show.effects = effects_, show.boost = boost_, show.backwards = backwards_;
}

}  // namespace ssx::online::ssx3
