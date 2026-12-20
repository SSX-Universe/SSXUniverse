#include "ride_camera.h"

#include "ai/rider.h"
#include "bx/bxutil.h"
#include "camera/camera.h"
#include "camera/cameracontroller.h"
#include "eamath.h"
#include "ssx/core/log.h"

#include <cmath>
#include <vector>

namespace ssx::online::ssx3 {

using online::Vec3;

namespace {

game::t4Vector Four(Vec3 v, float w = 0.0f) { return {v.x, v.y, v.z, w}; }
Vec3 Three(const game::t4Vector& v) { return {v.x, v.y, v.z}; }

class Course final : public game::cGroundTest {
public:
  explicit Course(const online::Ground& ground) : ground_(ground) {}
  float terrainIntersect(const game::cWorldLine& line, game::tIntersectInfo& info) const override {
    hits_.clear();
    ground_.Hits(Three(line.Start) * 0.01f, Three(line.End) * 0.01f, hits_);
    const online::GroundHit* best = nullptr;
    const auto off = [&](const online::GroundHit& hit) { return std::abs(hit.along - line.Wanted); };
    for (const online::GroundHit& hit : hits_) {  // the snow only, not what stands on it
      if (hit.patch < ground_.PatchCount() && (!best || off(hit) < off(*best))) best = &hit;
    }
    if (!best) return -1.0f;
    info.Inorm = Four(best->normal);
    return best->along;
  }

private:
  const online::Ground& ground_;
  mutable std::vector<online::GroundHit> hits_;
};

}  // namespace

struct RideCamera::Parts {
  explicit Parts(const online::Ground& ground) : course(ground) {
    size_t pipe = 0;
    for (size_t i = 0; i < ground.PatchCount(); ++i) pipe += ground.Patch(static_cast<u32>(i)).halfpipe;
    rider.OnHalfPipeCourse = pipe * 4 > ground.PatchCount();
    log::Debug("Camera: {} of {} patches are of a halfpipe", pipe, ground.PatchCount());
    rider.World = &course;
  }
  Course course;
  game::cRider rider;
  std::unique_ptr<game::cCamera> camera;
  bool snap = true, finish = false, finished = false;
};

RideCamera::RideCamera(const online::Ground& ground) : p_(std::make_unique<Parts>(ground)) {}
RideCamera::~RideCamera() = default;

void RideCamera::Snap() { p_->snap = true; }
void RideCamera::Finish() { p_->finish = true; }

void RideCamera::Step(const Filmed& f) {
  game::cRider& r = p_->rider;
  r.Position = Four(f.at.offset, 1.0f), r.HipPosition = Four(f.hips, 1.0f), r.Velocity = Four(f.velocity);
  r.Side = Four(f.at.x), r.Front = Four(f.at.y), r.Up = Four(f.at.z);
  r.GroundNormal = Four(f.normal), r.LastGroundNormal = Four(f.lastNormal), r.HalfPipeNormal = Four(f.pipeNormal);
  r.Lean.Value = f.lean, r.Crouch.Value = f.crouch, r.BoostWarp = f.boost, r.VerticalJump = f.jump;
  switch (f.motion) {
    case Filmed::Motion::Ground: r.MotionState = game::MS_Ground; break;
    case Filmed::Motion::Air: r.MotionState = game::MS_Air; break;
    case Filmed::Motion::Crash: r.MotionState = game::MS_Wipeout; break;
    case Filmed::Motion::Rail: r.MotionState = game::MS_Railslide; break;
  }
  static_assert(static_cast<int>(online::GroundKind::Count) == game::eST_Num && static_cast<int>(online::GroundKind::OffTrack) == game::eST_Impassable);
  r.SurfaceType = static_cast<game::eSurfaceType>(f.kind);
  game::cAirPredictor& flight = r.Predictor;
  flight.SimDone = f.landing, flight.TotalAirTime = f.flight, flight.CurAirTime = f.flown;
  flight.GuessLandNormal = Four(f.landNormal), flight.GuessLandVelocity = Four(f.landVelocity);
  r.NumRiders = f.riders;
  ++r.Tick;

  if (!p_->camera) {
    game::BXsrand(1);  // the shaking is the same each time
    p_->camera.reset(new game::cCamera(0));
    p_->camera->init(game::EA::Math::kPi / 4.0f, 30.0f, 30000.0f, 0, &r);  // cGameViewMan
  } else if (p_->snap) {
    p_->camera->getChaseController()->snapCurrent();
  }
  p_->snap = false;
  if (p_->finish && !p_->finished) p_->camera->getChaseController()->switchCamera_EndRace();
  p_->finished = p_->finish;
  if (f.motion == Filmed::Motion::Crash && f.slides) {  // cWipeoutControl::updateGround
    p_->camera->shakeCamera(game::eCST_Wipeout, game::rampStep(0.0f, 100.0f, game::cps2kph(~r.Velocity)), 0.0f);
  }
  p_->camera->update();
}

Vec3 RideCamera::Eye() const { return Three(p_->camera->getPosition()); }
Vec3 RideCamera::Way() const { return online::Normalised(Three(p_->camera->getDirection())); }

online::CameraView RideCamera::View() const {
  const Vec3 way = Way();
  // The game's angle is half of what a 4:3 picture shows across; ours is the whole of what any shows up and down.
  return {.position = Eye() * 0.01f,
          .yaw = std::atan2(way.y, way.x),
          .pitch = std::atan2(way.z, std::hypot(way.x, way.y)),
          .fieldOfView = 2.0f * std::atan(std::tan(p_->camera->getFOV()) * 0.75f)};
}

}  // namespace ssx::online::ssx3
