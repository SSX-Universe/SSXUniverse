#include "ssx/online/free_camera.h"

#include <algorithm>
#include <cmath>

namespace ssx::online {
namespace {

constexpr float kSpeed = 25.0f;       // m/s
constexpr float kFastSpeed = 250.0f;
constexpr float kTurnSpeed = 2.2f;    // rad/s
constexpr float kMaxPitch = 1.5f;     // short of straight up or down
constexpr float kResponse = 8.0f;     // 1/s: how quickly the speed follows the stick

}  // namespace

Vec3 CameraView::Forward() const {
  return {std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch)};
}

Vec3 CameraView::Right() const {
  const Vec3 level{std::sin(yaw), -std::cos(yaw), 0.0f};
  return roll == 0.0f ? level : level * std::cos(roll) - Cross(level, Forward()) * std::sin(roll);
}

CameraView TurnedAround(const CameraView& view, Vec3 middle, float turn, float tilt) {
  CameraView out = view;
  Vec3 to = view.position - middle;
  const float c = std::cos(turn), s = std::sin(turn);
  to = {to.x * c - to.y * s, to.x * s + to.y * c, to.z};
  out.yaw = std::remainder(view.yaw + turn, 6.2831853f);
  out.pitch = std::clamp(view.pitch - tilt, -kMaxPitch, kMaxPitch);
  // Around the picture's level axis, by as much as it looks further down.
  const float down = view.pitch - out.pitch;
  const Vec3 ahead{std::cos(out.yaw), std::sin(out.yaw), 0.0f};
  const float along = Dot(to, ahead);
  const Vec3 side = to - ahead * along - Vec3{0.0f, 0.0f, to.z};
  const float cd = std::cos(down), sd = std::sin(down);
  to = side + ahead * (along * cd + to.z * sd) + Vec3{0.0f, 0.0f, to.z * cd - along * sd};
  out.position = middle + to;
  return out;
}

void FreeCamera::LookFrom(Vec3 place, Vec3 direction, const CourseMesh& mesh) {
  view_.yaw = std::atan2(direction.y, direction.x);
  view_.pitch = -0.1f;
  const Vec3 level = {std::cos(view_.yaw), std::sin(view_.yaw), 0.0f};
  const Vec3 above = place + Vec3{0.0f, 0.0f, 2.5f};
  const Vec3 back = level * -5.0f;
  const float clear = FirstHit(mesh, above, above + back);
  view_.position = above + back * (clear < 1.0f ? clear * 0.8f : 1.0f);  // not right up against a hillside
  velocity_ = {};
}

void FreeCamera::Turn(float right, float up) {
  view_.yaw = std::remainder(view_.yaw - right, 6.2831853f);
  view_.pitch = std::clamp(view_.pitch + up, -kMaxPitch, kMaxPitch);
}

void FreeCamera::Update(const FreeCameraInput& input, float dt) {
  Turn(input.turnRight * kTurnSpeed * dt, input.lookUp * kTurnSpeed * dt);
  Vec3 wanted = view_.Forward() * input.forward + view_.Right() * input.right + Vec3{0.0f, 0.0f, input.up};
  if (const float length = Length(wanted); length > 1.0f) wanted = wanted * (1.0f / length);
  wanted = wanted * (kSpeed + (kFastSpeed - kSpeed) * std::clamp(input.faster, 0.0f, 1.0f));
  velocity_ = velocity_ + (wanted - velocity_) * (1.0f - std::exp(-kResponse * dt));
  view_.position = view_.position + velocity_ * dt;
}

}  // namespace ssx::online
