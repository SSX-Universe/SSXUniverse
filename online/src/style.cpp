#include "ssx/online/style.h"

#include <cmath>

namespace ssx::online {

namespace {

Placement Between(const Placement& from, const Placement& to, float part) {
  const auto mix = [part](Vec3 a, Vec3 b) { return a * (1.0f - part) + b * part; };
  const float size = Length(to.y);
  Vec3 y = Normalised(mix(from.y, to.y)), x = Normalised(Cross(y, mix(from.z, to.z)));
  // Turned (almost) right round within a step: there is nothing in between.
  const float turned = 0.5f * size * size;
  if (Dot(from.x, to.x) + Dot(from.y, to.y) + Dot(from.z, to.z) < -turned || !(Length(y) > 0.5f) || !(Length(x) > 0.5f)) return {to.x, to.y, to.z, mix(from.offset, to.offset)};
  return {x * size, y * size, Cross(x, y) * size, mix(from.offset, to.offset)};
}

}  // namespace

RiderState Between(const RiderState& from, const RiderState& to, float part) {
  const auto mix = [part](auto a, auto b) { return a * (1.0f - part) + b * part; };
  RiderState s = to;
  if (Length(to.board.offset - from.board.offset) > 20.0f) return s;  // put somewhere else, not moved there
  s.board = Between(from.board, to.board, part);
  if (from.bones.size() == to.bones.size()) {
    for (size_t i = 0; i < s.bones.size(); ++i) s.bones[i] = Between(from.bones[i], to.bones[i], part);
  }
  if (from.shapes.size() == to.shapes.size()) {
    for (size_t i = 0; i < s.shapes.size(); ++i) s.shapes[i] = mix(from.shapes[i], to.shapes[i]);
  }
  s.crouch = mix(from.crouch, to.crouch);
  s.down = mix(from.down, to.down);
  s.tumble = mix(from.tumble, to.tumble);
  s.boost = mix(from.boost, to.boost);
  s.boostComing = mix(from.boostComing, to.boostComing);
  s.fade = mix(from.fade, to.fade);
  s.camera.position = mix(from.camera.position, to.camera.position);
  s.camera.yaw = from.camera.yaw + std::remainder(to.camera.yaw - from.camera.yaw, 6.2831853f) * part;
  s.camera.pitch = mix(from.camera.pitch, to.camera.pitch);
  s.camera.fieldOfView = mix(from.camera.fieldOfView, to.camera.fieldOfView);
  return s;
}

Placement Standing(const RiderState& state) {
  if (state.down <= 0.0f) return state.board;
  const float angle = state.down * (1.5707963f + state.tumble), c = std::cos(angle), s = std::sin(angle);
  Placement p = state.board;
  p.y = state.board.y * c - state.board.z * s;
  p.z = state.board.z * c + state.board.y * s;
  // Rolling about the hips, which are lower the more they lie.
  constexpr float kHips = 0.8f;
  p.offset = state.board.offset + state.board.z * (kHips + (0.35f - kHips) * state.down) - p.z * kHips;
  return p;
}

}  // namespace ssx::online
