// SSX (2000)'s courses for SSX Online: the checks in front of the game's own code, and what its scripts and sounds do, on
// small files made up here.
#include "course_check.h"
#include "course_files.h"
#include "course_life.h"
#include "course_scripts.h"
#include "object/scriptnode.h"
#include "object/splinepathnode.h"
#include "sound/bxaudio.h"
#include "ssx/online/content.h"
#include "ssx/online/ground.h"
#include "ssx/online/options.h"
#include "ssx/online/ssx/content.h"
#include "test_framework.h"

#include <cmath>
#include <cstring>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace ssx;
using namespace ssx::online;
namespace game = ssx::online::ssx1::game;

namespace {

struct File {
  std::vector<u8> bytes;
  explicit File(size_t size) : bytes(size) {}
  void Put(size_t at, i32 v) { std::memcpy(bytes.data() + at, &v, 4); }
  void Put(size_t at, float v) { std::memcpy(bytes.data() + at, &v, 4); }
  void Half(size_t at, int v) { const i16 h = static_cast<i16>(v); std::memcpy(bytes.data() + at, &h, 2); }
};

constexpr size_t kThings = 0x70, kThing = 0x110, kSegments = kThings + 3 * kThing;

// One square of 100 m with three things of a model with one mesh, of which races are without the third, and a way of
// two pieces, 20 m along x, that is a ring in the file.
struct Small {
  File wdx{0x48 + 8 + 8 + 0xC + 0x34}, wdf{kSegments + 2 * 0x80}, wdr{0x100}, wfx{0x400};

  Small() {
    wdx.Put(0, 9.71f), wdx.Put(0x24, 10000), wdx.Put(0x28, 1), wdx.Put(0x2C, 1), wdx.Put(0x30, 1), wdx.Put(0x34, 1);
    wdx.Half(0x40, 100), wdx.Half(0x42, 1);
    wdx.Put(0x54, 1);  // the square is there
    wdx.Half(0x58 + 4, -1), wdx.Half(0x58 + 6, -1);
    const size_t rail = 0x64;
    wdr.Put(0, 1), wdr.Put(0x24, 0x40), wdr.Put(0x40 + 0x1C, static_cast<i32>(0xDEADBEEF));
    wdx.Half(rail + 0x24, 1), wdx.Put(rail + 0x28, 2), wdx.Put(rail + 0x2C, 0);

    wdf.Half(0x24, 3), wdf.Half(0x2A, 2), wdf.Half(0x2C, 3);
    wdf.Half(0x30 + 2, 2), wdf.Half(0x30 + 4, 3);
    for (int i = 0; i < 3; ++i) {
      wdf.Half(0x60 + static_cast<size_t>(i) * 4 + 2, i);
      const size_t at = kThings + static_cast<size_t>(i) * kThing;
      for (size_t k = 0; k < 4; ++k) wdf.Put(at + k * 20, 1.0f);
      wdf.Put(at + 0x30, 5000.0f), wdf.Put(at + 0x34, 5000.0f);
      wdf.Half(at + 0xC2, i), wdf.Put(at + 0xC4, -1), wdf.Put(at + 0xC8, -1);
      wdf.Put(at + 0xE8, 0x00A30000);  // seen, hit and solid from the start
      wdf.Half(at + 0xF6, -1), wdf.Half(at + 0xFC, i == 2 ? -1 : i), wdf.Half(at + 0xFE, -1);
    }
    for (int i = 0; i < 2; ++i) {
      const size_t at = kSegments + static_cast<size_t>(i) * 0x80;
      wdf.Put(at + 0x20, 1000.0f), wdf.Put(at + 0x30, static_cast<float>(i) * 1000.0f), wdf.Put(at + 0x3C, 1.0f);
      wdf.Put(at + 0x48, 0.001f);
      wdf.Half(at + 0x52, 1 - i), wdf.Half(at + 0x56, 1 - i);  // each is before and after the other
      wdf.Half(at + 0x5A, i == 0 ? 1 : 2);
      wdf.Put(at + 0x74, 1000.0f), wdf.Put(at + 0x78, static_cast<float>(i) * 1000.0f);
    }

    // Scripts: the first nine are for the race itself. 9 takes a thing away, 10 runs 9 on the second thing, 11 sends two of a
    // thing along the way. The first thing runs 10 when it is hit; the second 11 when somebody comes near.
    const size_t sets = 0x28, scripts = sets + 2 * 0x1C, commands = scripts + 12 * 8;
    wfx.Put(0, 1.01f), wfx.Put(8, 2), wfx.Put(0x0C, static_cast<i32>(sets)), wfx.Put(0x14, 0x3F0), wfx.Put(0x1C, 0x3F0), wfx.Put(0x20, 12), wfx.Put(0x24, static_cast<i32>(scripts));
    for (size_t i = 0; i < 14; ++i) wfx.Put(sets + i * 4, i == 1 ? 10 : i == 7 ? 11 : -1);
    size_t at = commands;
    const auto script = [&](size_t i, i32 count) { wfx.Put(scripts + i * 8, count), wfx.Put(scripts + i * 8 + 4, static_cast<i32>(at - commands)); };
    const auto command = [&](int type, std::vector<i32> words) {
      wfx.Half(at, type), wfx.Half(at + 2, static_cast<int>(4 + words.size() * 4)), at += 4;
      for (const i32 w : words) wfx.Put(at, w), at += 4;
    };
    script(9, 1), command(game::kScript_MakeNode, {game::ATYPE_DEAD, game::kMakeDead_Dead});
    script(10, 1), command(game::kScript_RunScriptOnOther, {0, 1, 9});
    script(11, 2);
    float speed = 6.0f, never = -1.0f;
    i32 fast, forever;
    std::memcpy(&fast, &speed, 4), std::memcpy(&forever, &never, 4);
    command(game::kScript_MakeNode, {game::ATYPE_DEBOUNCE, forever});
    command(game::kScript_MakeEffect, {game::kScriptEffect_SplinePath, 0x0000FFFF, 3, 0, 2, fast, 0, 0, 0, 0, 0, 0});
  }
  bool Into(ssx1::CourseFiles& files, std::string* why = nullptr) const { return files.Resolve(wdx.bytes, wdf.bytes, wdr.bytes, wfx.bytes, why); }
};

}  // namespace

SSX_TEST(SsxCourseFilesAreCheckedFirst) {
  const Small small;
  std::string why;
  ssx1::CourseFiles files;
  CHECK(small.Into(files, &why));
  CHECK_EQ(why, std::string());
  CHECK(files.things.size() == 3 && files.rails.size() == 1);
  CHECK(!files.onlyInShowoffs[1] && files.onlyInShowoffs[2]);
  CHECK(files.ThingAt({}) == 0);

  // Cut off anywhere it is refused, but for its list of ways, which goes on to the end.
  for (File Small::*part : {&Small::wdx, &Small::wdf, &Small::wfx}) {
    const size_t whole = (small.*part).bytes.size();
    for (size_t size = 0; size < (part == &Small::wdx ? size_t{0x64} : part == &Small::wfx ? size_t{0xC0} : whole); size += 4) {
      Small cut;
      (cut.*part).bytes.resize(size);
      CHECK(!ssx1::CheckCourse(cut.wdx.bytes, cut.wdf.bytes, cut.wdr.bytes, cut.wfx.bytes, &why));
    }
  }
  // A way whose first piece leads nowhere, and a thing of no model.
  Small bad;
  bad.wdf.Half(kSegments + 0x56, 9);
  CHECK(!ssx1::CheckCourse(bad.wdx.bytes, bad.wdf.bytes, bad.wdr.bytes, bad.wfx.bytes, &why));
  bad = Small();
  bad.wdf.Put(kThings + 0xCC, 7);
  CHECK(!ssx1::CheckCourse(bad.wdx.bytes, bad.wdf.bytes, bad.wdr.bytes, bad.wfx.bytes, &why));

  // Whatever else is wrong with one that gets through, it does no harm.
  std::mt19937 chance(5);
  for (int i = 0; i < 1500; ++i) {
    Small odd;
    File& in = i % 3 == 0 ? odd.wdf : i % 3 == 1 ? odd.wfx : odd.wdx;
    for (int k = 0; k < 2; ++k) in.bytes[chance() % in.bytes.size()] = static_cast<u8>(chance());
    auto damaged = std::make_shared<ssx1::CourseFiles>();
    if (!odd.Into(*damaged)) continue;
    const ssx1::CourseScripts scripts(*damaged);
    Ground ground;
    const auto details = ssx1::MakeCourseDetails(damaged, {}, {}, {}, scripts.WhenNear());
    const auto life = details->NewLife(ground, {.kind = EventKind::Slopestyle, .riders = 1});
    const LifeRider me{.known = true, .here = true, .board = {.offset = {50, 50, 0}}, .velocity = {5, 0, 0}};
    for (int step = 0; step < 5; ++step) life->Step({&me, 1}, RidePhase::Riding, 0.0f);
  }
}

namespace {

// The small course as one that can be ridden: its first thing is a box to ride into.
struct Lively {
  std::shared_ptr<ssx1::CourseFiles> files = std::make_shared<ssx1::CourseFiles>();
  Course course;
  Ground ground;
  std::shared_ptr<const CourseDetails> details;
  bool good = false;

  explicit Lively(const Small& small = {}) {
    std::string why;
    good = small.Into(*files, &why);
    SolidShape box;
    box.low = {-1, -1, -1}, box.high = {1, 1, 1};
    for (int i = 0; i < 8; ++i) box.points.push_back({i & 1 ? 1.0f : -1.0f, i & 2 ? 1.0f : -1.0f, i & 4 ? 1.0f : -1.0f});
    for (const std::array<u32, 3> face : {std::array<u32, 3>{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}}) box.faces.push_back(face);
    course.solidShapes.push_back(box);
    course.things.resize(2);
    course.solids.push_back({.shape = 0, .place = {.offset = {50, 50, 0}}, .known = 0});
    good = good && ValidCourse(course, &why);
    ground = Ground(course.ground, course.solidShapes, course.solids, course.motions, course.paths, course.rails);
    details = ssx1::MakeCourseDetails(files, {{.number = 1, .thing = 0, .bends = {}}, {.number = 2, .thing = 1, .bends = {}}}, {}, {}, {1});
  }
};

}  // namespace

SSX_TEST(SsxScriptsDriveTheirThings) {
  Lively it;
  CHECK(it.good);
  const ssx1::CourseScripts scripts(*it.files);
  CHECK(scripts.Of(0).hit && !scripts.Of(0).changes);
  CHECK(!scripts.Of(1).hit && scripts.Of(1).changes);  // taken away by the first, and sent along its way
  CHECK(!scripts.Of(2).changes);
  CHECK(scripts.WhenNear() == std::vector<int>{1});

  const auto life = it.details->NewLife(it.ground, {.kind = EventKind::Race, .riders = 1});
  LifeRider me{.known = true, .here = true, .board = {.offset = {950, 950, 0}}, .velocity = {5, 0, 0}};
  life->Step({&me, 1}, RidePhase::Riding, 0.0f);
  const ThingNow& second = life->Things().things[0];
  CHECK(second.shown && !life->Things().things[1].shown);  // the third is for showoffs only
  // Two of the second go along the way once somebody is near.
  me.board.offset = {50, 50, 40};
  life->Step({&me, 1}, RidePhase::Riding, 0.0f);
  life->Step({&me, 1}, RidePhase::Riding, 0.0f);
  CHECK(second.shown && second.pieces.size() == 2);
  if (second.pieces.size() == 2) CHECK(std::abs(second.pieces[1].offset.x - second.pieces[0].offset.x - 10.0f) < 0.1f);
  // The first takes it away when it is hit, for good: it doesn't set off any more.
  const auto again = it.details->NewLife(it.ground, {.kind = EventKind::Race, .riders = 1});
  const ThingNow& gone = again->Things().things[0];
  me.board.offset = {950, 950, 0};
  again->Step({&me, 1}, RidePhase::Riding, 0.0f);
  CHECK(gone.shown);
  (void)again->Met({.rider = 0, .solid = 0, .normal = {-1, 0, 0}, .velocity = {5, 0, 0}});
  again->Step({&me, 1}, RidePhase::Riding, 0.0f);
  CHECK(!gone.shown);
  me.board.offset = {50, 50, 40};
  for (int i = 0; i < 3; ++i) again->Step({&me, 1}, RidePhase::Riding, 0.0f);
  CHECK(!gone.shown);
  const auto points = it.details->NewLife(it.ground, {.kind = EventKind::Slopestyle, .riders = 1});
  CHECK(points->Things().things[1].shown);
}

// The game's way of a gondola: a ring of pieces, the first of which says so with its lowest bit.
SSX_TEST(SsxThingsFollowTheirWays) {
  const Small small;
  ssx1::CourseFiles files;
  CHECK(small.Into(files));
  std::vector<bool> awake(files.things.size(), true);
  game::cCoursePlay play(&files.data, files.ScriptBytes(), files.things, awake, 1, nullptr);
  const game::cCoursePlay::tEnter enter(play);
  game::cSplineCursor way;
  CHECK(way.init(0));
  CHECK(std::abs(way.getLength() - 2000.0f) < 1e-3f);
  game::t4Vector place, ahead;
  way.getPos(&place, &ahead, 1500.0f);
  CHECK(std::abs(place.Vector.X - 1500.0f) < 1e-2f && std::abs(ahead.Vector.X - 1.0f) < 1e-5f);
  way.getPos(&place, &ahead, 250.0f);
  CHECK(std::abs(place.Vector.X - 250.0f) < 1e-2f);
  CHECK(!way.init(1) && !way.init(-1));
}

namespace {

// One cell of 100 m with a sound in 20 m around its middle.
File SoundBoxes() {
  File f(0x70 + 12 + 2 * 4 + 0x7C);
  f.Put(4, 0.01f), f.Put(0x1C, 1), f.Put(0x20, 1);
  f.Put(0x74, 2);
  f.Put(0x7C, 0), f.Put(0x80, 5);  // the second isn't there, as in some of the game's own
  const size_t box = 0x84;
  f.Put(box, 5000.0f), f.Put(box + 4, 5000.0f), f.Put(box + 0x28, 2000.0f), f.Put(box + 0x30, 1);
  f.Half(box + 0x34, 1), f.Half(box + 0x38, 0x84), f.Half(box + 0x3A, 3);
  f.Put(box + 0x50, 10000.0f), f.bytes[box + 0x55] = 100, f.bytes[box + 0x58] = 1;
  return f;
}

struct Listener final : game::cSoundLibrary {
  std::map<int, int> playing;  // how loud
  std::vector<std::string> loaded;
  std::vector<float> stopped;
  int next = 1;
  bool BANK_load(int, const char* name) override { return loaded.emplace_back(name), true; }
  bool BANK_has(int, int patch) override { return patch < 100; }
  int SNDBANK_play(int, int, int vol, int, int) override { return playing[next] = vol, next++; }
  bool SNDover(int handle) override { return !playing.contains(handle); }
  void SNDset(int handle, int vol, int, int) override { playing[handle] = vol; }
  void SNDstop(int handle, float seconds) override { playing.erase(handle), stopped.push_back(seconds); }
};

game::tEar At(float x, float y) { return {{x * 100, y * 100, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}; }

}  // namespace

SSX_TEST(SsxSurroundingsAreHeardWhereTheyAre) {
  const File file = SoundBoxes();
  for (size_t size = 0; size < 0x84; ++size) CHECK(!game::tSoundBoxGrid().initBoxGrid(file.bytes.data(), size));
  Listener library;
  game::cBXAudio audio(&library);
  CHECK(audio.SoundBoxes.initBoxGrid(file.bytes.data(), file.bytes.size()));
  audio.SoundBoxes.CellSize = 10000.0f;
  const game::cBXAudio::tEnter enter(audio);
  audio.BankNames = {"river"};
  for (int i = 0; i < 5; ++i) audio.update(At(10, 10));
  audio.update(At(-500, 9999));  // not on the course at all
  CHECK(library.playing.empty() && library.loaded.empty());
  for (int i = 0; i < 5; ++i) audio.update(At(50, 45));
  CHECK(library.loaded == std::vector<std::string>{"river"} && library.playing.size() == 1);
  const int near = library.playing.begin()->second;
  audio.update(At(50, 31));
  CHECK(library.playing.size() == 1 && library.playing.begin()->second < near && near <= 100);
  for (int i = 0; i < 60; ++i) audio.update(At(10, 10));
  CHECK(library.playing.size() == 1);  // it goes on for a while after they have left
  for (int i = 0; i < 60; ++i) audio.update(At(10, 10));
  CHECK(library.playing.empty() && library.stopped == std::vector<float>{0.5f});
}

SSX_TEST(SsxThingsAreHeardWhenHit) {
  Listener library;
  game::cBXAudio audio(&library);
  const game::cBXAudio::tEnter enter(audio);
  audio.update(At(0, 0));
  const Small small;
  ssx1::CourseFiles files;
  CHECK(small.Into(files));
  game::tInstanceRecord& thing = *files.things[0];
  const game::t4Vector here(100.0f, 0.0f, 0.0f, 1.0f), far(9000.0f, 0.0f, 0.0f, 1.0f);
  audio.CollisionSound(here, 900.0f, &thing);  // one without a sound
  thing.CollisionSound = 7;
  audio.CollisionSound(far, 900.0f, &thing);
  audio.update(At(0, 0));
  CHECK(library.playing.empty());
  audio.CollisionSound(here, 900.0f, &thing);
  audio.CollisionSound(here, 900.0f, &thing);  // not again so soon
  audio.update(At(0, 0));
  CHECK_EQ(library.playing.size(), size_t{1});
  audio.WorldSound(files.things[1], 4);
  audio.update(At(0, 0));
  CHECK_EQ(library.playing.size(), size_t{2});
  audio.reset();
  CHECK(library.playing.empty());
}

// What is put somewhere rather than moved there isn't in between, and sheets of another size aren't mixed.
SSX_TEST(PeopleOfACrowdStayWhereTheyArePut) {
  ThingsNow a, b, at;
  a.things.resize(2), b.things.resize(2);
  for (ThingsNow* now : {&a, &b}) {
    for (ThingNow& t : now->things) t.shown = true, t.pieces = {{.offset = {now == &a ? 0.0f : 2.0f, 0, 0}}};
    now->things[1].jumps = true;
    now->sheets.push_back({.number = 1, .points = std::vector<Vec3>(now == &a ? 16 : 32, Vec3{now == &a ? 0.0f : 2.0f, 0, 0})});
  }
  Between(a, b, 0.5f, at);
  CHECK(at.things[0].pieces[0].offset.x == 1.0f && at.things[1].pieces[0].offset.x == 2.0f);
  CHECK(at.sheets[0].points.size() == 32 && at.sheets[0].points[0].x == 2.0f);
}
