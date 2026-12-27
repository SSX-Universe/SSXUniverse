#include "things.h"

#include "ssx/online/course_map.h"

#include "ssx/core/log.h"

#include "eamath.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace ssx::online::ssx3 {
namespace {

using online::Placement;
using online::Vec3;

constexpr float kMetres = 0.01f;

game::t3Vector ThreeOf(const Bytes& d, size_t at) { return {d.F32(at), d.F32(at + 4), d.F32(at + 8)}; }

}  // namespace

online::CourseEmitter EmitterFrom(const ScriptCall& call, const Placement& stands, const std::function<i32(i32)>& picture) {
  const auto turned = [&](u32 index) { return stands.Direction(Vec3{call.F(index), call.F(index + 1), call.F(index + 2)} * kMetres); };
  const auto colour = [&](u32 index, float alpha, float rest) {
    return std::array<float, 4>{call.F(index + 1, rest), call.F(index + 2, rest), call.F(index + 3, rest), call.F(index, alpha)};
  };
  online::CourseEmitter e;
  const i32 first = call.I(49, 16), pictures = std::clamp(call.I(52, 1), 1, 16);
  for (i32 i = 0; i < pictures; ++i) {
    const i32 texture = picture(first + i);
    if (texture >= 0) e.textures.push_back(texture);
  }
  if (e.textures.empty()) return e;
  e.texturesPerSecond = std::max(call.F(53, 20.0f), 0.0f);
  const i32 blend = call.I(50);
  e.blend = blend == 0 ? online::SpriteBlend::Add : blend == 2 ? online::SpriteBlend::Subtract : online::SpriteBlend::Alpha;
  e.count = static_cast<u32>(std::clamp(call.I(0, 1), 0, 1024));
  e.trail = static_cast<u32>(std::clamp(call.I(1), 1, 32));
  e.trailStep = call.F(8);
  e.pace = std::max(call.F(3, 1.0f), 0.01f);
  e.life = call.F(5);
  e.lifeRange = std::min(call.F(7), e.life);
  e.size = call.F(4, 4.0f) * kMetres;
  e.sizeRange = call.F(6) * kMetres;
  e.endSize = call.F(51) * kMetres;
  e.place = stands.Point(Vec3{call.F(9), call.F(10), call.F(11)} * kMetres);
  e.spread = {turned(12), turned(15)};
  e.velocity = turned(18);
  e.velocitySpread = {turned(21), turned(24), turned(27)};
  e.force = Vec3{call.F(30), call.F(31), call.F(32)} * kMetres;
  e.colour = colour(33, 1.0f, 0.0f);
  e.endColour = colour(37, 1.0f, 1.0f);
  e.colourSpread = {colour(41, 1.0f, 0.0f), colour(45, 1.0f, 0.0f)};
  return e;
}

// cCameraTriggerList::loadFromBuffer and what it calls.
void SceneThings::AddCameraZones(const std::vector<u8>& file) {
  constexpr u32 kVersion = 7, kDuringPlay = 2, kSwitch = 0, kBounded = 1, kSpline = 2, kNothing = 3, kLine = 2, kPoint = 3;
  const Bytes d(file);
  if (d.U32(0) != kVersion) return;
  const u32 count = d.U32(8);
  size_t at = 16;
  const auto read = [&](game::cCTAction& action) {
    const u32 type = d.U32(at);
    at += 4;
    action = {.None = true, .SwitchType = 0, .BlendTime = 0.0f};
    if (type == kSwitch) action = {.None = false, .SwitchType = d.I32(at + 4), .BlendTime = std::max(d.F32(at), 0.0f)}, at += 8;
    else if (type == kSpline) at += 5 * 4 + 21 * 4;
    else if (type == kBounded) {
      at += 10 * 4;
      const u32 bound = d.U32(at);
      at += 4 + (bound == kPoint ? 12u : bound == kLine ? 60u : 36u);
    } else if (type != kNothing) return false;
    return d.Has(at, 0) && std::isfinite(action.BlendTime);
  };
  for (u32 i = 0; i < count && d.Has(at, 48); ++i) {
    const u32 when = d.U32(at + 4), shape = d.U32(at + 8);
    game::tCameraTrigger zone{.TriggerID = static_cast<unsigned>(zones_.size()),
                              .Volume = {.Type = static_cast<game::eCTVolumeType>(shape), .Pos = ThreeOf(d, at + 12), .Scale = ThreeOf(d, at + 24),
                                         .Heading = d.F32(at + 36), .Pitch = d.F32(at + 40), .Roll = d.F32(at + 44)},
                              .EnterAction = {}, .ExitAction = {}};
    at += 48;
    if (shape > game::eCTVolumeBox || !read(zone.EnterAction) || !read(zone.ExitAction)) return;
    const game::cCTVolume& v = zone.Volume;
    const bool sound = std::isfinite(v.Pos.x + v.Pos.y + v.Pos.z + v.Scale.x + v.Scale.y + v.Scale.z + v.Heading + v.Pitch + v.Roll) && std::min({v.Scale.x, v.Scale.y, v.Scale.z}) > 0.0f;
    if ((when & kDuringPlay) != 0 && sound) zones_.push_back(zone);
  }
}

}  // namespace ssx::online::ssx3
