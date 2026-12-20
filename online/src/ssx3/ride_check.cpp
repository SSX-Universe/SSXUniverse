// Holds our riding against the game's own, from rides the hosted game wrote down (record_ride in
// games/ssx3/port/game/tick.cpp: keep the two in step). With what record_view wrote of the same race beside it, named after
// the ride with ".view" added, our camera too.
#include "riding.h"
#include "surfaces.h"
#include "ssx/core/log.h"
#include "ssx/online/ssx3/style.h"
#include "ssx/platform/filesystem.h"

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

// The game's own numbers (ai/riderstates.h).
const online::CourseRoute kNoRoute;  // the recording says which way is along the course
constexpr int kMotionGround = 0, kMotionAir = 1;
constexpr int kControlCruise = 0, kControlWindUp = 2, kControlBump = 3, kControlCrash = 8;

struct Line {
  int tick = 0, rider = 0, motion = 0, control = 0;
  Riding::Body body;
  Abilities abilities;
  Riding::Balls pose;
  float spin = 0.0f, speedBoost = 0.0f, pace = 1.0f;
};

bool Read(const std::string& text, Line& out) {
  std::istringstream in(text);
  int kind = 0, fakie = 0, goofy = 0;
  in >> out.tick >> out.rider >> out.motion >> out.control >> kind >> fakie >> goofy;
  Riding::Body& b = out.body;
  for (Vec3* v : {&b.at.offset, &b.at.y, &b.at.z, &b.velocity, &b.normal, &b.lastNormal, &b.slip, &b.dig}) in >> v->x >> v->y >> v->z;
  float heading = 0.0f;
  in >> b.lean.value >> b.crouch.value >> b.brake.value >> b.boost >> b.snow >> b.topSpeed >> out.spin >> heading >> out.speedBoost >> out.pace >>
      out.abilities.size >> out.abilities.speed >> out.abilities.acceleration >> out.abilities.braking >> out.abilities.edging;
  for (Vec3& v : out.pose) in >> v.x >> v.y >> v.z;
  if (!in) return false;
  b.at.x = online::Cross(b.at.y, b.at.z);
  b.kind = kind >= 0 && kind < static_cast<int>(online::GroundKind::Count) ? static_cast<online::GroundKind>(kind) : online::GroundKind::PackedSnow;
  // Not written down: they follow the surface within a few steps.
  b.depth1 = SurfaceOf(b.kind).depth1 * out.abilities.size;
  b.depth3 = SurfaceOf(b.kind).depth3 * out.abilities.size;
  b.fakie = fakie != 0;
  b.goofy = goofy != 0;
  b.onPath = std::max(1.0f - std::abs(heading) / 1.5707963f, 0.0f);
  b.motion = out.motion == kMotionGround ? Riding::Motion::Ground : out.motion == kMotionAir ? Riding::Motion::Air : Riding::Motion::Still;
  b.control = out.control == kControlWindUp ? Riding::Control::WindUp : out.control == kControlCruise ? Riding::Control::Cruise : Riding::Control::Air;
  return true;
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
  constexpr size_t kHips = 0;  // which bone
  constexpr int kMotionCrash = 2, kMotionRail = 4, kControlFinish = 10, kSettles = 300;
  std::vector<u8> bytes;
  if (!platform::ReadFile(path, bytes)) return;
  std::istringstream in(std::string(bytes.begin(), bytes.end()));
  size_t cursor = 0;
  RideCamera camera(ground);
  Flight flight;
  Filmed f;
  f.riders = count;
  Vec3 place, velocity;
  Spread eyes[4], looks[4];  // by Filmed::Motion
  int steps = 0, last = -1;
  for (std::string text; std::getline(in, text);) {
    std::istringstream line(text);
    int tick = 0, motion = 0, control = 0, shapes = 0;
    Vec3 eye, forward;
    float skip = 0.0f;
    line >> tick >> motion >> control >> eye.x >> eye.y >> eye.z >> forward.x >> forward.y >> forward.z >> skip >> shapes;
    for (int i = 0; i < shapes * 4 + 40; ++i) line >> skip;
    line >> shapes;
    for (size_t i = 0; i < kHips * 7; ++i) line >> skip;
    line >> f.hips.x >> f.hips.y >> f.hips.z;
    if (!line) continue;
    if (tick < last && eyes[0].all.size() > 600) break;  // its replay, with cameras we do not have
    last = tick;
    while (cursor < ride.size() && ride[cursor].tick < tick) ++cursor;
    if (cursor == ride.size() || ride[cursor].tick != tick) continue;
    const Riding::Body& b = ride[cursor].body;
    const bool wasInAir = f.motion == Filmed::Motion::Air;
    f.at = b.at, f.velocity = b.velocity, f.normal = b.normal, f.lastNormal = b.lastNormal, f.kind = b.kind;
    f.boost = b.boost, f.crouch = b.crouch.value, f.lean = b.lean.value;
    f.motion = motion == kMotionAir ? Filmed::Motion::Air : motion == kMotionRail ? Filmed::Motion::Rail : motion == kMotionCrash ? Filmed::Motion::Crash : Filmed::Motion::Ground;
    const bool inAir = f.motion == Filmed::Motion::Air;
    if (inAir && !wasInAir) {
      place = b.at.offset, velocity = b.velocity;
      flight.Start(place, velocity);
      f.jump = JumpOf(b.velocity, b.normal);
      f.pipeNormal = online::Normalised(Vec3{b.lastNormal.x, b.lastNormal.y, 0.0f});
    } else if (inAir) {
      flight.Step(ground, place, velocity);
    }
    SeeFlight(flight, f);
    // The recorder runs after the riders have moved but before the camera follows, so it wrote down the last step's view.
    if (steps >= kSettles) {
      const Vec3 look = camera.Way(), theirs = online::Normalised(forward);
      const size_t kind = static_cast<size_t>(f.motion);
      eyes[kind].all.push_back(Length(camera.Eye() - eye));
      looks[kind].all.push_back(Length(look - theirs) * 57.29578f);
      log::Debug("  camera: step {}, motion {}, off by {:.1f} cm, {:.2f} degrees, {:.2f} of them up, ours {:.1f} from the hips, theirs {:.1f}", tick, motion, eyes[kind].all.back(),
                 looks[kind].all.back(), (look.z - theirs.z) * 57.3f, Length(camera.Eye() - f.hips), Length(eye - f.hips));
    }
    ++steps;
    if (control == kControlFinish) camera.Finish();
    camera.Step(f);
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
  // Steps on which a rider begins to bump into something or to crash, there and here.
  int both = 0, onlyThere = 0, onlyHere = 0, sameWay = 0;
  for (const auto& [number, lines] : riders) {
    Riding riding(ground, kNoRoute, nullptr, {}, {1, 0, 0});
    const auto set = [&](const Line& from) {
      riding.SetAbilities(from.abilities);
      Riding::Body body = from.body;
      online::GroundHit hit;
      const Vec3 place = body.at.offset * 0.01f, normal = body.normal;
      if (ground.Nearest(place - normal, place + normal * 2.0f, 0.333f, hit)) body.patch = hit.patch;
      riding.SetNow(body);
    };
    // What the rider does in a step was settled before they moved, so it comes from the line after.
    const auto steer = [&](const Line& to) {
      Riding::Body b = riding.Now();
      b.lean = to.body.lean;
      b.crouch = to.body.crouch;
      b.brake = to.body.brake;
      b.boost = to.body.boost;
      b.topSpeed = to.body.topSpeed;
      b.onPath = to.body.onPath;
      b.control = to.body.control;
      riding.Steered(b);
      riding.SetPose(&to.pose);
    };
    const auto plain = [&](size_t i) {  // nothing in it that isn't ported yet
      const Line &a = lines[i], &b = lines[i + 1];
      return b.tick == a.tick + 1 && a.motion == b.motion && (a.motion == kMotionGround || a.motion == kMotionAir) && a.body.fakie == b.body.fakie &&
             a.spin == 0.0f && b.spin == 0.0f && a.speedBoost == 0.0f && a.pace == 1.0f && b.pace == 1.0f;
    };
    for (size_t i = 0; i + 1 < lines.size(); ++i) {
      if (!plain(i) || lines[i].motion != kMotionGround) continue;
      Result& r = results[0];
      set(lines[i]);
      steer(lines[i + 1]);
      riding.Move();
      ++r.steps;
      const Riding::Body &ours = riding.Now(), &theirs = lines[i + 1].body;
      if (ours.motion != Riding::Motion::Ground) {
        ++r.otherMotion;
        continue;
      }
      const float off = Length(ours.at.offset - theirs.at.offset), speed = Length(ours.velocity - theirs.velocity);
      r.place.all.push_back(off);
      r.speed.all.push_back(speed);
      r.turn.all.push_back(Length(ours.at.y - theirs.at.y) * 57.29578f);
      r.up.all.push_back(Length(ours.at.z - theirs.at.z) * 57.29578f);
    }
    for (size_t i = 0; i + 1 < lines.size(); ++i) {
      const Line &from = lines[i], &to = lines[i + 1];
      const auto hit = [](int control) { return control == kControlBump || control == kControlCrash; };
      if (to.tick != from.tick + 1 || (from.motion != kMotionGround && from.motion != kMotionAir) || hit(from.control)) continue;
      set(from);
      Line before = to;
      before.body.control = from.body.control;
      steer(before);
      riding.Move();
      const Riding::Control now = riding.Now().control;
      const bool here = now == Riding::Control::Bump || now == Riding::Control::Crash, there = hit(to.control);
      if (here && there) ++both, sameWay += (now == Riding::Control::Crash) == (to.control == kControlCrash);
      else if (here) ++onlyHere;
      else if (there) ++onlyThere;
      if (here || there) {
        log::Debug("  hit: step {}, rider {}, {} there, {} here, at {:.1f} {:.1f} {:.1f}, speed {:.0f} to {:.0f} there, {:.0f} here", to.tick, number, to.control,
                   static_cast<int>(now), from.body.at.offset.x * 0.01f, from.body.at.offset.y * 0.01f, from.body.at.offset.z * 0.01f,
                   Length(from.body.velocity), Length(to.body.velocity), Length(riding.Now().velocity));
      }
    }
    for (size_t i = 0; i + 1 < lines.size();) {  // stretches of up to a second in one way of moving
      size_t end = i;
      while (end + 1 < lines.size() && end - i < 60 && plain(end) && lines[end].motion == lines[i].motion) ++end;
      if (end - i >= 20) {
        Result& r = results[lines[i].motion == kMotionAir ? 1 : 0];
        set(lines[i]);
        for (size_t k = i; k < end; ++k) {
          steer(lines[k + 1]);
          riding.Move();
        }
        r.after.all.push_back(Length(riding.Now().at.offset - lines[end].body.at.offset));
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
  log::Info("  hits: {} there and here ({} of them ending the same way), {} there only, {} here only", both, sameWay, onlyThere, onlyHere);
  if (riders.contains(0)) CheckCamera(ground, riders[0], static_cast<int>(riders.size()), path + ".view");
  return !riders.empty();
}

}  // namespace ssx::online::ssx3
