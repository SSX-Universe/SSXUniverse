// SSX Tricky's courses for SSX Online: the checks in front of the game's own code, and what its scripts do, on small files
// made up here.
#include "course_check.h"
#include "course_files.h"
#include "course_life.h"
#include "course_scripts.h"
#include "film.h"
#include "game/bx/core/hashname.h"
#include "guest_riders.h"
#include "path/pathsys.h"
#include "port/graphics_light.h"
#include "ride/camera_files.h"
#include "ride/race_stage.h"
#include "ride/party_wire.h"
#include "ride/show.h"
#include "letters.h"
#include "riders.h"
#include "stage.h"
#include "standing.h"
#include "ssx/online/content.h"
#include "ssx/online/course_build.h"
#include "ssx/online/ground.h"
#include "ssx/online/hud.h"
#include "ssx/online/sounds.h"
#include "ssx/online/ssx3/style.h"
#include "ssx/online/tricky/content.h"
#include "ssx/online/tricky/style.h"
#include "test_framework.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

using namespace ssx;
using namespace ssx::online;

namespace {

struct File {
  std::vector<u8> bytes;
  explicit File(size_t size) : bytes(size) {}
  void Put(size_t at, i32 v) { std::memcpy(bytes.data() + at, &v, 4); }
  void Put(size_t at, float v) { std::memcpy(bytes.data() + at, &v, 4); }
};

constexpr size_t kThings = 0x90, kModel = 0x400;

// Three things of one model without any meshes.
File SmallData() {
  File f(0x500);
  f.bytes[3] = 1;
  f.Put(0x0C, 3), f.Put(0x18, 1), f.Put(0x2C, 1);
  f.Put(0x44, 0x90), f.Put(0x48, static_cast<i32>(kThings));
  f.Put(0x50, 0x3A0), f.Put(0x54, 0x3A0), f.Put(0x58, 0x3B0), f.Put(0x5C, 0x3B0), f.Put(0x60, 0x3B0), f.Put(0x64, 0x3B0);
  f.Put(0x68, 0x3C0), f.Put(0x6C, static_cast<i32>(kModel)), f.Put(0x84, 0x500);
  for (size_t i = 0; i < 3; ++i) {
    for (size_t k = 0; k < 4; ++k) f.Put(kThings + i * 0x100 + k * 20, 1.0f);
    f.Put(kThings + i * 0x100 + 0xC4, -1), f.Put(kThings + i * 0x100 + 0xC8, -1);
  }
  f.Put(kModel, 0x40), f.Put(kModel + 8, 0x34);
  return f;
}

// Its scripts: 0 moves the thing it runs on once, 1 runs 0 on the second thing, 2 takes a thing away, 3 slides its texture.
// The first thing slides from the start and runs 1 when it is hit, and races are without the third.
File SmallScripts() {
  File f(0x600);
  f.bytes[4] = 0, f.bytes[5] = 0x15;
  const size_t rows = 0x50, scripts = 0x100, commands = scripts + 4 * 8, named = 0x400, about = 0x460, which = 0x500;
  f.Put(0x10, static_cast<i32>(rows)), f.Put(0x18, 0x580), f.Put(0x20, 0x580), f.Put(0x24, 4), f.Put(0x28, static_cast<i32>(scripts));
  f.Put(0x2C, 1), f.Put(0x30, static_cast<i32>(named)), f.Put(0x38, static_cast<i32>(about)), f.Put(0x3C, 3), f.Put(0x40, static_cast<i32>(which)), f.Put(0x48, 0x580);
  for (size_t i = 0; i < 7; ++i) f.Put(rows + i * 4, i == 0 ? 3 : i == 1 ? 1 : -1);
  size_t at = commands;
  const auto script = [&](size_t entry) { f.Put(entry, 1), f.Put(entry + 4, static_cast<i32>(at - commands)); };
  const auto command = [&](std::vector<i32> words) {
    for (const i32 w : words) f.Put(at, w), at += 4;
  };
  script(scripts), command({0, 0x2C, 0x100, 0, 0, 0, 0, 0, 0, 0, 0});
  script(scripts + 8), command({7, 16, 1, 0});
  script(scripts + 16), command({0, 16, 5, 2});
  script(scripts + 24), command({0, 0x24, 10, 0, 0, 0, 0, 0, 0});
  script(named), command({7, 16, 2, 2});
  std::memcpy(f.bytes.data() + named + 8, "racemode", 8);
  for (size_t i = 0; i < 3; ++i) {
    f.Put(about + i * 0x18 + 8, 0x00A10000);  // seen, hit and solid from the start
    f.bytes[about + i * 0x18 + 0x10] = 2;
    const i32 row = i == 0 ? 0 : 0xFFFF;
    f.Put(about + i * 0x18 + 0x14, row);
    f.Put(which + i * 4, static_cast<i32>(i));
  }
  return f;
}

}  // namespace

SSX_TEST(TrickyCourseFilesAreCheckedFirst) {
  std::string why;
  std::vector<u8> good = SmallData().bytes;
  CHECK(tricky::CheckCourseData(good, &why));
  CHECK(why.empty());
  // Whatever is wrong, the game's code must not get to see it.
  const struct {
    size_t at;
    i32 value;
  } damage[] = {{0x00, 0}, {0x0C, 0x7FFFFFFF}, {0x48, 0x40000000}, {0x48, 0x92}, {0x50 - 4 - 0x20, 0x7FFFFFFF}, {0x68, 0x4FE}, {kThings + 0xC0, 1}, {kThings + 0xF0, 9},
                {kThings + 0xC4, 3}, {kThings, 0x7FC00000}, {kModel, 0}, {kModel + 4, 100}, {kModel + 0xC, 7}};
  for (const auto& d : damage) {
    File bad = SmallData();
    bad.Put(d.at, d.value);
    CHECK(!tricky::CheckCourseData(bad.bytes, &why));
    CHECK(!why.empty());
  }
  for (size_t size = 0; size < 0x440; size += 0x24) {
    std::vector<u8> cut(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(size));
    CHECK(!tricky::CheckCourseData(cut, &why));
  }
  CHECK(tricky::CheckCourseScripts(SmallScripts().bytes, 3, 0, &why));
  CHECK(!tricky::CheckCourseScripts(SmallScripts().bytes, 4, 0, &why));  // another course's
  CHECK(!tricky::CheckCourseScripts({}, 0, 0, &why));
  CHECK(!tricky::CheckCoursePaths({}, &why));
}

// Two groups side by side, 16 m each way, the second with nothing in it. In the first, one of the 16 inodes has two lights.
SSX_TEST(TrickyLightListsAreReadAndChecked) {
  constexpr size_t kGroups = 0x54, kGroup = 0x60, kNodes = kGroup + 0x58, kNode = kNodes + (2 * 4 + 1) * 0x4C, kList = kNodes + 16 * 0x4C;
  File f(kList + 8);
  f.Put(4, -1600.0f), f.Put(8, 3200.0f), f.Put(0x28, 1600.0f), f.Put(0x2C, 2), f.Put(0x30, 1), f.Put(0x34, 2), f.Put(0x44, 4), f.Put(0x4C, static_cast<i32>(kGroups));
  f.Put(kGroups, static_cast<i32>(kGroup)), f.Put(kGroup + 0x38, 0x58);
  f.bytes[kNode + 0x2E] = 2, f.Put(kNode + 0x44, static_cast<i32>(kList - kGroup));
  f.Put(kList, 6), f.Put(kList + 4, 3);
  std::string why;
  const CourseLampMap map = tricky::ReadLightLists(f.bytes, 7, &why);
  CHECK(why.empty() && map.size == 4.0f && map.across == 8 && map.down == 4 && map.first.size() == 33);
  if (map.first.size() != 33) return;
  const auto at = [&](float x, float y) {
    const auto lights = map.At({x, y, 50.0f});
    return std::vector<u32>(lights.begin(), lights.end());
  };
  CHECK(at(-11.9f, 40.1f) == (std::vector<u32>{6, 3}) && at(-8.1f, 43.9f) == (std::vector<u32>{6, 3}));
  CHECK(at(-12.1f, 41.0f).empty() && at(-10.0f, 39.9f).empty() && at(-10.0f, 44.1f).empty() && at(5.0f, 41.0f).empty());
  CHECK(at(-1e9f, 1e9f).empty() && at(NAN, 0.0f).empty());
  const auto refused = [&](std::span<const u8> file, u32 lights) {
    why.clear();
    return tricky::ReadLightLists(file, lights, &why).size == 0.0f && !why.empty();
  };
  CHECK(refused(f.bytes, 6));  // the course has no light 6
  for (size_t size = 0; size < f.bytes.size(); size += 7) CHECK(refused(std::span<const u8>(f.bytes).first(size), 7));
  std::mt19937 random(3);
  for (int i = 0; i < 3000; ++i) {  // whatever it gives holds together
    File bad = f;
    for (int k = 0; k < 3; ++k) bad.bytes[random() % (i % 2 ? 0x60 : bad.bytes.size())] = static_cast<u8>(random());
    const CourseLampMap m = tricky::ReadLightLists(bad.bytes, 7, nullptr);
    if (m.size == 0.0f) continue;
    CHECK(m.first.size() == size_t{m.across} * m.down + 1 && m.first.back() == m.lamps.size());
    for (int k = 0; k < 20; ++k) (void)m.At({static_cast<float>(random() % 100) - 50.0f, static_cast<float>(random() % 100), 0.0f});
  }
}

// One group. Its first part always has thing 2 and in showoffs 0 and 2 as well, its last always 1.
SSX_TEST(TrickyRacesDoWithoutTheShowoffsThings) {
  constexpr size_t kGroups = 0x54, kGroup = 0x60, kNodes = kGroup + 0x58, kLast = kNodes + 15 * 0x4C, kLists = kNodes + 16 * 0x4C;
  File f(kLists + 16);
  f.Put(0x28, 10000.0f), f.Put(0x2C, 1), f.Put(0x30, 1), f.Put(0x34, 1), f.Put(0x4C, static_cast<i32>(kGroups)), f.Put(kGroups, static_cast<i32>(kGroup)), f.Put(kGroup + 0x38, 0x58);
  f.bytes[kNodes + 0x26] = 1, f.bytes[kNodes + 0x28] = 3, f.Put(kNodes + 0x38, static_cast<i32>(kLists - kGroup));
  f.bytes[kLast + 0x26] = 1, f.bytes[kLast + 0x28] = 1, f.Put(kLast + 0x38, static_cast<i32>(kLists + 12 - kGroup));
  f.Put(kLists, 2), f.Put(kLists + 4, 0), f.Put(kLists + 8, 2), f.Put(kLists + 12, 1);
  std::string why;
  CHECK((tricky::ReadCourseParts(f.bytes, 4, &why).showoffs == std::vector<bool>{true, false, false, false}) && why.empty());
  CHECK(tricky::ReadCourseParts(f.bytes, 2, &why).showoffs.empty() && !why.empty());  // the course has no thing 2
  for (size_t size = 0; size < f.bytes.size(); size += 7) CHECK(tricky::ReadCourseParts(std::span<const u8>(f.bytes).first(size), 4, nullptr).showoffs.empty());
  std::mt19937 random(5);
  for (int i = 0; i < 3000; ++i) {
    File bad = f;
    for (int k = 0; k < 3; ++k) bad.bytes[random() % (i % 2 ? 0x60 : bad.bytes.size())] = static_cast<u8>(random());
    const size_t count = tricky::ReadCourseParts(bad.bytes, 4, nullptr).showoffs.size();
    CHECK(count == 0 || count == 4);
  }
}

// What stands turned keeps its lights in its own space: its normals are lit as they are stored.
SSX_TEST(TrickyLightsKeepTheirStrength) {
  namespace gfx = tricky::game::port::gfx;
  using tricky::game::t4Matrix;
  t4Matrix ways = t4Matrix::Identity, colours = t4Matrix::Identity;
  for (int r = 0; r < 4; ++r) ways.Rows[r].Vector = {}, colours.Rows[r].Vector = {};
  ways.Rows[0].Vector.X = 0.5f;  // the first light, along x and half as long as usual
  colours.Rows[0].Vector.X = 100.0f, colours.Rows[3].Vector.X = 10.0f;
  const gfx::LightRig rig = gfx::model_light_rig(ways, colours);
  u8 lit[3], unlit[3];
  const float to[3] = {1, 0, 0}, away[3] = {-1, 0, 0};
  gfx::light_colour(rig, to, lit), gfx::light_colour(rig, away, unlit);
  CHECK(lit[0] == 60 && unlit[0] == 10 && lit[1] == 0);
}

SSX_TEST(TrickyStageCamerasAreCheckedFirst) {
  constexpr size_t kList = 0x440, kCamera = 0x450, kMoves = kCamera + 0x58, kChannel = kMoves + 0x28;
  const auto small = [] {
    File f = SmallData();
    f.Put(0x38, 1), f.Put(0x78, static_cast<i32>(kList)), f.Put(0x7C, static_cast<i32>(kCamera));
    f.Put(kCamera, 0x58 + 0x28 + 0x20), f.Put(kCamera + 0x50, 30.0f), f.Put(kCamera + 0x54, 0x58);
    f.Put(kMoves + 0x18, 2), f.Put(kMoves + 0x1C, 1), f.Put(kMoves + 0x20, 0x24), f.Put(kMoves + 0x24, 0x28);
    f.Put(kChannel, 1), f.Put(kChannel + 4, 8);
    return f;
  };
  std::string why;
  std::vector<u8> good = small().bytes;
  CHECK(tricky::CheckCourseData(good, &why, true));
  const struct {
    size_t at;
    i32 value;
  } damage[] = {{0x38, 2}, {0x38, 0x7FFFFFFF}, {0x78, 0x4FF}, {0x7C, 0}, {kList, 4}, {kCamera, 8}, {kCamera, 0x1000}, {kCamera + 0x50, 0x7FC00000}, {kCamera + 0x54, 0x1000},
                {kMoves + 0x18, 3}, {kMoves + 0x1C, 100}, {kMoves + 0x24, 0x2000}, {kChannel, 0}, {kChannel + 4, 0x2000}};
  for (const auto& d : damage) {
    File bad = small();
    bad.Put(d.at, d.value);
    CHECK(!tricky::CheckCourseData(bad.bytes, &why, true));
    File course = small();
    course.Put(d.at, d.value);
    CHECK(tricky::CheckCourseData(course.bytes, &why));  // which has no use for them
  }
}

SSX_TEST(TrickyTextsAreRead) {
  File f(0x60);
  f.Put(0x10, 0x14), f.Put(0x20, 2), f.Put(0x24, 0x20), f.Put(0x28, 0x7FFFFFFF);
  f.bytes[0x34] = 'B', f.bytes[0x36] = 'X';
  CHECK(tricky::LanguageText(f.bytes, 0) == u"BX");
  CHECK(tricky::LanguageText(f.bytes, 1).empty() && tricky::LanguageText(f.bytes, 2).empty() && tricky::LanguageText({}, 0).empty());
  f.Put(0x10, -4);
  CHECK(tricky::LanguageText(f.bytes, 0).empty());
}

SSX_TEST(TrickyMenusLightWhoIsLookedAt) {
  const Vec3 right{1, 0, 0}, up{0, 0, 1}, ahead{0, 1, 0};
  const LightAround bright = tricky::MenuLight(true, right, up, ahead), plain = tricky::MenuLight(false, right, up, ahead);
  CHECK(bright.At(up).x > 4.0f && plain.At(up).x > 0.0f && plain.At(up).x < 0.5f);
  CHECK(bright.At({0, -0.6f, -0.8f}).z > bright.At({0, -0.6f, -0.8f}).x);  // bluish from below and in front
  const LightAround turned = tricky::MenuLight(true, {0, 1, 0}, up, {-1, 0, 0});  // it goes round with the camera
  CHECK(std::abs(turned.At({0.6f, 0, 0.8f}).x - bright.At({0, -0.6f, 0.8f}).x) < 0.001f);
}

SSX_TEST(TrickyScriptsDriveTheirThings) {
  std::string why;
  tricky::ResolvedCourse course;
  CHECK(course.Resolve(SmallData().bytes, &why));
  CHECK(course.AddScripts(SmallScripts().bytes, &why));
  const tricky::CourseScripts race(course.Data(), course.Scripts(), false), points(course.Data(), course.Scripts(), true);
  CHECK(race.Of(0).scrolls && !race.Of(0).gone && !race.Of(0).animates);
  CHECK(race.Of(0).hit && !race.Of(0).changes);
  CHECK(!race.Of(1).animates && race.Of(1).changes && !race.Of(1).hit);  // as a door that riders open
  CHECK(race.Of(2).gone);
  CHECK(!points.Of(2).gone);
  CHECK(!tricky::CourseScripts(course.Data(), course.Scripts(), false, "ShowoffMode").Of(2).gone);  // begun by another script
  const tricky::CourseScripts without(course.Data(), course.Scripts(), true, {}, [](int i) { return i == 0; });
  CHECK(without.Of(0).gone && !without.Of(0).scrolls && !without.Of(0).hit && !without.Of(1).gone);
}

namespace {

// The small course as one that can be ridden: its first thing is a box to ride into, which takes the second away.
struct Lively {
  Course course;
  Ground ground;
  std::shared_ptr<const CourseDetails> details;
  std::shared_ptr<tricky::CourseFiles> kept;
  bool good = false;

  explicit Lively(File scripts, bool passes, File data = SmallData()) {
    auto files = std::make_shared<tricky::CourseFiles>();
    kept = files;
    std::string why;
    good = files->course.Resolve(data.bytes, &why) && files->course.AddScripts(scripts.bytes, &why);
    SolidShape box;
    box.low = {-1, -1, -1}, box.high = {1, 1, 1};
    for (int i = 0; i < 8; ++i) box.points.push_back({i & 1 ? 1.0f : -1.0f, i & 2 ? 1.0f : -1.0f, i & 4 ? 1.0f : -1.0f});
    for (const std::array<u32, 3> face : {std::array<u32, 3>{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}}) box.faces.push_back(face);
    course.solidShapes.push_back(box);
    course.things.resize(2, {.pieces = {Placement{}}});
    course.solids.push_back({.shape = 0, .passes = passes, .known = 0});
    course.solids.push_back({.shape = 0, .place = {.offset = {20, 0, 0}}, .thing = 0, .loose = true, .known = 1});
    good = good && ValidCourse(course, &why);
    ground = Ground(course.ground, course.solidShapes, course.solids, course.motions, course.paths, course.rails);
    details = tricky::MakeCourseDetails(files, {{.instance = 0, .thing = 1}, {.instance = 1, .thing = 0}}, {});
  }
};

// As SmallScripts, but what is hit takes the second thing away.
File Taking() {
  File f = SmallScripts();
  const size_t second = 0x120 + 0x2C;  // script 1's command: run script 2 on the second thing
  f.Put(second + 12, 2);
  f.Put(0x50, -1);  // and nothing drives the first, which would be asked instead
  return f;
}

}  // namespace

SSX_TEST(TrickyThingsAnswerWhoRidesIntoThem) {
  for (const bool passes : {true, false}) {
    Lively it(Taking(), passes);
    CHECK(it.good);
    const std::unique_ptr<CourseLife> life = it.details->NewLife(it.ground, {.kind = EventKind::Slopestyle, .riders = 2});
    CHECK(life != nullptr);
    CHECK_EQ(life->Things().things.size(), size_t{2});
    const auto there = [&] {
      std::vector<Touch> touches;
      const std::array<Ball, 1> ball{Ball{{20, 0, 0}, 1.5f}};
      it.ground.TouchesThings({ball[0], ball}, touches);
      return !touches.empty();
    };
    std::vector<LifeRider> riders(2);
    riders[0] = {.known = true, .here = true, .board = {.offset = {0, 0, 50}}, .velocity = {5, 0, 0}};
    for (int i = 0; i < 5; ++i) life->Step(riders, RidePhase::Riding, 0.0f);
    CHECK(there() && life->Things().things[0].shown);
    // One of another machine rides in: here, they count for what nobody bumps into and for what they do.
    riders[1] = {.known = true, .board = {.offset = {0, 0, 0}}, .velocity = {5, 0, 0}};
    life->Step(riders, RidePhase::Riding, 0.0f);
    CHECK(!there() && !life->Things().things[0].shown);
    // A new race has everything back.
    const std::unique_ptr<CourseLife> again = it.details->NewLife(it.ground, {.kind = EventKind::Slopestyle, .riders = 2});
    CHECK(there() && again->Things().things[0].shown);
  }
}

SSX_TEST(TrickySolidThingsAnswerTheStyle) {
  Lively it(Taking(), false);
  const std::unique_ptr<CourseLife> life = it.details->NewLife(it.ground, {.kind = EventKind::Race, .riders = 1});
  LifeRider me{.known = true, .here = true, .board = {.offset = {0, 0, 50}}, .velocity = {5, 0, 0}};
  life->Step({&me, 1}, RidePhase::Riding, 0.0f);
  CHECK(life->Things().things[0].shown);
  (void)life->Met({.rider = 0, .solid = 0, .normal = {-1, 0, 0}, .velocity = {5, 0, 0}});
  (void)life->Met({.rider = 9, .solid = 77});  // nobody, and nothing
  life->Step({&me, 1}, RidePhase::Riding, 0.0f);
  CHECK(!life->Things().things[0].shown);
}

SSX_TEST(TrickyThingsAreHeardWhenHit) {
  Lively it(Taking(), false);
  auto* own = static_cast<tricky::game::tInstanceRecord*>(it.kept->course.File().Instances);
  const std::unique_ptr<CourseLife> life = it.details->NewLife(it.ground, {.kind = EventKind::Race, .riders = 1});
  const LifeRider me{.known = true, .here = true, .board = {.offset = {0, 0, 50}}, .velocity = {5, 0, 0}};
  const LifeHit hit{.rider = 0, .solid = 0, .place = {1, 2, 3}, .normal = {-1, 0, 0}, .velocity = {5, 0, 0}};
  life->Step({&me, 1}, RidePhase::Riding, 0.0f);
  (void)life->Met(hit);
  CHECK(life->TakeNoises().empty());  // one without a sound of its own
  own[0].Audio = reinterpret_cast<tricky::game::tInstanceAudio*>(own);  // only that it has one is looked at
  (void)life->Met(hit);
  const std::vector<LifeNoise> noises = life->TakeNoises();
  CHECK(noises.size() == 1 && noises[0].thing == 0 && noises[0].sound < 0 && std::abs(noises[0].speed - 5.0f) < 1e-3f && std::abs(noises[0].place.z - 50.0f) < 1e-3f);
  own[0].Audio = nullptr;
}

// The first thing takes itself away as somebody comes near: from the next square, not from the one after that.
SSX_TEST(TrickyThingsWaitForSomebodyNear) {
  File scripts = Taking();
  scripts.Put(0x50, 2);  // its script 2, which takes it away
  Lively it(scripts, false);
  const tricky::CourseScripts found(it.kept->course.Data(), it.kept->course.Scripts(), false);
  CHECK(found.WhenNear() == std::vector<int>{0} && found.Of(0).changes && !found.Of(0).gone);
  it.kept->parts = {.showoffs = {false, false, false}, .in = {{0, 3}}, .corner = {}, .size = 100.0f, .across = 4, .down = 1};
  const auto details = tricky::MakeCourseDetails(it.kept, {{.instance = 0, .thing = 0}}, {}, found.WhenNear());
  const std::unique_ptr<CourseLife> life = details->NewLife(it.ground, {.kind = EventKind::Race, .riders = 1});
  LifeRider me{.known = true, .here = true, .board = {.offset = {150, 50, 90}}};
  life->Step({&me, 1}, RidePhase::Riding, 0.0f);
  CHECK(life->Things().things[0].shown);
  me.board.offset.x = 250;
  life->Step({&me, 1}, RidePhase::Riding, 0.0f);
  CHECK(!life->Things().things[0].shown);
}

// What only showoffs have sleeps in a race: nobody sees or meets it, and its scripts don't run.
SSX_TEST(TrickyShowoffsThingsSleepInRaces) {
  for (const bool race : {true, false}) {
    Lively it(SmallScripts(), false);
    it.kept->parts.showoffs = {false, true, false};
    const std::unique_ptr<CourseLife> life = it.details->NewLife(it.ground, {.kind = race ? EventKind::Race : EventKind::Slopestyle, .riders = 1});
    CHECK_EQ(life->Things().things[0].shown, !race);
    CHECK_EQ(life->Met({.rider = 0, .solid = 1, .normal = {-1, 0, 0}, .velocity = {5, 0, 0}}).there, !race);
  }
}

namespace {

// As SmallScripts, but what is hit does this one thing instead.
File Doing(i32 command, i32 a, i32 b) {
  File f = SmallScripts();
  const size_t second = 0x120 + 0x2C;
  f.Put(second, command), f.Put(second + 4, 16), f.Put(second + 8, a), f.Put(second + 12, b);
  f.Put(0x50, -1);
  return f;
}

i32 Bits(float v) {
  i32 out = 0;
  std::memcpy(&out, &v, 4);
  return out;
}

}  // namespace

SSX_TEST(TrickyScriptsGiveTimeAndShakeTheView) {
  using Kind = LifeGift::Kind;
  const auto gifts = [](const File& scripts, EventKind kind) {
    Lively it(scripts, true);
    CHECK(it.good);
    const std::unique_ptr<CourseLife> life = it.details->NewLife(it.ground, {.kind = kind, .riders = 1});
    const LifeRider me{.known = true, .here = true, .velocity = {5, 0, 0}};
    life->Step({&me, 1}, RidePhase::Riding, 0.0f);
    std::vector<LifeGift> all = life->TakeGifts();
    std::erase_if(all, [](const LifeGift& g) { return g.kind == Kind::Push || g.kind == Kind::Shift; });
    return all;
  };
  const std::vector<LifeGift> time = gifts(Doing(16, Bits(5.0f), 0), EventKind::Slopestyle);
  CHECK_EQ(time.size(), size_t{1});
  CHECK(time[0].kind == Kind::Time && time[0].amount == 5.0f);
  CHECK(gifts(Doing(16, Bits(5.0f), 0), EventKind::Race).empty());  // its races have no limit
  const std::vector<LifeGift> shake = gifts(Doing(23, Bits(2.0f), Bits(0.25f)), EventKind::Race);
  CHECK_EQ(shake.size(), size_t{1});
  CHECK(shake[0].kind == Kind::Shake && shake[0].seconds == 2.0f && shake[0].amount == 0.25f);
}

SSX_TEST(TrickyScriptsSwitchRails) {
  File data = SmallData();
  data.Put(0x20, 1), data.Put(0x24, 1), data.Put(0x5C, 0x440), data.Put(0x60, 0x480);
  data.Put(0x440 + 0x18, 0x00010001), data.Put(0x440 + 0x1C, 1);  // on, and on from the start
  data.Put(0x480 + 0x50, -1), data.Put(0x480 + 0x54, -1);
  for (const i32 rail : {0, 1, -1}) {  // the last two are none
    Lively it(Doing(25, rail, 0), true, data);
    CHECK(it.good);
    CoursePath along;
    along.pieces.push_back({.c = {{{}, {}, {1, 0, 0}, {0, 0, 9}}}, .along = {0, 0, 1, 0}, .length = 1.0f});
    along.length = 1.0f;
    it.course.paths.push_back(along);
    it.course.rails.push_back({.path = 0, .known = 0});
    it.ground = Ground(it.course.ground, it.course.solidShapes, it.course.solids, it.course.motions, it.course.paths, it.course.rails);
    std::unique_ptr<CourseLife> life = it.details->NewLife(it.ground, {.kind = EventKind::Race, .riders = 1});
    CHECK(it.ground.Rail(0).on);
    const LifeRider me{.known = true, .here = true, .velocity = {5, 0, 0}};
    life->Step({&me, 1}, RidePhase::Riding, 0.0f);
    CHECK_EQ(it.ground.Rail(0).on, rail != 0);
    RailHit hit;
    CHECK_EQ(it.ground.NearestRail({0.5f, 0, 9}, 1.0f, hit), rail != 0);
    life.reset();
    life = it.details->NewLife(it.ground, {.kind = EventKind::Race, .riders = 1});
    CHECK(it.ground.Rail(0).on);  // a new race
  }
}

// A whole peak of SSX 3's has more ways than any of the game's own courses.
SSX_TEST(TrickyFindsItsWayAmongMany) {
  constexpr int kWays = 900;
  std::vector<tricky::game::cPath::tPathNode> node(1);
  node[0].Dir = tricky::game::t3Vector(1.0f, 0.0f, 0.0f), node[0].Len = 100.0f;
  std::vector<tricky::game::cAIPath> lines(kWays);
  std::vector<tricky::game::cEventPath> ways(kWays);
  const auto fill = [&](tricky::game::cPath& path, int i) {
    const float y = static_cast<float>(i) * 1000.0f;
    path.NumNodes = 1, path.Nodes = node.data(), path.NumEvents = 0, path.Events = nullptr;
    path.Start = path.MinBound = tricky::game::t3Vector(0.0f, y, 0.0f), path.MaxBound = tricky::game::t3Vector(100.0f, y, 0.0f);
  };
  for (int i = 0; i < kWays; ++i) fill(lines[static_cast<size_t>(i)], i), fill(ways[static_cast<size_t>(i)], i), lines[static_cast<size_t>(i)].IsResetPath = i % 2;
  tricky::game::cPathSys paths{};
  paths.NumAIPaths = paths.NumTrackPaths = kWays, paths.AIPaths = lines.data(), paths.TrackPaths = ways.data();
  const tricky::game::t4Vector at(50.0f, 850300.0f, 0.0f, 1.0f);
  tricky::game::cAIPath* near[6]{};
  tricky::game::cEventPath* along[3]{};
  CHECK(paths.getNearAIPaths(at, near, 6, 0) == 6 && near[0] == &lines[850]);
  CHECK(paths.getNearResetPaths(at, near, 6) == 6 && near[0] == &lines[851]);
  CHECK(paths.getNearTrackPaths(at, along, 3) == 3 && along[0] == &ways[850]);
}

SSX_TEST(TrickyScriptsSlideTextures) {
  File scripts = SmallScripts();
  const size_t slide = 0x120 + 0x2C + 16 + 16;  // script 3's command
  for (size_t word = 4; word < 9; ++word) scripts.Put(slide + word * 4, word < 8 ? 0.5f : 100.0f);
  Lively it(scripts, true);
  CHECK(it.good);
  const std::unique_ptr<CourseLife> life = it.details->NewLife(it.ground, {.kind = EventKind::Race, .riders = 1});
  const LifeRider nobody;
  const auto slid = [&] { return life->Things().things[1].scroll.value_or(Vec2(-1, -1)); };
  for (int i = 0; i < 10; ++i) life->Step({&nobody, 1}, RidePhase::Riding, 0.0f);
  const Vec2 first = slid();
  for (int i = 0; i < 7; ++i) life->Step({&nobody, 1}, RidePhase::Riding, 0.0f);
  CHECK(first.x != slid().x || first.y != slid().y);
}

// A picture stays as it is in the middle of a wider screen, with itself again beside it, darker.
SSX_TEST(PicturesFitOnScreens) {
  Image red{.width = 2, .height = 2};
  for (int i = 0; i < 4; ++i) red.rgba.insert(red.rgba.end(), {200, 0, 0, 255});
  const Image out = online::OnScreen(red, 2.0f);
  CHECK(out.width == out.height * 2 && out.rgba.size() == size_t{out.width} * out.height * 4);
  const auto at = [&](u32 x, u32 y) { return out.rgba[(size_t{y} * out.width + x) * 4]; };
  CHECK(at(out.width / 2, out.height / 2) >= 198 && at(out.width / 2, 0) >= 198);
  CHECK(at(0, out.height / 2) > 0 && at(0, out.height / 2) < 100 && at(out.width - 1, 0) < 100);
  CHECK(online::OnScreen({}, 2.0f).Empty() && online::OnScreen(red, 0.0f).Empty());
  CHECK(online::OnScreen({.width = 4, .height = 4}, 1.0f).Empty());  // less than it says
}

// The lobby's view of any of the screens is the one of the first, turned around the middle.
SSX_TEST(TrickyLobbyLooksAtEveryScreenAlike) {
  using online::Vec3;
  const Vec3 middle{3.0f, -500.0f, 1.2f};
  const auto before = [&](int i) {
    const float at = static_cast<float>(i) * 0.62831853f;
    online::WaitingRoom room;
    tricky::StandBefore(middle + Vec3{std::cos(at) * 85.0f, std::sin(at) * 85.0f, 22.0f}, middle, room);
    return room;
  };
  const online::WaitingRoom first = before(0);
  CHECK(first.places.size() >= 6 && first.lowest < first.highest);
  for (int i = 0; i < 10; ++i) {
    const online::WaitingRoom room = before(i);
    const online::CameraView turned = online::TurnedAround(first.camera, first.middle, static_cast<float>(i) * 0.62831853f, 0.0f);
    CHECK(online::Length(turned.position - room.camera.position) < 0.01f);
    CHECK(std::abs(std::remainder(turned.yaw - room.camera.yaw, 6.2831853f)) < 0.001f);
    for (const auto& place : room.places) {
      const Vec3 to = place.at - room.camera.position;
      CHECK(place.at.z == middle.z && online::Length(place.at - middle) < 2.5f);
      // Beside the menu, and facing whoever looks.
      const float ahead = online::Dot(to, room.camera.Forward()), right = online::Dot(to, room.camera.Right());
      CHECK(ahead > 4.0f && right / ahead > -0.1f && right / ahead < 0.6f);
      CHECK(std::cos(place.facing) * to.x + std::sin(place.facing) * to.y < 0.0f);
    }
    // Not from under the floor, however it is turned.
    CHECK(online::TurnedAround(room.camera, room.middle, 1.0f, room.lowest + room.camera.pitch).position.z > middle.z + 0.1f);
  }
}

SSX_TEST(TrickyFilmsAreRead) {
  // Two pictures of one block: red with a blue corner, then all blue.
  std::vector<u8> film;
  for (const u8 rest : {u8{0}, u8{0x55}}) {
    const u8 picture[] = {'S', 'S', 'S', 'F', 32, 0, 0, 0, 0x60, 0, 0, 0, 4, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x00, 0xF8, 0x1F, 0x00, u8(rest | 1), rest, rest, rest};
    film.insert(film.end(), std::begin(picture), std::end(picture));
  }
  const std::vector<Image> pictures = tricky::DecodeFilm(film);
  CHECK_EQ(pictures.size(), size_t{2});
  CHECK_EQ(pictures[0].width, 4u);
  CHECK(pictures[0].rgba[0] == 0 && pictures[0].rgba[2] == 255 && pictures[0].rgba[4] == 255 && pictures[0].rgba[6] == 0);
  CHECK(pictures[1].rgba[4] == 0 && pictures[1].rgba[6] == 255);
  // Cut off anywhere, or with anything else in its place, it only has fewer.
  for (size_t size = 0; size < film.size(); ++size) CHECK(tricky::DecodeFilm(std::span(film).first(size)).size() < 2);
  for (size_t at = 0; at < 24; ++at) {
    for (const u8 value : {u8{0}, u8{7}, u8{255}}) {
      std::vector<u8> bad = film;
      bad[at] = value;
      CHECK(tricky::DecodeFilm(bad).size() <= 2);
    }
  }
}

SSX_TEST(TrickyScriptsMayBeDamaged) {
  // Each word of the scripts in turn, as large, as small and as odd as it gets: a script may do nothing, but never crash.
  std::string why;
  for (size_t at = 0x50; at < 0x420; at += 4) {
    for (const i32 value : {0x7FFFFFFF, -1, 3}) {
      File file = SmallScripts();
      file.Put(at, value);
      tricky::ResolvedCourse course;
      CHECK(course.Resolve(SmallData().bytes, &why));
      if (!course.AddScripts(file.bytes, &why)) continue;
      const tricky::CourseScripts scripts(course.Data(), course.Scripts(), false);
      CHECK(!scripts.Of(1).gone || at >= 0x100);
      // And while somebody rides there.
      Lively it(file, true);
      if (!it.good) continue;
      const std::unique_ptr<CourseLife> life = it.details->NewLife(it.ground, {.kind = EventKind::Race, .riders = 1});
      const LifeRider me{.known = true, .here = true, .velocity = {5, 0, 0}};
      for (int i = 0; i < 3; ++i) life->Step({&me, 1}, i == 0 ? RidePhase::Waiting : RidePhase::Riding, 0.0f);
      (void)life->TakeGifts();
    }
  }
}

// What riders of other games turn to in the air on Tricky's courses is what Tricky's own turn to.
SSX_TEST(TrickyGroundIsToLandOn) {
  using online::tricky::RidersTurnTo;
  namespace game = online::tricky::game;
  for (const int surface : {game::eST_Snow_Packed, game::eST_Snow_DeepPowder, game::eST_Ice_Surface, game::eST_Rock_Surface, game::eST_Metal_Surface, game::eST_Chute}) CHECK(RidersTurnTo(surface));
  for (const int surface : {game::eST_Undefined, game::eST_Reset, game::eST_Rock_WipeOut, game::eST_NoCollision}) CHECK(!RidersTurnTo(surface));
}

// Pipes and slides are metal: SSX 3's riders strike sparks on them and throw up no snow.
SSX_TEST(TrickySlidesAreMetal) {
  using online::tricky::KindOf;
  namespace game = online::tricky::game;
  for (const int surface : {game::eST_Metal_Surface, game::eST_Chute, game::eST_Chute_Plain}) CHECK(KindOf(surface) == GroundKind::Metal);
  CHECK(KindOf(game::eST_Snow_Packed) == GroundKind::PackedSnow && KindOf(game::eST_Ice_Surface) == GroundKind::Ice && KindOf(999) == GroundKind::PackedSnow);
}

SSX_TEST(TrickyCoursesHaveTheirOwnIds) {
  CHECK_EQ(tricky::OnlineCourseId("gari"), std::string("tricky/course/gari"));
  const auto content = tricky::MakeOnlineContent("no such folder");
  CHECK_EQ(std::string(content->GameId()), "tricky");
  Course course;
  Character rider;
  std::string error;
  CHECK(!content->LoadCourse("tricky/course/gari", course, &error) && !error.empty());
  error.clear();
  CHECK(!content->LoadCourse("tricky/course/nowhere", course, &error) && !error.empty());
  CHECK(!content->LoadCourse("ssx3/course/ARA1", course, &error));
  for (const char* id : {"tricky/course/gari", "tricky/course/nowhere", "ssx3/course/ARA1", ""}) {
    error.clear();
    CHECK(!content->LoadSky(id, course, &error) && !error.empty());
    error.clear();
    online::WaitingRoom room;
    CHECK(!content->LoadWaitingRoom(id, room, &error) && !error.empty());
  }
  error.clear();
  CHECK(!content->LoadCharacter("tricky/rider/zoe", "", rider, &error) && !error.empty());
}

SSX_TEST(GamesTakeInEachOthersCourses) {
  const auto style = ssx3::MakeOnlineStyle("no such folder");
  Course course;
  course.id = "other/course/one";
  course.startDirection = {1, 0, 0};
  style->AdaptCourse(course);  // without its files it has nothing to put in, but the course stays a good one
  std::string error;
  CHECK(ValidCourse(course, &error));
  CHECK_EQ(course.riderLight.values.size(), size_t{1});
  Character rider;
  CHECK(!style->AdaptCharacter(rider, &error) && !error.empty());
  // Whose tracks there are goes by who is played: SSX Tricky's riders bring theirs, and have shadows on every course.
  course.tracks = {.texture = 0};
  tricky::MakeOnlineStyle("no such folder")->AdaptCourse(course);
  CHECK(course.tracks.texture < 0 && course.look.shadow > 0.0f && course.look.ridersNearer > 0.0f);
  style->AdaptCourse(course);
  CHECK(course.look.shadow > 0.0f && course.look.ridersNearer == 0.0f);
}

SSX_TEST(TrickyOutfitsAreReadBack) {
  using tricky::Outfit;
  CHECK(Outfit::Read("") == Outfit{});
  CHECK(Outfit{}.Text().empty());
  const Outfit one{6, 11};
  CHECK_EQ(one.Text(), "7-12");
  CHECK(Outfit::Read(one.Text()) == one);
  // They come from other players too.
  for (const char* bad : {"0-1", "1-0", "8-1", "1-13", "-", "1", "1-", "-1", "1-1 ", "a-b", "99999999999-1", "1--1"}) CHECK(!Outfit::Read(bad));
}

SSX_TEST(TrickyAnimationsAreCheckedFirst) {
  // One animation with one part of two shapes, which stay as they are.
  constexpr size_t kHeader = 12, kRecord = 0x24;
  File f(kHeader + 2 * kRecord + 8 + 8);
  const size_t offsets = kHeader + 2 * kRecord, data = offsets + 8;
  f.bytes[2] = 3;  // a record more than are used
  f.bytes.resize(f.bytes.size() + kRecord);
  f.Put(4, static_cast<i32>(offsets)), f.Put(8, static_cast<i32>(data));
  f.Put(kHeader, static_cast<i32>(tricky::game::bxStringHash("one")));
  f.bytes[kHeader + 9] = 1, f.bytes[kHeader + 10] = 5;
  f.bytes[kHeader + kRecord + 8] = 4;
  std::vector<tricky::RiderJoints::Part> parts(1);
  parts[0].id = 4, parts[0].shapes = 2;
  const std::vector<std::string> names{"one"}, others{"two"};
  std::string error;
  CHECK(tricky::CheckClips(f.bytes, parts, names, &error));
  CHECK(!tricky::CheckClips(f.bytes, parts, others, &error));  // it isn't there
  File far = f;
  far.Put(offsets + 4, 1 << 20);  // a track outside of the file
  CHECK(!tricky::CheckClips(far.bytes, parts, names, &error));
  parts[0].shapes = 100000;
  CHECK(!tricky::CheckClips(f.bytes, parts, names, &error));
  parts[0].shapes = 2;
  for (size_t size = 0; size < offsets; ++size) CHECK(!tricky::CheckClips(std::span(f.bytes).first(size), parts, names, &error));
}

SSX_TEST(TrickyCameraFilesAreCheckedFirst) {
  // One camera and one script, as the game's files have them: a header with where each kind begins, then records that say where
  // the next is, with a name.
  std::vector<u8> file(0x20 + 0x20 + 0x174 + 0x20 + 0x374, 0xBE);  // what nobody set is what was in the memory
  const auto put = [&file](size_t at, i32 value) { std::memcpy(file.data() + at, &value, 4); };
  constexpr i32 kCamera = 0x20, kScript = kCamera + 0x20 + 0x174;
  for (size_t kind = 0; kind < 8; ++kind) put(4 * kind, -1);
  put(4, kCamera), put(12, kScript);
  for (const i32 record : {kCamera, kScript}) put(static_cast<size_t>(record), -1), put(static_cast<size_t>(record) + 8, record + 0x20);
  constexpr size_t kCount = kScript + 0x20 + 0x370;
  put(kCount, 20);
  std::string error;
  std::vector<u8> good = file;
  CHECK(tricky::ReadyCameraFile(good, &error));
  CHECK(good[kCamera + 0x1F] == 0);  // its name ends
  // The camera's target was nobody.
  i32 target = -1;
  std::memcpy(&target, good.data() + kCamera + 0x20 + 4, 4);
  CHECK(target == 0);
  // More parts than there is room for, a record that comes after itself, one outside of the file, and a file cut short.
  std::vector<u8> bad = file;
  bad[kCount] = 21;
  CHECK(!tricky::ReadyCameraFile(bad, &error));
  bad = file, bad[kCamera] = 0x20, bad[kCamera + 1] = bad[kCamera + 2] = bad[kCamera + 3] = 0;
  CHECK(!tricky::ReadyCameraFile(bad, &error));
  bad = file, bad[6] = 0x10;
  CHECK(!tricky::ReadyCameraFile(bad, &error));
  for (size_t size = 0; size < file.size(); size += 13) {
    bad.assign(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(size));
    CHECK(!tricky::ReadyCameraFile(bad, &error));
  }
}

SSX_TEST(TrickyRidersAreCheckedFirst) {
  // A body with its feet, and a board with its two ends.
  tricky::RiderJoints mac;
  mac.rider = 3, mac.size = 0.75f, mac.parts.resize(2);
  mac.parts[0].id = 0, mac.parts[1].id = 0;
  CHECK(!tricky::CanRide(mac));  // the same part twice
  mac.parts.clear();
  CHECK(!tricky::CanRide(mac));  // nobody at all
  // The game's trick books have one size, whatever is in them.
  const std::vector<u8> book(10080);
  CHECK(tricky::ReadTrickBooks(book));
  CHECK(!tricky::ReadTrickBooks(std::span(book).first(10079)));
  CHECK(!tricky::ReadTrickBooks({}));
}

SSX_TEST(TrickyShowoffsHaveTheirOwnTimes) {
  const auto style = tricky::MakeOnlineStyle();
  const EventRules race{}, showoff{.kind = EventKind::Slopestyle};
  CHECK(!style->TimeLimit("tricky/course/gari", race));
  const auto limit = style->TimeLimit("tricky/course/gari", showoff);
  CHECK(limit && *limit > 30.0 && *limit < 600.0);
  CHECK(!style->TimeLimit("tricky/course/none", showoff));
  CHECK(!style->TimeLimit("ssx3/course/ARA1", showoff));  // what it lasts there is that game's to say
  const auto details = tricky::MakeCourseDetails(nullptr, {}, {});  // and here to whoever asks, whatever they ride by
  CHECK(details->TimeLimit("tricky/course/gari", EventKind::Slopestyle) == limit && !details->TimeLimit("tricky/course/gari", EventKind::Race));
  CHECK(!tricky::ShowoffSeconds(-1) && !tricky::ShowoffSeconds(1000));
  RideInput in;
  CHECK(style->Do("jump", in) && in.Down(PadButton::South) && !style->Do("push", in));
  CHECK(!style->RunsOwnCourses());  // the course's things are its content's to move
}

SSX_TEST(CurvedGroundIsDrawnAsAGrid) {
  // A flat piece, 3 m by 3 m, as a cubic: its corner, and how far it goes along u and v.
  std::array<Vec3, 16> c{};
  c[0] = {1, 2, 3}, c[1] = {0, 3, 0}, c[4] = {3, 0, 0};
  CourseMesh mesh;
  AddPatchMesh(mesh, c, {Vec2(0, 0), Vec2(0, 1), Vec2(1, 0), Vec2(1, 1)}, Vec2(0.5f, 0.5f), Vec2(0.25f, 0.25f), 7);
  CHECK_EQ(mesh.parts.size(), size_t{1});
  CHECK_EQ(mesh.parts[0].material, 7u);
  CHECK_EQ(mesh.parts[0].indexCount, static_cast<u32>(mesh.indices.size()));
  for (const u32 i : mesh.indices) CHECK(i < mesh.vertices.size());
}

namespace {

void PutHalf(File& f, size_t at, u32 v) { f.bytes[at] = static_cast<u8>(v), f.bytes[at + 1] = static_cast<u8>(v >> 8); }

// An install with what the race display reads: letters of 2 x 2, sheets of 4 x 4, and every text the same.
struct SmallDisplay {
  std::filesystem::path dir = std::filesystem::temp_directory_path() / ("ssx_online_tricky_test_" + std::to_string(std::random_device{}()));

  explicit SmallDisplay(std::string_view text) {
    constexpr u32 kFirst = 32, kLetters = 91, kTable = 0x20, kShape = kTable + kLetters * 12;
    File font(kShape + 16 + 16 * 16 / 2);
    PutHalf(font, 0x8, 200), PutHalf(font, 0xA, kLetters);  // the version that has 12 bytes a letter
    font.Put(0x14, static_cast<i32>(kTable)), font.Put(0x1C, static_cast<i32>(kShape));
    for (u32 i = 0; i < kLetters; ++i) {
      const size_t at = kTable + i * 12;
      PutHalf(font, at, kFirst + i);
      font.bytes[at + 2] = 2, font.bytes[at + 3] = 10, font.bytes[at + 8] = 3;
    }
    PutHalf(font, kShape + 4, 16), PutHalf(font, kShape + 6, 16);
    Write("DATA/FONTS/TITLE.SFN", font), Write("DATA/FONTS/MENU.SFN", font);

    const char* const names[] = {"map1", "map4", "hud1"};
    File sheets(0x30 + 3 * 80);
    std::memcpy(sheets.bytes.data(), "SHPS", 4), std::memcpy(sheets.bytes.data() + 12, "G355", 4);
    sheets.Put(4, static_cast<i32>(sheets.bytes.size())), sheets.Put(8, 3);
    for (size_t i = 0; i < 3; ++i) {
      const size_t at = 0x30 + i * 80;
      std::memcpy(sheets.bytes.data() + 16 + i * 8, names[i], 4);
      sheets.Put(20 + i * 8, static_cast<i32>(at));
      sheets.bytes[at] = 5;
      PutHalf(sheets, at + 4, 4), PutHalf(sheets, at + 6, 4);
      std::fill_n(sheets.bytes.begin() + static_cast<i64>(at) + 16, 64, u8{128});
    }
    Write("DATA/TEXTURES/HUDGAME.SSH", sheets);

    constexpr size_t kTexts = 0x1000;
    File language(0x24 + kTexts * 4 + text.size() * 2 + 2);
    language.Put(0x10, 0x14), language.Put(0x20, static_cast<i32>(kTexts));
    for (size_t i = 0; i < kTexts; ++i) language.Put(0x24 + i * 4, static_cast<i32>(0x24 + kTexts * 4 - 0x14));
    for (size_t i = 0; i < text.size(); ++i) language.bytes[0x24 + kTexts * 4 + i * 2] = static_cast<u8>(text[i]);
    Write("DATA/LANG/AMERICAN.LOC", language);
  }
  void Write(const char* path, const File& file) const {
    std::filesystem::create_directories((dir / path).parent_path());
    std::ofstream(dir / path, std::ios::binary).write(reinterpret_cast<const char*>(file.bytes.data()), static_cast<std::streamsize>(file.bytes.size()));
  }
  ~SmallDisplay() {
    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
  }
};

int Shown(Hud& hud, const HudView& v, int steps) {
  std::vector<HudQuad> quads;
  for (int i = 0; i < steps; ++i) {
    hud.Step(v);
    quads.clear();
    hud.Draw(v, quads);
  }
  for (const HudQuad& q : quads) {
    CHECK(q.picture >= -1 && q.picture < static_cast<i32>(hud.Pictures().size()));
    CHECK(std::isfinite(q.at.x) && std::isfinite(q.at.y) && std::isfinite(q.size.x) && std::isfinite(q.size.y));
  }
  return static_cast<int>(quads.size());
}

}  // namespace

// The countdown, the race, the finish, its results and their menu, by the game's own code.
std::shared_ptr<const audio::Patch> LoopingSound() {
  auto patch = std::make_shared<audio::Patch>();
  patch->layers.push_back({.wave = std::make_shared<audio::Wave>(audio::Wave{.rate = 8000, .channels = {std::vector<i16>(64, 0)}, .loops = true, .loopTo = 64})});
  return patch;
}

SSX_TEST(TrickyRacesHaveTheirOwnDisplay) {
  const SmallDisplay install("Text");
  const auto style = tricky::MakeOnlineStyle(install.dir.string());
  std::string error;
  const auto hud = style->LoadHud(&error);
  CHECK(hud && hud->ShowsResults());
  if (!hud) return;
  std::vector<i32> sounds;
  HudView v{.clock = -3.0, .length = 4000.0f, .course = "Course"};
  v.starts = true;
  v.others = {10.0f, 20.0f};
  hud->Begin();
  while (v.clock < 0.0) Shown(*hud, v, 1), v.clock += 1.0 / 60.0;
  hud->TakeSounds(sounds);
  CHECK_EQ(sounds.size(), 5u);  // a beep for each number
  v.phase = RidePhase::Riding;
  const int withGo = Shown(*hud, v, 2);
  v.clock = v.time = 10.0;
  const int riding = Shown(*hud, v, 200);
  CHECK(riding > 0 && riding < withGo);
  // Somebody is through: the others see how long they have, and hear each of the last ten seconds.
  hud->TakeSounds(sounds), sounds.clear();
  v.endsIn = 42.0;
  CHECK(Shown(*hud, v, 1) > riding);
  for (v.endsIn = 12.0; v.endsIn > 0.0; v.endsIn -= 1.0 / 60.0) Shown(*hud, v, 1);
  hud->TakeSounds(sounds);
  CHECK_EQ(sounds.size(), 11u);  // with what the announcer says at the first
  v.endsIn = -1.0;

  v.phase = RidePhase::Finished, v.time = 90.0, v.clock = 90.0;
  v.standings = {{.name = "First", .time = 80.0}, {.name = "Me", .me = true, .time = 90.0}, {.name = "Last \xE2\x82\xAC", .here = false}};
  v.offersAgain = v.canAgain = true;
  hud->Press(HudKey::Accept);  // too early for anything
  CHECK(Shown(*hud, v, 60) > 0);
  CHECK(hud->TakeChoice() == HudChoice::None);
  CHECK(Shown(*hud, v, 400) > 0);
  const auto choose = [&](std::initializer_list<HudKey> keys) {
    for (const HudKey key : keys) hud->Press(key), Shown(*hud, v, 30);
    return hud->TakeChoice();
  };
  CHECK(choose({HudKey::Down, HudKey::Accept}) == HudChoice::Again);
  CHECK(choose({HudKey::Up, HudKey::Accept}) == HudChoice::Lobby);
  CHECK(choose({HudKey::Down, HudKey::Down, HudKey::Accept}) == HudChoice::None);  // it asks first
  CHECK(choose({HudKey::Up, HudKey::Accept}) == HudChoice::Leave || choose({HudKey::Down, HudKey::Accept}) == HudChoice::Leave);

  // Far more riders and longer names than the game knows, in both kinds of event.
  v.standings.clear(), v.others.assign(40, 5.0f);
  for (int i = 0; i < 41; ++i) v.standings.push_back({.name = std::string(300, 'N'), .me = i == 40, .points = 4000000000u, .rider = i});
  v.course = v.status = std::string(5000, '%');
  v.lines = {std::string(5000, 'L')};
  for (const EventKind event : {EventKind::Race, EventKind::Slopestyle}) {
    v.event = event, v.watching = false;
    hud->Begin();
    CHECK(Shown(*hud, v, 400) > 0);
    v.watching = true, v.camera = "Camera";
    CHECK(Shown(*hud, v, 30) > 0);
  }
}

SSX_TEST(TrickyDisplayTakesNoHarmFromTexts) {
  const SmallDisplay install("%s %n %d %d %100000d " + std::string(4000, 'x'));
  const auto hud = tricky::MakeOnlineStyle(install.dir.string())->LoadHud(nullptr);
  CHECK(hud != nullptr);
  if (!hud) return;
  HudView v{.phase = RidePhase::Riding, .clock = 100.0, .time = 100.0, .length = 4000.0f, .limit = 105.0};
  v.event = EventKind::Slopestyle;
  CHECK(Shown(*hud, v, 30) > 0);
  v.phase = RidePhase::Finished;
  v.standings = {{.name = "%s%s%s", .me = true}};
  CHECK(Shown(*hud, v, 400) > 0);
  install.Write("DATA/LANG/AMERICAN.LOC", File(8));
  const auto silent = tricky::MakeOnlineStyle(install.dir.string())->LoadHud(nullptr);
  CHECK(silent && Shown(*silent, v, 400) >= 0);
  install.Write("DATA/TEXTURES/HUDGAME.SSH", File(8));
  std::string why;
  CHECK(!tricky::MakeOnlineStyle(install.dir.string())->LoadHud(&why) && !why.empty());
}

namespace {

File Archive(const std::vector<std::pair<std::string, File>>& members) {
  size_t at = 16;
  for (const auto& [name, data] : members) at += 9 + name.size();
  File f(at);
  const auto put = [&](size_t to, size_t v) {
    for (size_t i = 0; i < 4; ++i) f.bytes[to + i] = static_cast<u8>(v >> (24 - 8 * i));
  };
  std::memcpy(f.bytes.data(), "BIGF", 4);
  put(8, members.size()), put(12, at);
  size_t entry = 16;
  for (const auto& [name, data] : members) {
    put(entry, f.bytes.size()), put(entry + 4, data.bytes.size());
    std::memcpy(f.bytes.data() + entry + 8, name.data(), name.size());
    entry += 9 + name.size();
    f.bytes.insert(f.bytes.end(), data.bytes.begin(), data.bytes.end());
  }
  return f;
}

File TextFile(std::string_view text) {
  File f(text.size());
  std::copy(text.begin(), text.end(), f.bytes.begin());
  return f;
}

}  // namespace

// A race with everything the ride may ask for, from an install whose sound files are noise behind the right first bytes.
SSX_TEST(TrickySoundsTakeNoHarmFromFiles) {
  const SmallDisplay install("Text");
  const auto style = tricky::MakeOnlineStyle(install.dir.string());
  std::string why;
  CHECK(!style->LoadSounds("tricky/course/gari", "tricky/rider/mac", nullptr, &why) && !why.empty());

  for (u32 seed = 1; seed <= 6; ++seed) {
    std::mt19937 random(seed);
    const auto noise = [&](std::string_view first, size_t size) {
      File f(size);
      for (u8& b : f.bytes) b = static_cast<u8>(seed % 2 ? random() : random() % 4);
      std::copy(first.begin(), first.end(), f.bytes.begin());
      return f;
    };
    const std::string longName(seed > 3 ? 900 : 3, 'n');
    install.Write("DATA/CONFIG/BANKS.INF", TextFile("[GLOBAL]\nBASEPATH = \"|data\\audio\\\"\n[INGAME]\nMAIN = \"main.bnk\"\nAMB = \"" + longName + "\"\n[GARI]\nTUNNEL = \"Tunnel1.bnk\"\n"));
    install.Write("DATA/CONFIG/MUSIC.INF", TextFile("[GLOBAL]\nBASEPATH = \"|data\\audio\\\"\n[Song]\nPATHDATA = \"song.mpf\"\nMUSDATA = \"song.mus\"\nLOOPDATA = \"main.bnk\"\nBPM = 0\nBeatsPerPhrase = 0\n"));
    install.Write("DATA/CONFIG/MUSICMAP.INF", TextFile("[GARI]\nSONG = \"Song\"\n"));
    install.Write("DATA/CONFIG/INTROMUS.INF", TextFile("[GARI]\nSONG = \"gari.big\"\n"));
    install.Write("DATA/CONFIG/CROWD.INF", TextFile("[GLOBAL]\nTRICK1 = \"|data\\audio\\cheer.eam\"\nATTACK1 = 0\n[" + longName));
    install.Write("DATA/CONFIG/SNOW.INF", TextFile("[PACK]\n[GLIDE]\nLoad Dig\nDiv 0\nAdd\nAdd\nStore Volume\n[ICE]\n[GLIDE]\n"));
    install.Write("DATA/CONFIG/SPEECH.INF", TextFile("[MC]\nBASEPATH = \"|data\\speech\\mc\\\"\n[CHARSPCH]\nBASEPATH = \"|data\\speech\\mc\\\"\n"));
    install.Write("DATA/CONFIG/NASCRIPT.INF", TextFile("[GARI]\n1 = \"5002, 1066," + std::string(600, '7') + "\"\n2 = \"" + std::string(300, ',') + "\"\n"));
    install.Write("DATA/AUDIO/AUDIO.BIG", Archive({{"data\\audio\\main.bnk", noise(std::string_view("BNKl\x05\x00\x08\x00", 8), 3000)},
                                                   {"data\\audio\\tunnel1.bnk", noise("BNKl", 40)},
                                                   {"data\\audio\\cheer.eam", noise("SCHl", 600)}}));
    install.Write("DATA/AUDIO/MUSIC.BIG", Archive({{"data\\audio\\song.mpf", noise(std::string_view("\x78\x44\x46\x50\x03\x01", 6), 2000)},
                                                   {"data\\audio\\song.mus", noise("SCHl", 4000)}}));
    install.Write("DATA/AUDIO/SPEECH.BIG", Archive({{"data\\speech\\mc\\headers.big", Archive({{"eventdat\\events.evt", noise(std::string_view("\x03\x08", 2), 700)}, {"Go.hdr", noise("", 300)}})},
                                                    {"data\\speech\\mc\\Go.dat", noise("SCHl", 2000)}}));
    install.Write("DATA/AUDIO/GARI.BIG", noise("BIGF", seed * 60));
    audio::Stage stage(8000);  // outlives them
    const auto sounds = style->LoadSounds(seed == 5 ? "ssx3/course/ARA1" : "tricky/course/gari", "tricky/rider/mac", nullptr, &why);
    CHECK(sounds != nullptr);
    if (!sounds) continue;
    const audio::Stage::Id theirs = stage.Play(LoopingSound(), {});  // of another game's course
    sounds->Begin(stage);
    RiderState me, other;
    const CameraView ear{.position = {0, 0, 5}};
    std::vector<const RiderState*> others(seed > 4 ? 40 : 5, &other);
    others.back() = nullptr;
    std::vector<i16> out(400);
    for (int step = 0; step < 900; ++step) {
      auto show = std::make_shared<tricky::RideShow>();
      if (step >= 200 && step % 3 == 0) {
        show->tricks.resize(1);
        for (int i = 0; i < 4; ++i) {
          show->heard.push_back({static_cast<tricky::ride::eHeard>((step / 3 + i * 17) % (tricky::ride::kHeard_Num + 1)), static_cast<int>(random() % 8) - 1, static_cast<float>(random() % 200),
                                 static_cast<int>(random() % 12) - 1, static_cast<int>(random() % 7) - 1, static_cast<int>(random() % 3) - 1});
        }
      }
      show->sounding.motion = static_cast<int>(random() % 4), show->surface = static_cast<int>(random() % 20) - 1;
      show->sounding.rider = static_cast<int>(random() % 12), show->sounding.pissedAt = 90, show->sounding.airTotal = 3.0f;
      me.details = show;
      if (step % 2 == 0) other.details = show;
      sounds->Step({.rider = me, .ear = ear, .clock = step / 60.0 - 3.0, .step = 1.0f / 60.0f, .starts = seed != 2, .others = others}, stage);
      if (step % 50 == 0) sounds->Play(static_cast<i32>(step / 50) - 1, stage), sounds->Pause(step % 100 == 0, stage);
      stage.Render(out.data(), 133);
      if (step == 700) sounds->Begin(stage);  // again
    }
    CHECK(stage.Plays(theirs));
  }
}

// They speak over another game's song and sounds, which go on through it all: a race set off again, too.
class Hum final : public audio::Stream {
public:
  int Rate() const override { return 8000; }
  void Read(float* out, int frames, bool) override { std::fill_n(out, frames * 2, 1000.0f); }
};
SSX_TEST(TrickyVoicesLeaveTheOthersSoundsAlone) {
  const SmallDisplay install("VoicesBeside");
  const auto content = tricky::MakeOnlineContent(install.dir.string());
  install.Write("DATA/CONFIG/SPEECH.INF", TextFile("[CHARSPCH]\nBASEPATH = \"|data\\speech\\mc\\\"\n[ANIM]\nANIM = \"Go\"\n"));
  install.Write("DATA/CONFIG/AUDIO.INF", TextFile("[IGLEVELSCALING]\nCHARSPCHLEVEL = 90\n"));
  install.Write("DATA/AUDIO/AUDIO.BIG", Archive({{"data\\audio\\main.bnk", File(40)}}));
  install.Write("DATA/AUDIO/MUSIC.BIG", Archive({{"data\\audio\\song.mus", File(40)}}));
  install.Write("DATA/AUDIO/SPEECH.BIG", Archive({{"data\\speech\\mc\\headers.big", Archive({{"eventdat\\events.evt", File(700)}, {"Go.hdr", File(300)}})}, {"data\\speech\\mc\\Go.dat", File(2000)}}));
  audio::Stage stage(8000);
  stage.SetMusic(std::make_shared<Hum>(), 1.0f);
  const audio::Stage::Id theirs = stage.Play(LoopingSound(), {});
  std::vector<i16> out(800);
  const auto hums = [&] {
    for (int i = 0; i < 5; ++i) stage.Render(out.data(), 400);
    return out[798] > 500 && stage.Plays(theirs);
  };
  CHECK(hums());
  {
    std::string why;
    const std::vector<std::string> riders{"tricky/rider/eddie"};
    const auto voices = content->LoadVoices(riders, &why);
    CHECK(voices != nullptr);
    if (!voices) return;
    for (int race = 0; race < 2; ++race) {
      voices->Begin(stage);
      RiderState me;
      for (int step = 0; step < 30; ++step) voices->Step({}, {.rider = me, .ear = {}, .clock = step / 60.0, .step = 1.0f / 60.0f}, stage);
      CHECK(hums());
    }
  }
  CHECK(hums());
}

// The riders' voices alone, for another game's race, from an install whose sound files are noise.
SSX_TEST(TrickyVoicesTakeNoHarmFromFiles) {
  const SmallDisplay install("Voices");
  const auto content = tricky::MakeOnlineContent(install.dir.string());
  const std::vector<std::string> riders{"tricky/rider/eddie", "ssx3/rider/mac", "tricky/rider/mmm", "tricky/rider/luther"}, others{"ssx3/rider/mac", "ssx3/rider/nate"};
  std::string why;
  CHECK(!content->LoadVoices(riders, &why) && !why.empty());
  why.clear();
  for (u32 seed = 1; seed <= 4; ++seed) {
    std::mt19937 random(seed);
    const auto noise = [&](std::string_view first, size_t size) {
      File f(size);
      for (u8& b : f.bytes) b = static_cast<u8>(seed % 2 ? random() : random() % 4);
      std::copy(first.begin(), first.end(), f.bytes.begin());
      return f;
    };
    install.Write("DATA/CONFIG/SPEECH.INF", TextFile("[CHARSPCH]\nBASEPATH = \"|data\\speech\\mc\\\"\n[ANIM]\nANIM = \"Go\"\n"));
    install.Write("DATA/CONFIG/AUDIO.INF", TextFile("[IGLEVELSCALING]\nCHARSPCHLEVEL = " + std::to_string(seed * 90) + "\n"));
    install.Write("DATA/AUDIO/AUDIO.BIG", Archive({{"data\\audio\\main.bnk", noise("BNKl", 40)}}));
    install.Write("DATA/AUDIO/MUSIC.BIG", Archive({{"data\\audio\\song.mus", noise("SCHl", 40)}}));
    install.Write("DATA/AUDIO/SPEECH.BIG", Archive({{"data\\speech\\mc\\headers.big", Archive({{"eventdat\\events.evt", noise(std::string_view("\x03\x08", 2), 700)}, {"Go.hdr", noise("", 300)}})},
                                                    {"data\\speech\\mc\\Go.dat", noise("SCHl", 2000)}}));
    CHECK(!content->LoadVoices(others, &why) && why.empty());  // nobody of this game's: nothing to say, and nothing wrong
    audio::Stage stage(8000);
    const auto voices = content->LoadVoices(riders, &why);
    CHECK(voices != nullptr);
    if (!voices) continue;
    CHECK(voices->Speaks(0) && !voices->Speaks(1) && !voices->Speaks(2) && voices->Speaks(3) && !voices->Speaks(4));  // the cheat's says nothing
    voices->Step({}, {.rider = {}, .ear = {}}, stage);  // before it began
    voices->Begin(stage);
    RiderState me, other;
    const std::vector<const RiderState*> race{&other, nullptr, &other, &other, &other};  // more than were told of
    std::vector<i16> out(400);
    for (int step = 0; step < 600; ++step) {
      std::vector<Remark> remarks;
      for (int i = 0; i < 3; ++i) remarks.push_back({static_cast<Remark::Kind>(random() % 11), random() % 8, random() % 8});
      voices->Step(remarks, {.rider = me, .ear = {.position = {0, 0, 5}}, .clock = step / 60.0, .step = 1.0f / 60.0f, .others = race}, stage);
      if (step % 50 == 0) voices->Pause(step % 100 == 0, stage);
      stage.Render(out.data(), 133);
      if (step == 400) voices->Begin(stage);  // again
    }
  }
}

SSX_TEST(TrickyRidersAreToldOfElsewhere) {
  using namespace tricky;
  WordSender sender;
  WordReceiver receiver;
  RiderState state;
  RiderWord word{.motion = 5, .finished = true, .punches = true, .trickBoost = true, .spins = true, .boosts = 2, .brakes = -1, .surface = 3, .wipeoutSurface = 4, .slip = 1.0f, .dig = -300.0f, .lean = 0.5f, .landSpeed = 900.0f, .sinceTouch = 1.0f};
  word.display.boost = 0.5f, word.display.fakie = true, word.display.ubers = 2, word.display.trick = "BS 540 Indy";
  word.display.events[3] = {.type = ride::kHFX_TrickName, .value = -1200, .base = 600, .lasts = 2.0f, .since = 0.5f};
  sender.Step(word, state);
  CHECK(state.heard.size() <= RiderState::kMostHeard && state.display.size() <= RiderState::kMostDisplay);
  (void)receiver.Step(state, 1.0f / 60.0f);
  // One step is lost, and what was heard in it comes with the next. What isn't for others stays here.
  word.calls = {{ride::kHeard_Land, 7, 0.5f}, {ride::kHeard_Checkpoint, 0, 0.0f}};
  sender.Step(word, state);
  word.calls = {{ride::kHeard_Wall, -1, 0.0f}};
  sender.Step(word, state);
  RiderWord got = receiver.Step(state, 1.0f / 60.0f);
  CHECK(got.motion == 5 && got.finished && got.punches && !got.waits && got.surface == 3 && got.wipeoutSurface == 4);
  CHECK(std::abs(got.slip - 1.0f) < 0.001f && std::abs(got.dig + 300.0f) < 1.0f && std::abs(got.lean - 0.5f) < 0.001f && std::abs(got.landSpeed - 900.0f) < 1.0f);
  CHECK(got.trickBoost && got.spins && got.boosts == 2 && got.brakes == -1);
  CHECK((got.calls == std::vector<RiderWord::Call>{{ride::kHeard_Land, 7, 0.5f}, {ride::kHeard_Wall, -1, 0.0f}}));
  CHECK(got.shows && std::abs(got.display.boost - 0.5f) < 0.01f && got.display.fakie && got.display.ubers == 2 && got.display.trick == word.display.trick);
  CHECK(got.display.events[3].type == ride::kHFX_TrickName && got.display.events[3].value == -1200 && got.display.events[3].base == 600);
  CHECK(receiver.Step(state, 1.0f / 60.0f).calls.empty());  // the same again
  for (int i = 0; i < 100; ++i) got = receiver.Step(state, 1.0f / 60.0f);
  CHECK(got.display.events[3].type == ride::kHFX_None);  // over by itself

  // The most there can be of it still fits.
  word.display.trick.assign(200, 'x');
  for (auto& e : word.display.events) e = {.type = ride::kHFX_TrickGoal, .value = 1 << 26, .base = 1, .lasts = 90.0f, .since = 1.0f};
  word.calls.assign(300, {ride::kHeard_Land, 1, 1.0f});
  sender.Step(word, state);
  CHECK(state.heard.size() <= RiderState::kMostHeard && state.display.size() <= RiderState::kMostDisplay);
  got = receiver.Step(state, 0.0f);
  CHECK(!got.calls.empty() && got.display.events[11].type == ride::kHFX_TrickGoal && got.display.trick.size() < 112);

  const std::vector<u8> punch = PackPunch({400.0f, {0, 1, 0}});
  CHECK(ReadPunch(punch) && ReadPunch(punch)->impulse == 400.0f && ReadPunch(punch)->way.y == 1.0f);
  CHECK(!ReadPunch(PackPunch({std::nanf(""), {0, 1, 0}})) && !ReadPunch(PackPunch({-5.0f, {0, 1, 0}})) && !ReadPunch(PackPunch({5.0f, {}})) && ReadPunch(PackPunch({1e30f, {1, 0, 0}}))->impulse < 5000.0f);
  CHECK(!ReadPunch({}));

  // Anything at all may come from elsewhere.
  std::mt19937 random(5);
  const RiderState good = state;
  for (int i = 0; i < 20000; ++i) {
    state = good;
    state.doing = random();
    for (std::vector<u8>* of : {&state.heard, &state.display}) {
      for (int k = static_cast<int>(random() % 4); k > 0; --k) (*of)[random() % of->size()] = static_cast<u8>(random());
      if (random() % 4 == 0) of->resize(random() % 300, static_cast<u8>(random()));
    }
    const RiderWord& any = receiver.Step(state, 1.0f / 60.0f);
    CHECK(any.motion >= 0 && any.motion <= 6 && any.surface >= 0 && any.surface < ride::eST_Num && any.wipeoutSurface < ride::eST_Num && any.display.trick.size() < 112);
    CHECK(std::isfinite(any.dig) && std::isfinite(any.landSpeed));
    for (const auto& c : any.calls) CHECK(c.what >= 0 && c.what < ride::kHeard_Num && std::isfinite(c.amount));
    for (const auto& e : any.display.events) CHECK(e.type == 0 || (e.type > 0 && e.type <= ride::kHFX_TrickGoal && e.lasts != 0.0f));
  }
}

namespace {

struct BodyBone {
  BodyPart part;
  int parent;  // among these
  Vec3 at;     // m, as they are modelled
};
constexpr BodyBone kSomebody[] = {
    {BodyPart::Hips, -1, {0, 0, 0}},          {BodyPart::LowerBack, 0, {0, 0, 0.1f}},          {BodyPart::Chest, 1, {0, 0, 0.3f}},
    {BodyPart::Neck, 2, {0, 0, 0.5f}},        {BodyPart::Head, 3, {0, 0, 0.6f}},               {BodyPart::LeftCollar, 2, {0.05f, 0, 0.45f}},
    {BodyPart::LeftUpperArm, 5, {0.2f, 0, 0.45f}},   {BodyPart::LeftForearm, 6, {0.5f, 0, 0.45f}},   {BodyPart::LeftHand, 7, {0.75f, 0, 0.45f}},
    {BodyPart::RightCollar, 2, {-0.05f, 0, 0.45f}},  {BodyPart::RightUpperArm, 9, {-0.2f, 0, 0.45f}}, {BodyPart::RightForearm, 10, {-0.5f, 0, 0.45f}},
    {BodyPart::RightHand, 11, {-0.75f, 0, 0.45f}},   {BodyPart::LeftThigh, 0, {0.1f, 0, -0.1f}},     {BodyPart::LeftCalf, 13, {0.1f, 0, -0.5f}},
    {BodyPart::LeftFoot, 14, {0.1f, 0, -0.9f}},      {BodyPart::RightThigh, 0, {-0.1f, 0, -0.1f}},   {BodyPart::RightCalf, 16, {-0.1f, 0, -0.5f}},
    {BodyPart::RightFoot, 17, {-0.1f, 0, -0.9f}},    {BodyPart::Board, -1, {0, 0, 0}}};
constexpr Placement kDown{{0, 0, -1}, {0, 1, 0}, {1, 0, 0}, {}};  // how a leg's bone lies: its first axis along it

Placement TurnedBack(const Placement& p) {
  Placement out{{p.x.x, p.y.x, p.z.x}, {p.x.y, p.y.y, p.z.y}, {p.x.z, p.y.z, p.z.z}, {}};
  out.offset = out.Direction(p.offset) * -1.0f;
  return out;
}

// Somebody with a vertex at each bone, and one under each foot as far below as `boots`.
Character Somebody(float size, float boots, bool legsLie) {
  Character c;
  const auto vertex = [&](Vec3 at, size_t bone) {
    FigureVertex v;
    v.position = at, v.normal = {0, 0, 1}, v.bones = {static_cast<u8>(bone), 0, 0};
    c.figure.vertices.push_back(v);
  };
  for (const BodyBone& b : kSomebody) {
    Placement rest;
    if (legsLie && (b.part == BodyPart::LeftThigh || b.part == BodyPart::LeftCalf || b.part == BodyPart::RightThigh || b.part == BodyPart::RightCalf)) rest = kDown;
    rest.offset = b.at * size;
    c.anatomy.bones.push_back({b.part, b.parent});
    c.figure.intoBones.push_back(TurnedBack(rest));
    vertex(rest.offset, static_cast<size_t>(&b - kSomebody));
    if (b.part == BodyPart::LeftFoot || b.part == BodyPart::RightFoot) vertex(rest.offset + Vec3{0, 0, -boots}, static_cast<size_t>(&b - kSomebody));
  }
  c.figure.indices = {0, 1, 2};
  FigurePart part;
  part.indexCount = 3;
  c.figure.parts.push_back(part);
  return c;
}

}  // namespace

SSX_TEST(GuestsKeepTheirMeasuresOnTrickysJoints) {
  constexpr float kTaller = 1.25f, kBoots = 0.08f, kThicker = 0.03f;
  const Character host = Somebody(1.0f, kBoots, true);
  tricky::RiderJoints joints;
  joints.parts.resize(3);
  joints.parts[0].id = 0, joints.parts[1].id = 1, joints.parts[2].id = 4;  // the last is something on the head, which stays behind
  joints.parts[0].joints.resize(19), joints.parts[1].joints.resize(1), joints.parts[1].firstBone = 19, joints.parts[2].shapes = 5;
  for (size_t i = 0; i < 19; ++i) joints.parts[0].parents.push_back(kSomebody[i].parent);
  joints.parts[1].parents = {-1}, joints.parts[1].spots = {{{25, 10, 10}, 0}, {{-25, 10, 10}, 0}};
  joints.shapes = 5;

  Character guest = Somebody(kTaller, kBoots + kThicker, false);
  // A backpack on the chest, and its strap on that: they go along with it.
  guest.anatomy.bones.push_back({BodyPart::Other, 2}), guest.anatomy.bones.push_back({BodyPart::Other, 20});
  guest.anatomy.size = 0.9f;
  for (int i = 0; i < 2; ++i) guest.figure.intoBones.push_back({});
  FigureVertex strap = guest.figure.vertices[2];
  strap.bones = {21, 0, 0};
  guest.figure.vertices.push_back(strap);
  guest.simpler.push_back(guest.figure);
  const Figure before = guest.figure;
  std::string error;
  tricky::RiderJoints on = joints;
  CHECK(tricky::PutOnJoints(host, on, guest, &error));
  CHECK(guest.anatomy.bones.empty() && ValidFigure(guest.figure, &error));
  CHECK_EQ(guest.figure.intoBones.size(), size_t{20});
  CHECK_EQ(guest.simpler[0].intoBones.size(), size_t{20});
  CHECK(on.parts.size() == 2 && on.bones == 20 && on.shapes == 0 && on.head == 4 && on.board == 19 && on.size == 0.9f);
  CHECK_EQ(int{guest.figure.vertices.back().bones[0]}, 2);
  const auto place = [&](size_t i) { return TurnedBack(guest.figure.intoBones[i]); };
  for (size_t i = 0; i < 19; ++i) {
    // The hips are where the soles are as far below them as the host's; everything else is where it was.
    Vec3 at = kSomebody[i].at * kTaller;
    if (i == 0) at.z -= (0.9f * kTaller + kBoots + kThicker) - (0.9f + kBoots);
    CHECK(Length(place(i).offset - at) < 0.001f);
    if (kSomebody[i].parent < 0) continue;
    Vec3 offset;
    std::memcpy(&offset, on.parts[0].joints[i].data() + 0x18, 12);
    CHECK(Length(place(static_cast<size_t>(kSomebody[i].parent)).Point(offset * 0.01f) - at) < 0.001f);
    // Legs lie along the first axis of their bones, as the game bends them.
    if (i == 14 || i == 15 || i == 17 || i == 18) CHECK(offset.x > 1.0f && std::abs(offset.y) < 0.01f && std::abs(offset.z) < 0.01f);
  }
  // The feet stand higher on the board by as much as the boots are thicker.
  CHECK(std::abs(on.parts[1].spots[0].place.z - 13.0f) < 0.01f && on.parts[1].spots[1].place.x == -25.0f);

  // One whose game doesn't say what their bones are can't be moved, nor anybody by somebody without a body.
  Character unknown = Somebody(1.0f, kBoots, false);
  unknown.anatomy.bones.clear();
  on = joints;
  CHECK(!tricky::PutOnJoints(host, on, unknown, &error) && !error.empty());
  Character other = Somebody(1.0f, kBoots, false);
  on.parts.erase(on.parts.begin());
  CHECK(!tricky::PutOnJoints(host, on, other, &error));
}
