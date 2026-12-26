// Where SSX Tricky's players choose a course (fe/fe3dscene.cpp, kVideoScreenModelNames; cFE3DStateVenueSel), as the room in
// which a party waits: ten screens around a middle, where the game's own camera stands and turns from one to the next.
#include "ssx/online/course_build.h"
#include "stage.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace ssx::online::tricky {
namespace {

using online::Vec3;

// In the order of kFrontEndVenueOrder. The films are named like the courses (kVenueMovieFilenames).
constexpr std::array<const char*, 10> kVenues{"gari", "snow", "elysium", "mesa", "merquer", "megaple", "aloha", "alaska", "untrack", "pipe"};
constexpr const char* kRingThings[] = {
    "mdl_videoscreen_00", "mdl_videoscreen_09", "mdl_videoscreen_08", "mdl_videoscreen_07", "mdl_videoscreen_06", "mdl_videoscreen_05", "mdl_videoscreen_04",
    "mdl_videoscreen_03", "mdl_videoscreen_02", "mdl_videoscreen_01", "mdl_medal_00",       "mdl_medal_09",       "mdl_medal_08",       "mdl_medal_07",
    "mdl_medal_06",       "mdl_medal_05",       "mdl_medal_04",       "mdl_medal_03",       "mdl_medal_02",       "mdl_medal_01"};

}  // namespace

void StandBefore(Vec3 screen, Vec3 middle, online::WaitingRoom& out) {
  Vec3 to = screen - middle;
  to = online::Normalised(Vec3{to.x, to.y, 0.0f});
  const Vec3 right{to.y, -to.x, 0.0f};
  const float yaw = std::atan2(to.y, to.x);
  out.origin = middle;
  out.middle = middle + Vec3{0.0f, 0.0f, 1.0f};
  out.camera = {.position = middle - to * 8.0f + right * 0.4f + Vec3{0.0f, 0.0f, 1.35f}, .yaw = yaw + 0.22f, .pitch = 0.035f, .fieldOfView = 0.72f};
  out.lowest = -0.135f, out.highest = 0.8f;
  // Side by side in a bow, whoever comes first in front, the others seen between them. Towards the screen, and to the right.
  constexpr Vec3 kPlaces[] = {{-0.9f, 0.0f}, {-0.4f, -0.95f}, {-0.4f, 0.95f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {0.2f, -1.75f}, {0.2f, 1.75f}, {1.2f, 0.0f}};
  for (const Vec3 place : kPlaces) {
    const Vec3 at = middle + to * place.x + right * place.y, way = out.camera.position - at;
    out.places.push_back({at, std::atan2(way.y, way.x)});
  }
}

bool LoadVenueRing(const std::string& filesDir, std::string_view courseId, online::WaitingRoom& out, std::string* error) {
  constexpr std::string_view kPrefix = "tricky/course/";
  const std::string_view code = courseId.starts_with(kPrefix) ? courseId.substr(kPrefix.size()) : std::string_view();
  const auto known = std::find(kVenues.begin(), kVenues.end(), code);
  const size_t venue = known == kVenues.end() ? 0 : static_cast<size_t>(known - kVenues.begin());
  Stage stage;
  if (!LoadStage(filesDir, kRingThings, stage, error, {venue, known == kVenues.end() ? std::string() : std::string(code)})) return false;
  Vec3 middle;
  for (size_t i = 0; i < kVenues.size(); ++i) {
    if (stage.things[i] < 0) {
      if (error) *error = "the menus' stage has no screens for the courses";
      return false;
    }
    middle = middle + stage.places[i] * (1.0f / static_cast<float>(kVenues.size()));
  }
  // They stand on what is under the camera (fecam_venueSelect_cycleRightShape).
  constexpr float kOver = 6.0f, kDeep = 40.0f;  // m
  middle.z = 0.0f;
  const Vec3 above = middle + Vec3{0.0f, 0.0f, kOver};
  if (const float hit = online::FirstHit(stage.course.world, above, above - Vec3{0.0f, 0.0f, kDeep}); hit < 1.0f) middle.z = kOver - hit * kDeep;

  out = {};
  out.course = std::move(stage.course);
  out.course.id = std::format("tricky/room/venues/{}", known == kVenues.end() ? courseId : code);
  out.course.name = "Select Venue";
  out.things.things.resize(out.course.things.size());
  for (size_t i = 0; i < out.things.things.size(); ++i) out.things.things[i].shown = out.course.things[i].shown, out.things.things[i].pieces = out.course.things[i].pieces;
  for (size_t i = 0; i < std::size(kRingThings); ++i) {
    if (stage.things[i] < 0) continue;
    online::ThingNow& thing = out.things.things[static_cast<size_t>(stage.things[i])];
    if (i >= kVenues.size()) thing.shown = false;  // nobody's medals (tFE3DStage::showMedals)
    else if (i != venue) thing.picture = 1;        // the courses are open (enableUnlockedVenues)
  }

  if (known == kVenues.end()) {
    out.screen.texture = stage.screen;
    Vec3 low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
    for (const online::CoursePart& part : out.course.world.parts) {
      if (part.thing != stage.things[venue] || out.course.materials[part.material].texture != stage.screen) continue;
      const online::Placement& place = out.course.things[static_cast<size_t>(part.thing)].pieces[part.piece];
      for (u32 i = 0; i < part.indexCount; ++i) {
        const Vec3 at = place.Point(out.course.world.vertices[out.course.world.indices[part.firstIndex + i]].position);
        low = {std::min(low.x, at.x), std::min(low.y, at.y), std::min(low.z, at.z)};
        high = {std::max(high.x, at.x), std::max(high.y, at.y), std::max(high.z, at.z)};
      }
    }
    if (high.z - low.z > 0.1f) out.screen.aspect = std::clamp(std::hypot(high.x - low.x, high.y - low.y) / (high.z - low.z), 0.25f, 4.0f);
  }

  StandBefore(stage.places[venue], middle, out);
  out.course.start = out.places[0].at, out.course.startDirection = {1.0f, 0.0f, 0.0f};
  return online::ValidCourse(out.course, error);
}

}  // namespace ssx::online::tricky
