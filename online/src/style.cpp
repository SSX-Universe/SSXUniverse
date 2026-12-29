#include "ssx/online/style.h"

#include "ssx/online/course_map.h"
#include "ssx/online/sounds.h"

#include <algorithm>
#include <cmath>

namespace ssx::online {

std::unique_ptr<CourseLife> CourseDetails::NewLife(Ground&, const LifeRace&) const { return nullptr; }
std::unique_ptr<CourseSounds> CourseDetails::LoadSounds(std::string*) const { return nullptr; }
std::unique_ptr<CourseMap> CourseDetails::LoadMap(std::string*) const { return nullptr; }

namespace {

Placement Between(const Placement& from, const Placement& to, float part) {
  const auto mix = [part](Vec3 a, Vec3 b) { return a * (1.0f - part) + b * part; };
  const float size = Length(to.y);
  Vec3 y = Normalised(mix(from.y, to.y)), x = Normalised(Cross(y, mix(from.z, to.z)));
  // Turned (almost) right round within a step: there is nothing in between.
  const float turned = 0.5f * size * size;
  if (Dot(from.x, to.x) + Dot(from.y, to.y) + Dot(from.z, to.z) < -turned || !(Length(y) > 0.5f) || !(Length(x) > 0.5f)) return {to.x, to.y, to.z, mix(from.offset, to.offset)};
  return {x * size, y * size, Cross(x, y) * size, mix(from.offset, to.offset)};
}

}  // namespace

std::unique_ptr<Rider> Style::NewRider(const Ground& ground, const CourseRoute& route, std::shared_ptr<const Moves> moves, Vec3 start, Vec3 direction) const {
  const RiderSetup setup{std::move(moves), start, direction};
  return std::make_unique<Rider>(NewRiders(ground, route, {}, {&setup, 1}, {}));
}

void Between(const ThingsNow& from, const ThingsNow& to, float part, ThingsNow& at) {
  at = to;
  const auto mix = [&](Vec3 a, Vec3 b) { return a + (b - a) * part; };
  for (size_t i = 0; i < std::min(from.things.size(), to.things.size()); ++i) {
    const ThingNow& before = from.things[i];
    if (!before.shown || !to.things[i].shown || to.things[i].jumps || before.pieces.size() != to.things[i].pieces.size()) continue;
    at.things[i].strength = before.strength + (to.things[i].strength - before.strength) * part;
    for (size_t k = 0; k < before.pieces.size(); ++k) {
      const Placement &a = before.pieces[k], &b = to.things[i].pieces[k];
      // Put somewhere else rather than moved there.
      if (Length(b.offset - a.offset) > 5.0f) continue;
      at.things[i].pieces[k] = {mix(a.x, b.x), mix(a.y, b.y), mix(a.z, b.z), mix(a.offset, b.offset)};
    }
    if (before.scroll && to.things[i].scroll) {
      const Vec2 a = *before.scroll, b = *to.things[i].scroll;
      const auto slide = [part](float u, float v) { return std::abs(v - u) < 0.5f ? u + (v - u) * part : v; };  // or it began afresh
      at.things[i].scroll = Vec2(slide(a.x, b.x), slide(a.y, b.y));
    }
  }
  for (CourseSheet& sheet : at.sheets) {
    const auto before = std::find_if(from.sheets.begin(), from.sheets.end(), [&](const CourseSheet& s) { return s.number == sheet.number; });
    if (before == from.sheets.end() || before->points.size() != sheet.points.size()) continue;
    for (size_t i = 0; i < sheet.points.size(); ++i) sheet.points[i] = mix(before->points[i], sheet.points[i]);
  }
}

Correction CorrectionTo(const RiderState& is, const RiderState& was) {
  constexpr float kFar = 10.0f;            // m
  constexpr float kOtherEndFirst = 2.6f;   // radians: the board is the same way, and its other end counts as the front
  Correction to{.by = was.board.offset - is.board.offset, .velocity = was.velocity, .inAir = was.inAir, .fallen = was.fallen, .onRail = was.onRail};
  to.far = Length(to.by) > kFar;
  const Placement &a = is.board, &b = was.board;
  const Vec3 across = (Cross(Normalised(a.x), Normalised(b.x)) + Cross(Normalised(a.y), Normalised(b.y)) + Cross(Normalised(a.z), Normalised(b.z))) * 0.5f;
  const float along = (Dot(Normalised(a.x), Normalised(b.x)) + Dot(Normalised(a.y), Normalised(b.y)) + Dot(Normalised(a.z), Normalised(b.z)) - 1.0f) * 0.5f;
  const float sine = Length(across), turn = std::atan2(sine, along);
  if (sine > 1e-4f && turn < kOtherEndFirst) to.axis = across * (1.0f / sine), to.turn = turn;
  return to;
}

bool FillsTheView(const RiderState& rider, Vec3 eye) {
  constexpr float kClose = 1.0f;  // m from any of their bones: somebody's head is a sixth of the picture's height there
  return std::any_of(rider.bones.begin(), rider.bones.end(), [&](const Placement& bone) { return Length(bone.offset - eye) < kClose; });
}

RiderState Between(const RiderState& from, const RiderState& to, float part) {
  const auto mix = [part](auto a, auto b) { return a * (1.0f - part) + b * part; };
  RiderState s = to;
  if (Length(to.board.offset - from.board.offset) > 20.0f) return s;  // put somewhere else, not moved there
  s.board = Between(from.board, to.board, part);
  if (from.bones.size() == to.bones.size()) {
    for (size_t i = 0; i < s.bones.size(); ++i) s.bones[i] = Between(from.bones[i], to.bones[i], part);
  }
  if (from.shapes.size() == to.shapes.size()) {
    for (size_t i = 0; i < s.shapes.size(); ++i) s.shapes[i] = mix(from.shapes[i], to.shapes[i]);
  }
  s.sun = mix(from.sun, to.sun);
  s.inside = mix(from.inside, to.inside);
  s.fade = mix(from.fade, to.fade);
  s.seen = mix(from.seen, to.seen);
  if (Length(to.camera.position - from.camera.position) > 20.0f) return s;  // it shows somebody else now
  s.camera.position = mix(from.camera.position, to.camera.position);
  s.camera.yaw = from.camera.yaw + std::remainder(to.camera.yaw - from.camera.yaw, 6.2831853f) * part;
  s.camera.pitch = mix(from.camera.pitch, to.camera.pitch);
  s.camera.roll = from.camera.roll + std::remainder(to.camera.roll - from.camera.roll, 6.2831853f) * part;
  s.camera.fieldOfView = mix(from.camera.fieldOfView, to.camera.fieldOfView);
  return s;
}

}  // namespace ssx::online
