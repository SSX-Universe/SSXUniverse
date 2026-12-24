#pragma once

#include "ssx/online/course.h"

namespace ssx::online {

// Where the picture is taken from.
struct CameraView {
  Vec3 position;
  float yaw = 0.0f;         // radians around z, from +x towards +y
  float pitch = 0.0f;       // radians up from level
  float fieldOfView = 1.1f;  // radians, top to bottom
  float roll = 0.0f;         // radians its right side is lower

  Vec3 Forward() const;
  Vec3 Right() const;
};

// The same picture from further round `middle`, which stays where it is in it: `turn` radians around z, as yaw, then `tilt`
// radians up over it (below 0 down).
CameraView TurnedAround(const CameraView& view, Vec3 middle, float turn, float tilt);

// What the player asks of the free camera, from any device. Moves and turns are -1 to 1.
struct FreeCameraInput {
  float forward = 0.0f;
  float right = 0.0f;
  float up = 0.0f;
  float turnRight = 0.0f;
  float lookUp = 0.0f;
  float faster = 0.0f;  // 0 to 1
};

// A camera that flies anywhere, for looking at a course.
class FreeCamera {
public:
  // Puts it behind and above a place, looking along `direction`, and closer if something in `mesh` is in between.
  void LookFrom(Vec3 place, Vec3 direction, const CourseMesh& mesh);
  void Update(const FreeCameraInput& input, float dt);
  // Turns it at once, in radians (a mouse).
  void Turn(float right, float up);
  const CameraView& View() const { return view_; }

private:
  CameraView view_;
  Vec3 velocity_;
};

}  // namespace ssx::online
