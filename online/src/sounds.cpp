#include "ssx/online/sounds.h"

#include <cmath>

namespace ssx::online {

float AzimuthFrom(const CameraView& ear, Vec3 place) {
  const Vec3 to = place - ear.position;
  if (std::hypot(to.x, to.y) < 0.001f) return 0.0f;
  return std::remainder(ear.yaw - std::atan2(to.y, to.x), 6.2831853f);  // yaw turns to the left
}

}  // namespace ssx::online
