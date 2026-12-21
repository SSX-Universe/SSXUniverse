// Holds our riding against the game's own, from rides the hosted game wrote down (record_ride in
// games/ssx3/port/game/tick.cpp: keep the two in step). Ours is a copy of the game's code, so what is off comes from what it
// is given: the course, above all. With what record_view wrote of the same race beside it, named after the ride with ".view"
// added, our camera too.
#include "stage.h"

#include "ai/airpredictor.h"
#include "bx/math3d.h"
#include "intersect/worldinttypes.h"
#include "ai/riderhandler.h"
#include "camera/cameracontroller.h"
#include "eamath.h"
#include "ssx/core/log.h"
#include "ssx/online/ssx3/style.h"
#include "ssx/platform/filesystem.h"
#include "util/surfprop.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ssx::online::ssx3 {
namespace {

using online::Length;
using online::Vec3;

const online::CourseRoute kNoRoute;  // the recording says which way is along the course

// A rider on one step of the race.
struct Line {
  int tick = 0, rider = 0, motion = 0, control = 0, surface = 0, fakie = 0, goofy = 0;
  Vec3 place, front, up, velocity, normal, lastNormal, slip, dig;
  float lean = 0, crouch = 0, brake = 0, boost = 0, snow = 0, topSpeed = 0, spin = 0, heading = 0, speedBoost = 0, pace = 1, size = 1;
  float speed = 0, acceleration = 0, braking = 0, edging = 0;
};

bool Read(const std::string& text, Line& out) {
  std::istringstream in(text);
  in >> out.tick >> out.rider >> out.motion >> out.control >> out.surface >> out.fakie >> out.goofy;
  for (Vec3* v : {&out.place, &out.front, &out.up, &out.velocity, &out.normal, &out.lastNormal, &out.slip, &out.dig}) in >> v->x >> v->y >> v->z;
  for (float* v : {&out.lean, &out.crouch, &out.brake, &out.boost, &out.snow, &out.topSpeed, &out.spin, &out.heading, &out.speedBoost, &out.pace, &out.size, &out.speed, &out.acceleration,
                   &out.braking, &out.edging}) in >> *v;
  return static_cast<bool>(in) && out.surface >= 0 && out.surface < game::eST_Num;
}

void Place(game::cRider& r, const Line& l) {
  r.Orientation.P = Four(l.place, 1.0f);
  game::t4Matrix m(game::t4Matrix::Identity);
  m.setXAxis(Four(online::Cross(l.front, l.up))), m.setYAxis(Four(l.front)), m.setZAxis(Four(l.up));
  static_cast<game::tquat&>(r.Orientation.Q) = game::matrixToQuat(m);
  r.updateOrientationImplicit();
  r.Velocity = Four(l.velocity);
  r.GroundNormal = r.DampGroundNormal = Four(l.normal), r.LastGroundNormal = Four(l.lastNormal);
  r.SlipDir = Four(l.slip), r.DigDir = Four(l.dig);
  r.SurfaceType = static_cast<game::eSurfaceType>(l.surface);
  r.SnowOffset = l.snow, r.SpinAngVel = l.spin, r.TimeWarp = l.pace;
  r.IsRidingFakie = l.fakie != 0, r.IsGoofyStance = l.goofy != 0;
}

// What the rider does in a step was settled before they moved.
void Steer(Stage& stage, const Line& l) {
  game::cRider& r = stage.Rider();
  r.Lean.Set(l.lean), r.Crouch.Set(l.crouch), r.Brake.Set(l.brake);
  r.BoostWarp = l.boost, r.TerminalVelocity = l.topSpeed, r.SpeedBoostSec = l.speedBoost;
  r.PathHeading = game::EA::Math::fATan2(r.getFront().y, r.getFront().x) - l.heading;
  stage.Rider().ControlState = static_cast<game::eControlState>(l.control);
}

void Set(Stage& stage, const Line& l) {
  stage.StreamIn(l.place * 0.01f);  // the course's world is streamed in around where the rider is, as in a race
  game::cPlayer& r = stage.Rider();
  game::tRiderBuild& build = stage.App().Build[0];
  build.Fixed = true, build.Speed = l.speed, build.Accel = l.acceleration, build.Braking = l.braking, build.Edging = l.edging, build.Scale = l.size;
  r.AnimModel->setScale(l.size, l.size);
  Place(r, l);
  r.SectionID = stage.App().Game->CourseSection;
  r.PostFinishSec = l.control == game::CS_FinishLine ? 0.0f : -1.0f;
  r.MotionState = static_cast<game::eMotionState>(l.motion);
  r.ResolveOffset = game::t4Vector::Zero;
  // Not written down: it follows the surface within a few steps.
  const game::tSurfData& surface = *stage.App().Game->SurfProps->getSurfData(r.SurfaceType);
  r.PowderDepth1G = surface.PowderDepth1G * l.size, r.PowderDepth3G = surface.PowderDepth3G * l.size;
  r.LineHint->Clear();
  if (l.motion == game::MS_Air) r.AirPredictor->startLaunchIntoAir(r.Orientation.P, r.Velocity, l.topSpeed);
  Steer(stage, l);
  r.updateSkeleton();
  // What is around the rider, which the ground under them is looked for in (cRider::updateSplit1's overlap list).
  r.updateBoundBox(0);
  r.updateOverlapList();
}

// The part of a step in which the rider moves (cRider::updateSplit5 to 9), and what it is moved over.
void Move(Stage& stage) {
  game::cPlayer& r = stage.Rider();
  if (stage.App().Game->AI->AITick % 3 == static_cast<unsigned>(r.AIIndex % 3)) r.updateOverlapList();  // as cRider::updateSplit1 refreshes it
  r.ResolveOffset = game::t4Vector::Zero;
  r.updateSplit5();
  r.updateSplit7();
  r.updateSplit8();
  ++stage.App().Game->AI->AITick;
}

struct Spread {
  std::vector<float> all;
  std::string Text() {
    if (all.empty()) return "none";
    std::sort(all.begin(), all.end());
    const auto at = [&](double part) { return all[static_cast<size_t>(part * static_cast<double>(all.size() - 1))]; };
    char text[128];
    std::snprintf(text, sizeof(text), "half within %.4g, 90%% within %.4g, 99%% within %.4g, most %.4g", at(0.5), at(0.9), at(0.99), at(1.0));
    return text;
  }
};

// The same race's camera (record_view), held against ours following the recorded rider.
void CheckCamera(const online::Ground& ground, const std::vector<Line>& ride, int count, const std::string& path) {
  constexpr int kSettles = 300;
  std::vector<u8> bytes;
  if (!platform::ReadFile(path, bytes) || ride.empty()) return;
  std::istringstream in(std::string(bytes.begin(), bytes.end()));
  size_t cursor = 0;
  Stage stage(ground, kNoRoute, ride.front().place * 0.01f, ride.front().front);
  stage.Enter();
  game::cPlayer& r = stage.Rider();
  game::cCamera& camera = *stage.Camera();
  stage.App().Game->AI->NumberOfRidersAllocated = count;
  r.ControlState = game::CS_Cruise;
  r.SectionID = stage.App().Game->CourseSection;
  game::t4Vector place, velocity;
  Spread eyes[4], looks[4];
  int steps = 0, last = -1;
  bool finished = false;
  for (std::string text; std::getline(in, text);) {
    std::istringstream line(text);
    int tick = 0, motion = 0, control = 0, shapes = 0;
    Vec3 eye, forward, hips;
    float skip = 0.0f;
    line >> tick >> motion >> control >> eye.x >> eye.y >> eye.z >> forward.x >> forward.y >> forward.z >> skip >> shapes;
    for (int i = 0; i < shapes * 4 + 40; ++i) line >> skip;
    line >> shapes >> hips.x >> hips.y >> hips.z;  // the first of the bones
    if (!line) continue;
    if (tick < last && eyes[0].all.size() > 600) break;  // its replay, with cameras we do not have
    last = tick;
    while (cursor < ride.size() && ride[cursor].tick < tick) ++cursor;
    if (cursor == ride.size() || ride[cursor].tick != tick) continue;
    const Line& l = ride[cursor];
    const bool wasInAir = r.MotionState == game::MS_Air, inAir = motion == game::MS_Air;
    stage.StreamIn(l.place * 0.01f);
    Place(r, l);
    r.Lean.Set(l.lean), r.Crouch.Set(l.crouch), r.BoostWarp = l.boost;
    r.MotionState = static_cast<game::eMotionState>(motion);
    r.AnimModel->getSkelPose()[r.HipSkelIndex].P = Four(hips, 1.0f);
    if (inAir && !wasInAir) {
      place = r.Orientation.P, velocity = r.Velocity;
      r.AirPredictor->startLaunchIntoAir(place, velocity, 120.0f * (100000.0f / 3600.0f));
      const Vec3 aside = online::Normalised(online::Cross({0, 0, 1}, l.velocity));
      r.VerticalJump = online::Dot(l.velocity, l.normal) * Length(online::Cross(aside, l.normal));
      r.HalfPipeNormal = Four(online::Normalised(Vec3{l.lastNormal.x, l.lastNormal.y, 0.0f}));
    } else if (inAir) {
      r.AirPredictor->updateFlightPath(1.0f / 60.0f, place, velocity);
    }
    // The recorder runs after the riders have moved but before the camera follows, so it wrote down the last step's view.
    if (steps >= kSettles) {
      const Vec3 look = online::Normalised(Three(camera.getDirection())), theirs = online::Normalised(forward);
      const size_t kind = motion == game::MS_Air ? 1 : motion == game::MS_Wipeout ? 2 : motion == game::MS_Railslide ? 3 : 0;
      eyes[kind].all.push_back(Length(Three(camera.getPosition()) - eye));
      looks[kind].all.push_back(Length(look - theirs) * 57.29578f);
    }
    ++steps;
    if (control == game::CS_FinishLine && !finished) camera.getChaseController()->switchCamera_EndRace(), finished = true;
    ++stage.App().Game->AI->AITick;
    camera.update();
  }
  const char* const names[] = {"on the ground", "in the air", "crashing", "on rails"};
  for (size_t i = 0; i < 4; ++i) {
    log::Info("  camera {}, {} steps, place (cm): {}", names[i], eyes[i].all.size(), eyes[i].Text());
    log::Info("  camera {}, way it looks (degrees): {}", names[i], looks[i].Text());
  }
}

}  // namespace

bool CheckRide(const online::Ground& ground, const std::string& path) {
  std::vector<u8> bytes;
  if (!platform::ReadFile(path, bytes)) return false;
  std::map<int, std::vector<Line>> riders;
  std::istringstream in(std::string(bytes.begin(), bytes.end()));
  for (std::string text; std::getline(in, text);) {
    Line line;
    if (Read(text, line)) riders[line.rider].push_back(line);
  }

  // Both start from the same place each time: for one step, and for a second on their own.
  struct Result {
    Spread place, speed, turn, up, after;
    int steps = 0, otherMotion = 0;
  } results[2];
  for (const auto& [number, lines] : riders) {
    Stage stage(ground, kNoRoute, lines.front().place * 0.01f, lines.front().front, false);
    const game::cRider& r = stage.Rider();
    const auto plain = [&](size_t i) {
      const Line &a = lines[i], &b = lines[i + 1];
      return b.tick == a.tick + 1 && a.motion == b.motion && (a.motion == game::MS_Ground || a.motion == game::MS_Air) && a.fakie == b.fakie && a.spin == 0.0f && b.spin == 0.0f && a.pace == 1.0f &&
             b.pace == 1.0f;
    };
    for (size_t i = 0; i + 1 < lines.size(); ++i) {
      if (!plain(i) || lines[i].motion != game::MS_Ground) continue;
      Result& one = results[0];
      Set(stage, lines[i]);
      Steer(stage, lines[i + 1]);
      Move(stage);
      ++one.steps;
      const Line& theirs = lines[i + 1];
      if (r.getMotionState() != game::MS_Ground) {
        ++one.otherMotion;
        continue;
      }
      one.place.all.push_back(Length(Three(r.Orientation.P) - theirs.place));
      one.speed.all.push_back(Length(Three(r.Velocity) - theirs.velocity));
      one.turn.all.push_back(Length(Three(r.getFront()) - theirs.front) * 57.29578f);
      one.up.all.push_back(Length(Three(r.getUp()) - theirs.up) * 57.29578f);
    }
    for (size_t i = 0; i + 1 < lines.size();) {  // stretches of up to a second in one way of moving
      size_t end = i;
      while (end + 1 < lines.size() && end - i < 60 && plain(end) && lines[end].motion == lines[i].motion) ++end;
      if (end - i >= 20) {
        Result& stretch = results[lines[i].motion == game::MS_Air ? 1 : 0];
        Set(stage, lines[i]);
        for (size_t k = i; k < end; ++k) {
          Steer(stage, lines[k + 1]);
          Move(stage);
        }
        stretch.after.all.push_back(Length(Three(r.Orientation.P) - lines[end].place));
      }
      i = std::max(end, i + 1);
    }
  }
  log::Info("Riding check: {} riders, {} steps on the ground, {} of which took off here only", riders.size(), results[0].steps, results[0].otherMotion);
  log::Info("  after one step, place (cm): {}", results[0].place.Text());
  log::Info("  after one step, velocity (cm/s): {}", results[0].speed.Text());
  log::Info("  after one step, front (degrees): {}", results[0].turn.Text());
  log::Info("  after one step, up (degrees): {}", results[0].up.Text());
  log::Info("  after up to a second on the ground, {} times, place (cm): {}", results[0].after.all.size(), results[0].after.Text());
  log::Info("  after up to a second in the air, {} times, place (cm): {}", results[1].after.all.size(), results[1].after.Text());
  if (riders.contains(0)) CheckCamera(ground, riders[0], static_cast<int>(riders.size()), path + ".view");
  return !riders.empty();
}

}  // namespace ssx::online::ssx3
