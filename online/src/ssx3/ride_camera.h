#pragma once

// SSX 3's own race camera (game/camera, copied from it), following a rider of ours. In the game's units: centimetres.
#include "ssx/online/free_camera.h"
#include "ssx/online/ground.h"

#include <memory>

namespace ssx::online::ssx3 {

// What the camera goes by.
struct Filmed {
  enum class Motion : u8 { Ground, Air, Crash, Rail };
  Motion motion = Motion::Ground;
  online::Placement at;  // x right, y front, z up
  online::Vec3 hips;
  online::Vec3 velocity;
  online::Vec3 normal{0, 0, 1}, lastNormal{0, 0, 1};  // the ground's
  online::Vec3 pipeNormal{1, 0, 0};                   // out of the wall they jumped off
  online::GroundKind kind = online::GroundKind::PackedSnow;
  bool slides = false;  // along the ground, in a crash
  float boost = 0.0f, crouch = 0.0f, lean = 0.0f, jump = 0.0f;
  // The flight they are on: whether its end is known, how long it is and how much of it is behind them, in seconds.
  bool landing = false;
  float flight = 0.0f, flown = 0.0f;
  online::Vec3 landNormal, landVelocity;
  int riders = 1;  // in the race
};

class RideCamera {
public:
  explicit RideCamera(const online::Ground& ground);
  ~RideCamera();
  void Snap();    // the next step starts over behind the rider, as after being put somewhere
  void Finish();  // the race is over: round the rider from now on
  void Step(const Filmed& rider);
  online::Vec3 Eye() const;
  online::Vec3 Way() const;  // unit length
  online::CameraView View() const;  // in the online engine's units

private:
  struct Parts;
  std::unique_ptr<Parts> p_;
};

}  // namespace ssx::online::ssx3
