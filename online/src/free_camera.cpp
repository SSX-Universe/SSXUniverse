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

Vec3 CameraView::Right() const { return {std::sin(yaw), -std::cos(yaw), 0.0f}; }

void FreeCamera::LookFrom(Vec3 place, Vec3 direction) {
  view_.yaw = std::atan2(direction.y, direction.x);
  view_.pitch = -0.1f;
  const Vec3 level = {std::cos(view_.yaw), std::sin(view_.yaw), 0.0f};
  view_.position = place - level * 5.0f + Vec3{0.0f, 0.0f, 2.5f};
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
