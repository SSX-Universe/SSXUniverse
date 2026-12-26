#include "bx/core/hashname.h"
#include "object/animrecord.h"
#include "object/keyframeanim.h"
#include "ssx/core/log.h"
#include "stage.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ssx::online::tricky {

using online::Vec3;

bool StageCamera::Find(const Stage& stage, const std::string& name) {
  const auto* camera = game::ps2_ptr_cast<const game::tPS2Camera*>(stage.files->course.Play().Resolver.RefMan.findCameraByHash(game::bxStringHash(name.c_str())));
  if (!camera || !camera->Animation) {
    log::Warn("SSX Tricky: the menus' stage has no camera {}", name);
    return false;
  }
  camera_ = camera;
  seconds_ = std::clamp(camera->AnimLength / 30.0f, 0.0f, 60.0f);
  return true;
}

// cFE3DCameraScripted::render.
online::CameraView StageCamera::At(float seconds) const {
  constexpr float kPi = std::numbers::pi_v<float>;
  game::cCamAnimFrame frame;
  frame.setAnimRecord(camera_->Animation, 0.0f);
  frame.update(std::clamp(seconds, 0.0f, seconds_));
  game::t3Vector angles;
  game::t4Vector position;
  float focal = 0.0f;
  frame.getAngles(angles), frame.getPosition(position), frame.getFocalLength(focal);
  game::t4Matrix view = game::t4Matrix::Identity;
  view.Rows[1].Vector.Y = 0.0f, view.Rows[2].Vector.Y = 1.0f;
  view.Rows[1].Vector.Z = 1.0f, view.Rows[2].Vector.Z = 0.0f;
  view.rotate(game::t4Vector(1.0f, 0.0f, 0.0f, 0.0f), angles.Vector.X * kPi / 180.0f - kPi / 2.0f);
  view.rotate(game::t4Vector(0.0f, 0.0f, 1.0f, 0.0f), angles.Vector.Z * kPi / 180.0f);
  view.rotate(game::t4Vector(0.0f, 1.0f, 0.0f, 0.0f), angles.Vector.Y * kPi / 180.0f);
  // What it sees at its right, above it and before it are the columns.
  const auto column = [&](auto of) { return Vec3{of(view.Rows[0].Vector), of(view.Rows[1].Vector), of(view.Rows[2].Vector)}; };
  const Vec3 right = column([](const auto& v) { return v.X; }), up = column([](const auto& v) { return v.Y; }), ahead = column([](const auto& v) { return v.Z; });
  // The game takes the angle for half of the picture's width, which is 4:3 (SetViewportPerspective).
  const float half = focal > 0.0f ? std::atan(8.9979506f / focal) * 2.0f : kPi / 4.0f;
  online::CameraView out;
  out.position = Vec3{position.Vector.X, position.Vector.Y, position.Vector.Z} * 0.01f;
  out.yaw = std::atan2(ahead.y, ahead.x);
  out.pitch = std::asin(std::clamp(ahead.z, -1.0f, 1.0f));
  out.roll = std::atan2(-right.z, up.z);
  out.fieldOfView = 2.0f * std::atan(std::tan(std::clamp(half, 0.05f, 1.4f)) * 0.75f);
  return out;
}

}  // namespace ssx::online::tricky
