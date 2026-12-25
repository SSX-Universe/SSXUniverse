// SSX Tricky's courses for SSX Online: the checks in front of the game's own code, and what its scripts do, on small files
// made up here.
#include "course_check.h"
#include "course_files.h"
#include "course_scripts.h"
#include "ssx/online/content.h"
#include "ssx/online/course_build.h"
#include "ssx/online/ssx3/style.h"
#include "ssx/online/tricky/content.h"
#include "test_framework.h"

#include <cmath>
#include <cstring>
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
// The first thing slides from the start, and races are without the third.
File SmallScripts() {
  File f(0x600);
  f.bytes[4] = 0, f.bytes[5] = 0x15;
  const size_t rows = 0x50, scripts = 0x100, commands = scripts + 4 * 8, named = 0x400, about = 0x460, which = 0x500;
  f.Put(0x10, static_cast<i32>(rows)), f.Put(0x18, 0x580), f.Put(0x20, 0x580), f.Put(0x24, 4), f.Put(0x28, static_cast<i32>(scripts));
  f.Put(0x2C, 1), f.Put(0x30, static_cast<i32>(named)), f.Put(0x38, static_cast<i32>(about)), f.Put(0x3C, 3), f.Put(0x40, static_cast<i32>(which)), f.Put(0x48, 0x580);
  for (size_t i = 0; i < 7; ++i) f.Put(rows + i * 4, i == 0 ? 3 : -1);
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

SSX_TEST(TrickyScriptsDriveTheirThings) {
  std::string why;
  tricky::ResolvedCourse course;
  CHECK(course.Resolve(SmallData().bytes, &why));
  CHECK(course.AddScripts(SmallScripts().bytes, &why));
  const tricky::CourseScripts race(course.Data(), course.Scripts(), false), points(course.Data(), course.Scripts(), true);
  CHECK(race.Of(0).scrolls && !race.Of(0).gone && !race.Of(0).animates);
  CHECK(race.Of(1).animates && race.Of(1).ended);  // as a door that riders open
  CHECK(race.Of(2).gone);
  CHECK(!points.Of(2).gone);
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
    }
  }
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
