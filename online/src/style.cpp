#include "ssx/online/style.h"

#include <cmath>

namespace ssx::online {

RiderState Between(const RiderState& from, const RiderState& to, float part) {
  const auto mix = [part](auto a, auto b) { return a * (1.0f - part) + b * part; };
  RiderState s = to;
  if (Length(to.board.offset - from.board.offset) > 20.0f) return s;  // put somewhere else, not moved there
  s.board.offset = mix(from.board.offset, to.board.offset);
  s.board.y = Normalised(mix(from.board.y, to.board.y));
  s.board.x = Normalised(Cross(s.board.y, mix(from.board.z, to.board.z)));
  // Turned right round within a step: there is nothing in between.
  if (!(Length(s.board.y) > 0.5f) || !(Length(s.board.x) > 0.5f)) s.board.x = to.board.x, s.board.y = to.board.y;
  s.board.z = Cross(s.board.x, s.board.y);
  s.crouch = mix(from.crouch, to.crouch);
  s.down = mix(from.down, to.down);
  s.tumble = mix(from.tumble, to.tumble);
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
