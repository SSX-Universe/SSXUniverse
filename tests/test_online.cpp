// SSX Online: the course type, its renderer on the Null backend (which asserts on RHI misuse), the free camera, and
// SSX 3's content reader on a small world made up here.
#include "outfit.h"
#include "show.h"
#include "song.h"
#include "sounds.h"
#include "world_stream.h"
#include "ssx/online/ssx3/world_file.h"
#include "ubers.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/online/pace.h"
#include "ssx/online/race.h"
#include "ssx/online/records.h"
#include "ssx/online/ssx3/content.h"
#include "ssx/online/ssx3/style.h"
#include "ssx/online/tricky/style.h"
#include "ssx/online/content.h"
#include "ssx/online/course_build.h"
#include "ssx/online/course_renderer.h"
#include "ssx/online/figure_picture.h"
#include "ssx/online/free_camera.h"
#include "ssx/online/rider_wire.h"
#include "ssx/online/sounds.h"
#include "ssx/online/style.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "test_framework.h"
#include "rider_shade.h"
#include "riders.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace ssx;
using namespace ssx::online;

namespace {

bool Near(float a, float b, float within = 0.01f) { return std::fabs(a - b) <= within; }

// --- Courses ---

// Two triangles on the ground, one of them see-through, and a sky of one.
Course SmallCourse() {
  Course c;
  c.id = "test/course/one";
  c.textures.push_back({2, 2, std::vector<u8>(16, 200)});
  c.lightMaps.push_back({1, 1, {0, 0, 0, kLightOne}});
  c.materials = {{.texture = 0, .lightMap = 0}, {.texture = 0, .blend = CourseBlend::Alpha}, {.blend = CourseBlend::Add}};
  for (CourseMesh* mesh : {&c.world, &c.sky}) {
    mesh->vertices.resize(3);
    mesh->vertices[1].position = {1, 0, 0};
    mesh->vertices[2].position = {0, 1, 0};
    mesh->indices = {0, 1, 2};
    mesh->parts = {{0, 0, 3, {}}};
  }
  for (const u32 material : {1u, 2u}) {
    c.world.parts.push_back({material, static_cast<u32>(c.world.indices.size()), 3, {}});
    c.world.indices.insert(c.world.indices.end(), {0, 1, 2});
  }
  c.startDirection = {1, 0, 0};
  return c;
}

const CourseRoute kNoRoute;

// Snow is told of in one measure, whether its flakes are in a few boxes or in one.
// SSX Tricky's Snowdream has lamps of 600, 840, 1200, before its riders' light is made brighter.
SSX_TEST(BrightLampsAreNotDamagedOnes) {
  Course course;
  course.lamps = {{.place = {1, 0, 1}, .colour = {900, 1260, 1800}}, {.place = {1, 1, 1}, .colour = {-127, -127, -127}, .tints = true}};
  std::string why;
  CHECK(ValidCourse(course, &why));
  CHECK_EQ(why, std::string());
  course.lamps[0].colour = {1e6f, 0, 0};
  CHECK(!ValidCourse(course, &why));
}

SSX_TEST(SnowfallSaysHowHardItSnows) {
  CHECK_EQ(CourseSnowfall{.flakes = 300.0f}.Thickness(), 300.0f);
  const CourseSnowfall even{.flakes = 1000.0f, .reach = 10.0f}, further{.flakes = 8000.0f, .reach = 20.0f};
  CHECK(std::abs(even.Thickness() - further.Thickness()) < 0.01f);
  CHECK(even.Thickness() > 100.0f && even.Thickness() < 1000.0f);
}

// A room in one game hangs in the sky of another's course.
SSX_TEST(CourseTakesInAnothersSky) {
  Course room = SmallCourse();
  room.flipbooks.push_back({.textures = {0}});
  room.fog.values.push_back({.density = 1.0f});
  room.sun.values.push_back({.texture = 0, .strength = 1.0f});
  room.sunRays = {{0.0f, 1.0f}};
  const size_t materials = room.materials.size();
  Course sky;
  sky.id = "other/sky/one";
  sky.textures = {{1, 1, {1, 2, 3, 255}}, {1, 1, {4, 5, 6, 255}}};
  sky.flipbooks.push_back({.textures = {1, 0}});
  sky.materials = {{.texture = 1}, {.flipbook = 0}, {}};
  sky.sky = SmallCourse().sky;
  sky.sky.parts = {{0, 0, 3, {}}, {1, 0, 3, {}, 4, 5}, {2, 0, 3, {}}};
  sky.fog.values.push_back({.colour = {0.25f, 0.5f, 0.75f}});
  Course sunny = SmallCourse(), bare = sunny;
  sunny.textures = sky.textures;
  sunny.sun.values.push_back({.texture = 0, .rayTexture = 1});
  sunny.sunRays = {{0.0f, 0.5f}, {1.0f, 0.25f}};
  HangIn(bare, sunny);
  CHECK(bare.sunRays.size() == 2 && bare.sun.values.size() == 1);
  CHECK_EQ(bare.textures[static_cast<size_t>(bare.sun.values[0].rayTexture)].rgba[0], 4);
  HangIn(room, sky);
  CHECK(room.sunRays.empty());
  std::string error;
  CHECK(ValidCourse(room, &error));
  CHECK_EQ(error, "");
  CHECK(room.id != SmallCourse().id && room.world.parts.size() == SmallCourse().world.parts.size());
  CHECK_EQ(room.sky.parts.size(), 3u);
  if (room.sky.parts.size() != 3 || room.materials.size() != materials + 3) return;
  const auto of = [&](size_t part) { return room.materials[room.sky.parts[part].material]; };
  CHECK_EQ(room.textures[static_cast<size_t>(of(0).texture)].rgba[0], 4);
  const CourseFlipbook& book = room.flipbooks[static_cast<size_t>(of(1).flipbook)];
  CHECK_EQ(room.textures[static_cast<size_t>(book.textures[0])].rgba[0], 4);
  CHECK(room.sky.parts[1].motion < 0 && room.sky.parts[1].thing < 0);  // those are the other course's
  CHECK(of(2).texture < 0 && of(2).lightMap < 0);
  CHECK(room.sun.values.empty());
  CHECK(room.fog.values.size() == 1 && room.fog.values[0].density == 0.0f && room.fog.values[0].colour.z == 0.75f);
}

SSX_TEST(CourseChecksItsOwnReferences) {
  std::string error;
  CHECK(ValidCourse(SmallCourse(), &error));
  const auto broken = [](auto change) {
    Course c = SmallCourse();
    change(c);
    std::string why;
    return !ValidCourse(c, &why) && !why.empty();
  };
  CHECK(broken([](Course& c) { c.materials[0].texture = 1; }));
  CHECK(broken([](Course& c) { c.materials[0].lightMap = 1; }));
  CHECK(broken([](Course& c) { c.world.parts[0].thing = 0; }));
  CHECK(broken([](Course& c) { c.things.emplace_back(), c.world.parts[0].thing = 0; }));  // one without pieces
  CHECK(broken([](Course& c) { c.textures[0].rgba.pop_back(); }));
  CHECK(broken([](Course& c) { c.world.parts[0].material = 3; }));
  CHECK(broken([](Course& c) { c.world.parts[0].firstIndex = 0xFFFFFFFF; }));
  CHECK(broken([](Course& c) { c.world.parts[0].indexCount = 4; }));
  CHECK(broken([](Course& c) { c.sky.indices[2] = 3; }));
  CHECK(broken([](Course& c) { c.fog = {.values = {{}}, .width = 1, .height = 1, .cells = {1}}; }));
  CHECK(broken([](Course& c) { c.materials[0].reflection = 1; }));
  CHECK(broken([](Course& c) { c.materials[0].flipbook = 0; }));
  CHECK(broken([](Course& c) { c.flipbooks = {{}}; }));
  CHECK(broken([](Course& c) { c.world.parts[0].motion = 0; }));
  CHECK(broken([](Course& c) { c.motions = {{.parent = 0}}; }));
  CHECK(broken([](Course& c) { c.motions = {{.path = 0}}; }));
  CHECK(broken([](Course& c) { c.paths = {{}}; }));
  CHECK(broken([](Course& c) { c.cables = {{.path = 0}}; }));
  CHECK(broken([](Course& c) { c.rails = {{.path = 0}}; }));
  CHECK(broken([](Course& c) { c.solids = {{}}; }));
  CHECK(broken([](Course& c) { c.solidShapes = {{.points = {{}}, .faces = {{0, 0, 1}}}}; }));
  CHECK(broken([](Course& c) { c.solidShapes = {{}}, c.solids = {{.size = 0.0f}}; }));
  CHECK(broken([](Course& c) { c.ground = {{.kind = GroundKind::Count}}; }));
  CHECK(broken([](Course& c) { c.ground = {{}}, c.ground[0].c[3] = {NAN, 0, 0}; }));
  CHECK(broken([](Course& c) { c.cloths = {{.material = 99}}; }));
  CHECK(broken([](Course& c) { c.glow = {.values = {{}}, .width = 1, .height = 1, .cells = {1}}; }));
  CHECK(broken([](Course& c) { c.tint = {.values = {{}}, .width = 1, .height = 1, .cells = {1}}; }));
  CHECK(broken([](Course& c) { c.sun = {.values = {{.texture = 9}}, .width = 1, .height = 1, .cells = {0}}; }));
  CHECK(broken([](Course& c) { c.snowfall = {.values = {{}}, .width = 1, .height = 1, .cells = {1}}; }));
  CHECK(broken([](Course& c) { c.sun.values = {{.rayTexture = 9}}; }));
  CHECK(broken([](Course& c) { c.sunRays = {{NAN, 1.0f}}; }));
  CHECK(broken([](Course& c) { c.sunRays = {{1.0f, 1.0f}, {0.5f, 1.0f}}; }));
  CHECK(broken([](Course& c) { c.snowfall.values = {{.reach = -1.0f}}; }));
  CHECK(broken([](Course& c) { c.snowfall.values = {{.flakes = NAN}}; }));
  CHECK(broken([](Course& c) { c.halos = {{.texture = 0, .strength = INFINITY}}; }));
  CHECK(broken([](Course& c) { c.halos = {{.texture = 9}}; }));
  CHECK(broken([](Course& c) { c.halos = {{.texture = 0, .motion = 0}}; }));
  CHECK(broken([](Course& c) { c.puffs = {{.texture = 9}}; }));
  CHECK(broken([](Course& c) { c.lamps = {{.place = {NAN, 0, 0}}}; }));
  CHECK(broken([](Course& c) { c.lamps = {{.reach = 0}}; }));
  CHECK(!broken([](Course& c) { c.lamps = {{}}, c.lampMap = {.size = 1, .across = 2, .down = 1, .first = {0, 0, 1}, .lamps = {0}}; }));
  CHECK(broken([](Course& c) { c.lampMap = {.size = 1, .across = 2, .down = 1, .first = {0, 0, 1}, .lamps = {0}}; }));  // no such lamp
  CHECK(broken([](Course& c) { c.lamps = {{}}, c.lampMap = {.size = 1, .across = 2, .down = 1, .first = {0, 1}, .lamps = {0}}; }));
  CHECK(broken([](Course& c) { c.lamps = {{}}, c.lampMap = {.size = 1, .across = 2, .down = 1, .first = {0, 2, 1}, .lamps = {0}}; }));
  CHECK(broken([](Course& c) { c.lamps = {{}}, c.lampMap = {.size = NAN, .across = 1, .down = 1, .first = {0, 0}}; }));
  CHECK(broken([](Course& c) { c.tracks.texture = 9; }));
  CHECK(broken([](Course& c) { c.tracks.spacing = 0; }));
  CHECK(broken([](Course& c) { c.flares = {{.texture = 9}}; }));
  CHECK(broken([](Course& c) { c.flake = 9; }));
  CHECK(broken([](Course& c) { c.glint = 9; }));
  CHECK(broken([](Course& c) { c.glintGroups = {{.first = 1, .count = 0xFFFFFFFF}}; }));
  CHECK(broken([](Course& c) { c.flashes = {{.texture = 9}}; }));
  CHECK(broken([](Course& c) { c.flashes = {{.texture = 0, .pause = 0}}; }));
  CHECK(broken([](Course& c) { c.emitters = {{.textures = {9}}}; }));
  CHECK(broken([](Course& c) { c.emitters = {{.textures = {0}, .count = 0xFFFFFFFF}}; }));
  CHECK(broken([](Course& c) { c.emitters = {{.textures = {0}, .pace = 0}}; }));
  CHECK(broken([](Course& c) { c.fog = {.values = {{}}, .width = 2, .height = 1, .cells = {0}}; }));
  CHECK(broken([](Course& c) { c.fog = {.values = {{.nearDistance = 5, .farDistance = 5}}, .width = 1, .height = 1, .cells = {0}}; }));
  CHECK(broken([](Course& c) { c.pointsRoute.ways.push_back({.points = {{0, 0, 0}}}); }));  // a way for points events too
}

SSX_TEST(CourseFogIsFoundByPlace) {
  CourseAreas<CourseFog> map{.values = {{.density = 1}, {.density = 2}}, .originX = -10, .originY = 100, .cellSize = 10, .width = 2, .height = 2,
                   .cells = {0, 1, 1, 0}};
  CHECK_EQ(map.At({-5, 105, 0})->density, 1.0f);
  CHECK_EQ(map.At({5, 105, 0})->density, 2.0f);
  CHECK_EQ(map.At({-5, 115, 0})->density, 2.0f);
  CHECK_EQ(map.At({-9999, -9999, 0})->density, 1.0f);  // the nearest cell counts outside
  CHECK_EQ(map.At({9999, -9999, 0})->density, 2.0f);
  CHECK(CourseAreas<CourseFog>{}.At({}) == nullptr);
}

SSX_TEST(LinesAreLedRoundWhatStandsAcrossThem) {
  RouteLine line;
  for (int i = 0; i <= 20; ++i) line.points.push_back({static_cast<float>(i) * 10.0f, 0, 0});
  MeasureLine(line);
  line.marks = {{RouteMark::Kind::Rail, 10, 20}, {RouteMark::Kind::Jump, 95, 105}, {RouteMark::Kind::Rail, 170, 180}};
  const RouteLine before = line;
  const Vec3 around[] = {{70, 20, 0}, {100, 30, 0}, {130, 20, 0}};
  const Vec3 from{105, -20, 0}, to{105, 20, 0};

  // What isn't in the way, beside the line or far above it, changes nothing.
  CHECK(!LeadRound(line, {105, 5, 0}, {105, 20, 0}, around));
  CHECK(!LeadRound(line, {105, -20, 500}, {105, 20, 500}, around));
  CHECK(!LeadRound(line, from, to, {}));
  CHECK(line.points.size() == before.points.size());

  // Round it and on: nothing left near what stands there, further than before, and the marks after it where they were.
  CHECK(LeadRound(line, from, to, around));
  CHECK(line.points.size() == line.along.size() && line.points.back().x == 200.0f && LengthOf(line) > LengthOf(before));
  for (size_t i = 1; i < line.along.size(); ++i) CHECK(line.along[i] > line.along[i - 1]);
  CHECK(std::abs(PlaceAlong(line, 0.0f).x) < 0.01f);
  for (float along = 0.0f; along < LengthOf(line); along += 1.0f) {
    const Vec3 p = PlaceAlong(line, along);
    CHECK(std::abs(p.x - 105.0f) > 2.0f || p.y > 20.0f);
  }
  CHECK(line.marks.size() == 2 && line.marks[0].from == 10.0f);
  CHECK(std::abs(PlaceAlong(line, line.marks[1].from).x - 170.0f) < 0.1f);
  CHECK(!LeadRound(line, from, to, around));  // and only once

  // One that ends behind it ends where the way round does.
  RouteLine ends = before;
  ends.points.resize(13), ends.along.resize(13), ends.marks.clear();
  CHECK(LeadRound(ends, from, to, around));
  CHECK(ends.points.back().x == 130.0f && ends.points.back().y == 20.0f);
}

SSX_TEST(CourseTexturesScroll) {
  CourseScroll s{.speed = {0.5f, 0}};
  CHECK(Near(s.At(1).x, 0.5f) && Near(s.At(3).x, 0.5f) && Near(s.At(1).y, 0));
  s.off = 1;  // a second on, a second off
  CHECK(Near(s.At(1.5).x, 0.5f) && Near(s.At(2.5).x, 0.75f));
  s.kind = CourseScroll::Kind::BackAndForth;
  CHECK(Near(s.At(1.5).x, 0.5f) && Near(s.At(2.5).x, 0.25f) && Near(s.At(3.5).x, 0));
  s.kind = CourseScroll::Kind::Eased;
  CHECK(Near(s.At(1).x, 0.125f) && Near(s.At(0.5).x, 0.0625f) && Near(s.At(3.5).x, 0));
  s.on = 0;
  CHECK(Near(s.At(5).x, 0));
}

SSX_TEST(CourseMotionsFollowCurvesAndPaths) {
  // Ten metres up in two seconds, over and over; and something ten metres beside it that goes along.
  CourseMotion lift{.base = {.offset = {100, 0, 0}}, .keyed = true, .to = 2};
  lift.curves[2].pieces = {{{0, 0, 5, 0}, 0, 2}};
  CourseMotion rider{.parent = 0, .base = {.offset = {0, 10, 0}}};
  // A straight path of 20 metres along y.
  CoursePath path{.pieces = {{.c = {Vec3{}, Vec3{}, Vec3{0, 20, 0}, Vec3{5, 0, 0}}, .along = {0, 0, 0.05f, 0}, .length = 20}}, .length = 20};
  CourseMotion car{.path = 0, .speed = 4, .distance = 2};
  std::vector<Placement> at;
  EvaluateMotions({lift, rider, car}, {path}, 3, at);
  CHECK_EQ(at.size(), 3u);
  CHECK(Near(at[0].offset.x, 100) && Near(at[0].offset.z, 5));
  CHECK(Near(at[1].offset.y, 10) && Near(at[1].offset.z, 5));
  CHECK(Near(at[2].offset.x, 5) && Near(at[2].offset.y, 14));
  CHECK(Near(at[2].Direction({1, 0, 0}).y, 1));  // faces the way it goes
  EvaluateMotions({lift, rider, car}, {path}, 1000.5, at);  // round and round
  CHECK(Near(at[0].offset.z, 2.5f) && at[2].offset.y >= 0 && at[2].offset.y <= 20);
}

SSX_TEST(CourseClothStaysHeld) {
  CourseCloth cloth;
  cloth.corners = {Vec3{0, 0, 2}, Vec3{3, 0, 2}, Vec3{0, 0, 0}, Vec3{3, 0, 0}};
  for (CourseCloth::Wave& w : cloth.waves) w = {1, 0.3f, 1};
  const ClothPoints points = ClothAt(cloth, 0.3, WindAt(0.3, 0.3f));
  for (size_t row = 0; row < kClothRows; ++row) CHECK(Near(points[row * kClothColumns].x, 0));
  CHECK(Length(points[kClothColumns - 1] - cloth.corners[1]) > 0.05f);  // the other side is free
  for (double t = 0; t < 20; t += 0.37) CHECK(WindAt(t, 1) >= 0 && WindAt(t, 1) <= 1);
}

SSX_TEST(ContentIdsNameTheirGame) {
  CHECK_EQ(ContentGame("ssx3/course/ARA1"), "ssx3");
  CHECK_EQ(ContentGame("ssx3"), "");
  CHECK_EQ(ContentGame(""), "");
  CHECK_EQ(online::ssx3::OnlineCourseId("ARA1"), "ssx3/course/ARA1");
}

SSX_TEST(CamerasTurnAroundAPlace) {
  const online::Vec3 middle{3, -2, 1};
  const online::CameraView from{.position = middle + online::Vec3{-10.9f, -1.6f, 3.3f}, .yaw = 0.38f, .pitch = -0.285f, .fieldOfView = 0.68f};
  // Where the middle is in the picture: to the right, up, and ahead.
  const auto seen = [&](const online::CameraView& v) {
    const online::Vec3 to = middle - v.position, right = v.Right(), forward = v.Forward();
    return online::Vec3{online::Dot(to, right), online::Dot(to, online::Cross(right, forward)), online::Dot(to, forward)};
  };
  const online::Vec3 before = seen(from);
  for (const float turn : {0.0f, 0.7f, 2.0f, 3.1f, -2.6f}) {
    for (const float tilt : {0.0f, -0.2f, 0.5f, 0.9f}) {
      const online::CameraView view = online::TurnedAround(from, middle, turn, tilt);
      CHECK(online::Length(seen(view) - before) < 1e-3f);
      CHECK(Near(view.pitch, from.pitch - tilt) && Near(std::remainder(view.yaw - from.yaw - turn, 6.2831853f), 0.0f, 1e-4f));
      CHECK(tilt == 0.0f || (view.position.z > from.position.z) == (tilt > 0.0f));
    }
  }
  CHECK(online::Length(online::TurnedAround(from, middle, 0, 0).position - from.position) < 1e-4f);
}

SSX_TEST(WallsAreInTheWayFromOutside) {
  const online::WaitingRoom::Wall wall{.thing = 0, .at = {2, 0, 0}, .out = {1, 0, 0}};
  CHECK(wall.InTheWay({5, 9, 3}, false) && !wall.InTheWay({-5, 0, 3}, true));
  // Right along it, it stays as it was.
  CHECK(wall.InTheWay({2, 9, 3}, true) && !wall.InTheWay({2, 9, 3}, false));
}

SSX_TEST(FreeCameraFliesWhereItLooks) {
  FreeCamera camera;
  // A wall across the way back keeps it on this side.
  CourseMesh wall;
  for (const Vec3 corner : {Vec3{0, 48, 0}, Vec3{200, 48, 0}, Vec3{100, 48, 100}}) wall.vertices.push_back({.position = corner});
  wall.indices = {0, 1, 2};
  CHECK(Near(FirstHit(wall, {100, 50, 10}, {100, 46, 10}), 0.5f));
  CHECK_EQ(FirstHit(wall, {100, 50, 10}, {100, 49, 10}), 1.0f);
  CHECK_EQ(FirstHit(wall, {100, 50, 110}, {100, 46, 110}), 1.0f);
  camera.LookFrom({100, 50, 10}, {0, 1, 0}, wall);
  CHECK(camera.View().position.y > 48.0f && camera.View().position.y < 50.0f);

  camera.LookFrom({100, 50, 10}, {0, 1, 0}, {});
  CHECK(camera.View().position.y < 50.0f && camera.View().position.z > 10.0f);  // behind and above
  CHECK(Near(camera.View().Forward().x, 0) && camera.View().Forward().y > 0.9f);
  CHECK(Near(camera.View().Right().x, 1));
  const Vec3 before = camera.View().position;
  for (int i = 0; i < 60; ++i) camera.Update({.forward = 1}, 1.0f / 60.0f);
  CHECK(camera.View().position.y > before.y + 10.0f);
  for (int i = 0; i < 600; ++i) camera.Update({.lookUp = 1}, 1.0f / 60.0f);
  CHECK(camera.View().Forward().z < 1.0f && camera.View().pitch < 1.5708f);  // never over the top
}

SSX_TEST(CourseRendererKeepsTheRenderRules) {
  rhi::DeviceDesc desc;
  desc.backend = rhi::Backend::Null;
  desc.width = 320;
  desc.height = 180;
  const auto device = rhi::CreateDevice(desc);
  CourseRenderer renderer(*device);
  CHECK(renderer.Init());
  const auto frame = [&] {
    rhi::CommandList* cl = device->BeginFrame();
    CHECK(cl != nullptr);
    if (!cl) return;
    renderer.Prepare(*cl, {}, {0, 0, 320, 180}, 1.0, 0.016f);
    renderer.Draw(*cl, {}, {0, 0, 320, 180});
    device->EndFrame();
  };
  frame();  // with no course yet
  Course course = SmallCourse();
  CHECK(renderer.SetCourse(course));
  frame();
  frame();
  course.fog = {.values = {{.density = 1}}, .width = 1, .height = 1, .cells = {0}};
  course.glow = {.values = {{.wide = 0.5f, .widest = 1}}, .width = 1, .height = 1, .cells = {0}};
  course.tint = {.values = {{.add = {0, 0, 0.1f}}}, .width = 1, .height = 1, .cells = {0}};
  course.flipbooks = {{.textures = {0}, .perSecond = 10}};
  course.materials[0].flipbook = 0;
  course.materials[0].reflection = 0;
  course.materials[0].reflects = CourseReflection::Around;
  course.motions = {{.base = {.offset = {1, 2, 3}}}};
  course.world.parts[0].motion = 0;
  course.cloths = {{}, {}};
  course.paths = {{.pieces = {{.c = {Vec3{}, Vec3{}, Vec3{10, 0, 0}, Vec3{}}, .length = 10}}, .length = 10}};
  course.cables = {{.path = 0}};
  course.sun = {.values = {{.texture = 0}}, .width = 1, .height = 1, .cells = {0}};
  course.flares = {{.texture = 0, .along = 0.5f}};
  course.flake = 0;
  course.snowfall = {.values = {{.flakes = 1, .drifts = 1, .wind = 5, .gusts = 1}}, .width = 1, .height = 1, .cells = {0}};
  course.halos = {{.texture = 0, .place = {10, 0, 0}, .strength = 2, .glare = true}, {.texture = 0, .place = {10, 1, 0}, .motion = 0, .spin = 1, .twin = true}};
  course.flashes = {{.texture = 0, .middle = {20, 0, 0}, .across = {0, 1, 0}, .up = {0, 0, 1}}};
  course.glints = {{{5, 0, 0}, {0.5f, 0, 0}}, {{6, 0, 0}, {-0.5f, 0, 0}}};
  course.glintGroups = {{.middle = {5, 0, 0}, .radius = 1, .count = 2}};
  course.glint = 0;
  course.glitter = {.values = {{.part = 1}}, .width = 1, .height = 1, .cells = {0}};
  course.puffs = {{.texture = 0, .place = {30, 0, 0}, .radius = 5}};
  course.emitters = {{.textures = {0, 0}, .texturesPerSecond = 5, .count = 20, .trail = 3, .trailStep = 0.1f, .place = {20, 0, 0}, .velocity = {0, 0, 4}}};
  CHECK(renderer.SetCourse(course));  // another in its place
  const CourseFigure plain{.board = {.offset = {0, 0, 1}}};
  renderer.SetFigures({&plain, 1});
  frame();
  // Somebody with a shadow, a lamp beside them and a track behind, for longer than a track lasts.
  course.look = {.shadow = 0.2f};
  course.tracks = {.texture = 0, .points = 4, .fading = 2};
  // The same as SSX Tricky's courses have it: a lamp that colours the other's light, snow in one box, a sun with rays.
  course.lamps = {{.place = {1, 0, 1}}, {.place = {1, 1, 1}, .colour = {-0.5f, 0, 0}, .tints = true}};
  course.snowfall = {.values = {{.flakes = 50, .fall = 3, .reach = 10, .glows = true}}, .width = 1, .height = 1, .cells = {0}};
  course.sun.values = {{.texture = 0, .direction = {1, 0, 0}, .zooms = true, .rayTexture = 0, .rayStrength = 0.5f}};
  course.sunRays = {{0.0f, 1.0f}, {2.0f, 0.5f}, {4.0f, 0.25f}};
  course.halos = {{.texture = 0, .place = {10, 0, 0}, .glare = true, .upright = true, .grows = 1, .before = 2, .furthest = 50}};
  CHECK(renderer.SetCourse(course));
  const Figure skin{.intoBones = {{}}, .vertices = {{.position = {0, 0, 0}, .normal = {0, 0, 1}}, {.position = {1, 0, 1}, .normal = {0, 0, 1}}, {.position = {0, 1, 1}, .normal = {0, 0, 1}}},
                    .indices = {0, 1, 2}, .parts = {{.indexCount = 3}, {.underfoot = true, .indexCount = 3}}};
  const i32 number = renderer.AddFigure(skin);
  CHECK(number >= 0);
  for (int i = 0; i < 12; ++i) {
    const float x = static_cast<float>(i);
    const CourseFigure figure{.figure = number, .bones = {{.offset = {x, 0, 1}}}, .boardShadow = i == 6 ? 1.0f : i % 3 == 0 ? 0.4f : 0.0f, .pressing = {.on = i != 6, .left = {x, 0.2f, 0}, .right = {x, -0.2f, 0}}};
    const std::array<CourseFigure, 5> all{figure, figure, plain, figure, figure};
    renderer.SetFigures(std::span(all).first(i % 2 == 0 ? 1 : 5));
    frame();
  }
  // Who glows, whole or underfoot, with a ribbon of light behind them; a ribbon that says more than there is isn't drawn.
  Image picture{.width = 2, .height = 2};
  picture.rgba.assign(16, 200);
  renderer.SetSprayPictures({&picture, 1});
  auto spray = std::make_shared<RiderSpray>();
  for (int i = 0; i < 8; ++i) spray->edges.push_back({.place = {5.0f + static_cast<float>(i / 2), i % 2 ? 0.5f : -0.5f, 1}, .uv = {static_cast<float>(i % 2), 0.4f * static_cast<float>(i / 2)}, .colour = {2, 2, 2, 1}});
  spray->ribbons = {{.picture = 0, .first = 0, .count = 8, .blend = SpriteBlend::Add, .repeats = true}, {.picture = 0, .first = 0, .count = 8}, {.picture = 0, .first = 4, .count = 8},
                    {.picture = 0, .first = 0, .count = 8, .blend = SpriteBlend::Brighten, .onGround = true, .nearer = 0.1f}};
  spray->puffs = {{.picture = 0, .place = {4, 0, 1}, .radius = 0.2f, .uvFrom = {1, 0}, .uvTo = {0, 0.5f}}};
  for (const bool whole : {false, true}) {
    const CourseFigure glows{.figure = number, .bones = {{.offset = {3, 0, 1}}}, .spray = spray, .glow = {.whole = whole, .underfoot = true, .light = {2, 2, 2}}};
    renderer.SetFigures({&glows, 1});
    frame();
  }
  course.materials.clear();
  CHECK(!renderer.SetCourse(course));
  frame();
}

SSX_TEST(LampsLightWhatFacesThem) {
  Vec3 way;
  const CourseLamp lamp{.place = {0, 0, 10}, .direction = {0, 0, -1}, .strength = 8, .reach = 20, .fadesFrom = 16, .inner = 0.9f, .outer = 0.7f, .falloff = 1};
  CHECK(Near(LampAt(lamp, {0, 0, 8}, way), 4.0f) && Near(way.z, 1));
  CHECK(Near(LampAt(lamp, {0, 0, 9.5f}, way), 8.0f));       // no stronger than a metre away
  CHECK(Near(LampAt(lamp, {0, 0, -8}, way), 8.0f / 18.0f * 0.5f));
  CHECK(LampAt(lamp, {0, 0, -11}, way) == 0.0f && LampAt(lamp, {0, 0, 12}, way) == 0.0f && LampAt(lamp, {8, 0, 8}, way) == 0.0f);
  LightAround light{.terms = {}};
  light.Add({0, 0, 1}, {1, 0.5f, 0});
  CHECK(light.At({0, 0, 1}).x > 0.9f && Near(light.At({0, 0, 1}).y, light.At({0, 0, 1}).x * 0.5f) && light.At({0, 0, 1}).z == 0.0f);
  CHECK(light.At({0, 0, 1}).x > light.At({1, 0, 0}).x && light.At({1, 0, 0}).x > light.At({0, 0, -1}).x - 0.1f);
  LightAround beam{.terms = {}};  // one that isn't evened out has a side that is quite dark
  beam.beams[0] = {.from = {0, 0, 1}, .colour = {1, 0.5f, 0}};
  CHECK(Near(beam.At({0, 0, 1}).x, 1) && Near(beam.At({0, 0.8f, 0.6f}).y, 0.3f) && beam.At({0, 0, -1}).x == 0.0f && beam.At({1, 0, 0}).x == 0.0f);
}

// --- How another game plays ---

// No game is the usual one: this one has its own buttons, speed, rules and display, and shares nothing with SSX 3.
class SledStyle final : public Style {
public:
  struct Sled final : Riders {
    RiderState state;
    size_t Count() const override { return 1; }
    void Step(std::span<const RideInput> inputs) override {
      const RideInput& in = inputs[0];
      if (in.phase == RidePhase::Waiting) return;
      state.velocity = {in.right.y * 10.0f + (in.Down(PadButton::North) ? 5.0f : 0.0f), 0, 0};
      state.board.offset = state.board.offset + state.velocity * 0.1f;
    }
    const RiderState& State(size_t) const override { return state; }
  };
  struct Board final : Hud {
    std::vector<Image> none;
    const std::vector<Image>& Pictures() const override { return none; }
    void Draw(const HudView& view, std::vector<HudQuad>& out) const override { out.push_back({.size = {view.speed, 10}}); }
  };
  const char* GameId() const override { return "sled"; }
  double StepSeconds() const override { return 0.1; }
  double StartSeconds() const override { return 1.0; }
  std::unique_ptr<Riders> NewRiders(const Ground&, const CourseRoute&, std::string_view, std::span<const RiderSetup> riders, const EventRules&) const override {
    auto sled = std::make_unique<Sled>();
    sled->state.board.offset = riders[0].start;
    return sled;
  }
  std::unique_ptr<Hud> LoadHud(std::string*) const override { return std::make_unique<Board>(); }
  struct Bell final : RideSounds {
    void Begin(audio::Stage& stage) override { stage.StopAll(); }
    void Step(const SoundMoment& now, audio::Stage& stage) override {
      auto wave = std::make_shared<audio::Wave>(audio::Wave{.rate = 1000, .channels = {std::vector<i16>(100, 1000)}});
      auto bell = std::make_shared<audio::Patch>();
      bell->layers.push_back({.wave = wave, .volume = Length(now.rider.velocity) / 15.0f});
      stage.Play(bell, {});
    }
  };
  std::unique_ptr<RideSounds> LoadSounds(std::string_view, std::string_view, const CourseDetails*, std::string*) const override { return std::make_unique<Bell>(); }
  bool Do(std::string_view what, RideInput& in) const override {
    if (what == "push") in.Press(PadButton::North);
    return what == "push";
  }
};

// Pictures between two steps have all of the camera between them: what isn't jerks the whole picture along with every step.
SSX_TEST(PicturesBetweenStepsMoveAllOfTheCamera) {
  online::RiderState a, b;
  a.camera = {.position = {1, 2, 3}, .yaw = 3.0f, .pitch = 0.1f, .fieldOfView = 1.0f, .roll = 0.2f};
  b.camera = {.position = {3, 4, 5}, .yaw = -3.0f, .pitch = 0.3f, .fieldOfView = 1.2f, .roll = -0.4f};
  const online::CameraView half = online::Between(a, b, 0.5f).camera;
  const auto close = [](float x, float y) { return std::abs(x - y) < 1e-5f; };
  CHECK(close(half.position.x, 2) && close(half.position.y, 3) && close(half.position.z, 4));
  CHECK(close(std::abs(half.yaw), 3.1415927f));  // the short way round
  CHECK(close(half.pitch, 0.2f) && close(half.fieldOfView, 1.1f) && close(half.roll, -0.1f));
  // The short way for the tilt as well.
  a.camera.roll = 3.0f, b.camera.roll = -3.0f;
  CHECK(close(std::abs(online::Between(a, b, 0.5f).camera.roll), 3.1415927f));
}

SSX_TEST(AnyGameCanPlay) {
  const SledStyle sled;
  const auto ssx3 = ssx3::MakeOnlineStyle();
  const Ground ground;
  const auto tricky = tricky::MakeOnlineStyle();
  for (const Style* style : {static_cast<const Style*>(&sled), static_cast<const Style*>(ssx3.get()), static_cast<const Style*>(tricky.get())}) {
    const auto rider = style->NewRider(ground, kNoRoute, nullptr, {1, 2, 3}, {1, 0, 0});
    for (int i = 0; i < 10; ++i) rider->Step({.phase = RidePhase::Waiting});
    CHECK(Length(rider->State().board.offset - Vec3{1, 2, 3}) < 1.0f);
  }
  // Each has words of its own for what there is to do.
  RideInput in;
  CHECK(sled.Do("push", in) && !sled.Do("jump", in) && ssx3->Do("jump", in) && !ssx3->Do("push", in));
  CHECK(in.Down(PadButton::North) && in.Down(PadButton::South) && !in.Down(PadButton::West));
  const auto rider = sled.NewRider(ground, kNoRoute, nullptr, {}, {1, 0, 0});
  rider->Step({.right = {0, 1}, .buttons = in.buttons});
  CHECK(Near(rider->State().velocity.x, 15) && rider->State().details == nullptr);
  std::vector<HudQuad> quads;
  sled.LoadHud(nullptr)->Draw({.speed = 15}, quads);
  CHECK(quads.size() == 1 && quads[0].size.x == 15.0f);
  audio::Stage stage(1000);
  const auto bell = sled.LoadSounds("", "", nullptr, nullptr);
  bell->Begin(stage);
  const CameraView ear;
  bell->Step({.rider = rider->State(), .ear = ear}, stage);
  std::vector<i16> out(40);
  stage.Render(out.data(), 20);
  CHECK(out[0] > 690 && out[0] < 720 && out[0] == out[1]);
  std::string why;
  CHECK(!ssx3->LoadSounds("ssx3/course/ARA1", "", nullptr, &why) && !why.empty());  // it has no install to read them from here
}

// --- Sounds ---

SSX_TEST(SoundsComeFromWhereTheyAre) {
  CameraView ear;
  ear.yaw = 1.5707963f;  // along y
  CHECK(std::abs(AzimuthFrom(ear, {0, 5, 0})) < 0.001f && AzimuthFrom(ear, {5, 0, 0}) > 1.57f && AzimuthFrom(ear, {-5, 0, 0}) < -1.57f);
}

SSX_TEST(Ssx3SongListIsRead) {
  const auto songs = online::ssx3::ReadSongs("# a comment\r\n[One]\r\n  TITLE = \"A Song\"\r\n PATHDATA = a.mpf\r\n MUSDATA=a.mus\r\n Pathlevel = 80\r\n CATEGORY = 1\r\n CATEGORY = 3\r\n SONGBIG = 2\r\n ADDTOFE = 1\r\n"
                                             "[Two]\nPATHDATA = b.mpf\nMUSDATA = b.mus\nADDTOFE = 0\n[Three]\nADDTOFE = 1\n");
  CHECK_EQ(songs.size(), size_t{1});
  CHECK(songs[0].title == "A Song" && songs[0].map == "a.mpf" && songs[0].pieces == "a.mus" && songs[0].secondArchive && songs[0].level > 0.79f && songs[0].level < 0.81f);
  CHECK(songs[0].kinds == std::vector<int>({1, 3}));
}

SSX_TEST(Ssx3SongsFollowTheirMap) {
  // Where it starts (node 0), a piece that goes on to itself while things don't go well (1), and the last piece (2).
  std::vector<u8> d(0xA4, 0);
  const auto put = [&](size_t at, u32 v, int bytes = 4) {
    for (int i = 0; i < bytes; ++i) d[at + static_cast<size_t>(i)] = static_cast<u8>(v >> (8 * i));
  };
  put(0, 0x50464478);
  d[4] = 4, d[0xD] = 1, d[0xF] = 1, d[0x12] = 3;
  put(0x20, 0x28 / 4, 2), put(0x22, 0x3C / 4, 2), put(0x24, 0x54 / 4, 2);
  put(0x28 + 4, 1u << 12), put(0x38, 0x00017F00);
  put(0x3C, 1), put(0x3C + 4, 2u << 12), put(0x4C, 0x00013F00), put(0x50, 0x00027F40);
  put(0x54, 2);
  put(0x64, 0x68 / 4, 2);
  put(0x68 + 14, 1, 2), put(0x78, 1), put(0x78 + 8, 4u << 8), put(0x78 + 12, 0x00FF0000);
  put(0x88, 0x8C / 4);
  put(0x94, 0), put(0x9C, 10);
  online::ssx3::SongMap map;
  std::string why;
  CHECK(map.Load(d, &why));
  const int first = map.Event(0, -1, 0);
  CHECK_EQ(first, 1);
  CHECK(map.After(first, 0) == 1 && map.After(first, 100) == 2 && map.After(2, 0) == -1 && map.Event(5, 1, 0) == -1);
  CHECK(map.Offset(1) == 0 && map.Offset(2) == 1280);
  for (size_t n = 0; n < d.size(); ++n) {
    online::ssx3::SongMap cut;
    if (cut.Load(std::vector<u8>(d.begin(), d.begin() + static_cast<std::ptrdiff_t>(n)), &why)) (void)cut.After(1, 0);
  }
  // Only decisions, round and round.
  put(0x3C, 0), put(0x50, 0x00017F40);
  CHECK(map.Load(d, &why) && map.Event(0, -1, 0) == -1);
}

// --- Pictures ---

SSX_TEST(RawShapesDecode) {
  const std::vector<u8> palette = [] {
    std::vector<u8> p;
    for (u8 i = 0; i < 16; ++i) p.insert(p.end(), {i, static_cast<u8>(i * 2), 0, 128});
    return p;
  }();
  Image image;
  const std::vector<u8> indices = {0x21, 0x43};
  CHECK(games::common::DecodeRawShape({.format = 1, .width = 4, .height = 1, .pixels = indices, .palette = palette}, image));
  CHECK(image.rgba.size() == 16 && image.rgba[0] == 1 && image.rgba[4] == 2 && image.rgba[12] == 4);
  CHECK(image.rgba.size() == 16 && image.rgba[3] == 128);  // the console's alpha, as stored
  std::string error;
  CHECK(!games::common::DecodeRawShape({.format = 1, .width = 400, .height = 400, .pixels = indices, .palette = palette}, image, &error));
  CHECK(!games::common::DecodeRawShape({.format = 99, .width = 1, .height = 1, .pixels = indices}, image, &error));
  CHECK(!error.empty());
}

// --- SSX 3's world ---

struct Blob {
  std::vector<u8> bytes;
  explicit Blob(size_t size = 0) : bytes(size) {}

  void Grow(size_t size) { if (bytes.size() < size) bytes.resize(size); }
  void U8(size_t at, u32 v) { Grow(at + 1); bytes[at] = static_cast<u8>(v); }
  void U16(size_t at, u32 v) { U8(at, v); U8(at + 1, v >> 8); }
  void U32(size_t at, u32 v) { U16(at, v); U16(at + 2, v >> 16); }
  void U32BE(size_t at, u32 v) { for (u32 i = 0; i < 4; ++i) U8(at + i, v >> (24 - 8 * i)); }
  void F32(size_t at, float v) { u32 bits; std::memcpy(&bits, &v, 4); U32(at, bits); }
  void V3(size_t at, float x, float y, float z) { F32(at, x); F32(at + 4, y); F32(at + 8, z); }
  void Add(const std::vector<u8>& more) { bytes.insert(bytes.end(), more.begin(), more.end()); }
  void Align(size_t to) { bytes.resize((bytes.size() + to - 1) / to * to); }
};

struct TestResource {
  u8 type;
  u32 id;
  std::vector<u8> data;
};

constexpr u32 kSection = 0;
constexpr u32 Id(u32 number) { return number << 8 | kSection; }

// A 2x2 picture, every pixel the same.
std::vector<u8> TestTexture(u8 r, u8 g, u8 b, u8 a) {
  Blob t(0x80);
  t.U8(0, 5);  // 32-bit
  t.U16(4, 2);
  t.U16(6, 2);
  for (int i = 0; i < 4; ++i) t.Add({r, g, b, a});
  return t.bytes;
}

// A flat patch 1000 cm a side, from x = 0.
std::vector<u8> TestPatch() {
  Blob p(0x1B0);
  p.U32(0xC, 0x80000);  // clamped one way
  p.F32(0x18, 1);
  p.F32(0x1C, 1);
  p.V3(0x40 + 11 * 16, 1000, 0, 0);  // u
  p.V3(0x40 + 14 * 16, 0, 1000, 0);  // v
  p.V3(0x40 + 15 * 16, 0, 0, 200);
  p.U16(0x8, 4);      // ice
  p.U16(0xA, 0x29);   // to ride on, to land on, with a lip
  p.U16(0x1A0, 7);
  p.U16(0x1A2, 3);
  return p.bytes;
}

// One triangle: a mesh, a material and the packets of its shape.
std::vector<u8> TestModel() {
  Blob m(0x28);
  m.U32(0x4, 1);      // meshes
  m.U32(0x8, 0x30);   // hierarchy
  m.U32(0xC, 0x80);   // materials
  m.V3(0x18, 100, 100, 100);
  m.U32(0x24, 0xC0);  // packets
  m.U32(0x30, 0xFFFFFFFF);
  m.U32(0x34, 0x40);  // the mesh
  m.U32(0x40 + 0x1C, 1);
  m.U32(0x40 + 0x20, 0x70);
  m.U32(0x70, 0x78);  // the context
  m.U32(0x78, 0);     // material 0, not blended
  m.U32(0x7C, 0);     // its chain
  m.U32(0x80, 1);
  m.U32(0x84, Id(5));
  size_t at = 0xC0;
  m.U32(at, 0x6C020000);  // the header
  m.U32(at + 4 + 24, 3);
  at += 4 + 32;
  m.U32(at, 0x66010000);  // one strip
  m.U8(at + 4, 3);
  at += 8;
  m.U32(at, 0x69030000);  // positions
  m.U16(at + 4 + 6, 32767);
  m.U16(at + 4 + 14, 32767);
  m.Grow(at + 4 + 20);
  m.Align(16);
  return m.bytes;
}

constexpr u32 kTriangleQuads = 5;

// The model standing 2000 cm along x, its three corners half lit.
std::vector<u8> TestInstance() {
  Blob i(0xA0);
  for (int k = 0; k < 4; ++k) i.F32(0x10 + static_cast<size_t>(k) * 20, 1);
  i.V3(0x40, 2000, 0, 0);
  i.U32(0x80, Id(1));
  i.F32(0x84, 1);
  i.U32(0x98, 0xA0);
  i.U32(0xA0, 0x30000000 | kTriangleQuads);
  i.U32(0xB0, 0x30000000 | 1);
  i.U32(0xB4, 0x40);
  i.Grow(0xE0);  // an end tag and some room
  i.U32(0xE0, 0x6F030000);
  for (size_t k = 0; k < 3; ++k) i.U16(0xE4 + k * 2, 0x8000 | 8 | 8 << 5 | 8 << 10);
  i.Align(16);
  return i.bytes;
}

// The first standing model can be seen, the second can't.
std::vector<u8> TestScripts() {
  Blob s(0x5C);
  s.U32(0x54, 2);  // and of the two paths only the second is a rail, a slippery one of packed snow
  s.U32(0x58, 0x58 + 0x400);
  s.U32(0x458 + 4, 5);
  s.U16(0, 0x1000);
  s.U32(0x40, 0x80);
  s.U32(0x44, 2);
  s.U32(0x48, 0x60);
  s.U32(0x4C, 2);
  s.U32(0x50, 0x68);
  s.U16(0x62, 1);
  s.U32(0x6C, 0x10);
  s.U32(0x84, 0x00210000);
  s.U32(0x94, 0x00200000);
  s.U32(0x98, 0xFFFFFFFF);
  // The first one's program, for when a rider comes near: makes it an object and slides its texture.
  s.U32(0x1C, 0xA0);
  s.U32(0xA0, 0xFFFFFFFF);
  s.U32(0xA4, 0);
  for (size_t i = 2; i < 6; ++i) s.U32(0xA0 + i * 4, 0xFFFFFFFF);  // and none for anything else
  s.U32(0x38, 1);
  s.U32(0x3C, 0xB8);
  s.U32(0xB8, 0xC0);
  const u32 code[] = {33, 38 | 4 << 8, 0, 33 | 21 << 16 | 1u << 24, 42};
  for (size_t i = 0; i < 5; ++i) s.U32(0xD0 + i * 4, code[i]);
  s.F32(0xD8, 0.5f);
  s.U32(0xC4, 16 + 5 * 4);
  s.Grow(0xE4 + 16);
  return s.bytes;
}

// Two lines, a way of 20 m whose finish is 15 m along, one checkpoint and three starts: a practice one, the second rider's
// and the first rider's.
std::vector<u8> TestPaths() {
  Blob p;
  const auto line = [&](u32 setting, float value, float x, float metres, std::vector<std::array<float, 3>> marks) {
    size_t at = p.bytes.size();
    p.U32(at, 1);
    p.U32(at + 4, setting);
    p.U32(at + 8, 4);
    if (setting == 0) p.F32(at + 12, value);
    else p.U32(at + 12, static_cast<u32>(value));
    p.U32(at += 16, 2);
    p.U32(at + 4, static_cast<u32>(marks.size()));
    p.V3(at + 8, x, 0, 0);
    p.Grow(at += 44);
    for (int i = 0; i < 2; ++i, at += 16) {
      p.V3(at, 0, -1, 0);
      p.F32(at + 12, metres * 50.0f);
    }
    for (const auto& m : marks) {
      p.U32(at, static_cast<u32>(m[0]));
      if (m[0] == 110) p.U32(at + 4, 90 << 4 | 2);  // best at 90 km/h, and to spin
      p.F32(at + 8, m[1]);
      p.F32(at + 12, m[2]);
      p.Grow(at += 16);
    }
  };
  p.U32(4, 2);
  line(101, 0, 0, 20, {});
  line(101, 1, 300, 20, {{110, 500, 800}, {16, 0, 0}});  // a jump, and something that isn't used
  p.U32(p.bytes.size(), 1);
  line(0, 1500, 300, 20, {});
  size_t at = p.bytes.size();
  p.U32(at, 1);
  at += 12;
  p.U32(at, 3);
  at += 4;
  const struct { u32 rider, kind; float x; } starts[] = {{0, 1, 100}, {1, 0, 200}, {0, 0, 300}};
  for (const auto& s : starts) {
    p.U32(at, s.rider);
    p.U32(at + 4, s.kind);
    p.V3(at + 8, s.x, 0, 0);
    p.V3(at + 20, 0, -2, 0);
    p.Grow(at += 40);
  }
  return p.bytes;
}

// DATA/WORLDS/BAM.BIG of sections, each a single chunk.
std::vector<u8> TestWorld(const std::vector<std::pair<std::string, std::vector<TestResource>>>& sections) {
  Blob index(80), stream;
  const u32 count = static_cast<u32>(sections.size());
  index.U32(8, count);
  index.U32(16, count);
  const size_t chunksAt = (80 + count * 88u + 15) / 16 * 16;
  index.Grow(chunksAt + count * 68u);
  for (u32 i = 0; i < count; ++i) {
    const auto& [name, resources] = sections[i];
    for (size_t k = 0; k < name.size(); ++k) index.U8(80 + i * 88u + k, static_cast<u8>(name[k]));
    index.U32(80 + i * 88u + 20, 1);
    index.U32(80 + i * 88u + 24, i);
    Blob chunk;
    for (const TestResource& r : resources) {
      const size_t at = chunk.bytes.size();
      chunk.U32(at, r.type | static_cast<u32>(r.data.size()) << 8);
      chunk.U32(at + 4, r.id);
      chunk.Add(r.data);
    }
    stream.Align(256);
    const size_t at = stream.bytes.size();
    index.U16(chunksAt + i * 68u, static_cast<u32>(resources.size()));
    index.U16(chunksAt + i * 68u + 5, static_cast<u32>(at / 256));
    const std::vector<u8> packed = games::common::RefPackCompress(chunk.bytes);
    stream.Add({'C', 'E', 'N', 'D'});
    stream.U32(at + 4, static_cast<u32>(packed.size() + 8));
    stream.Add(packed);
  }
  Blob big;
  const std::string names[] = {"data/worlds/bam.sdb", "data/worlds/bam.ssb"};
  const size_t header = 16 + 2 * (8 + names[0].size() + 1);
  big.Add({'B', 'I', 'G', 'F'});
  big.U32(4, static_cast<u32>(header + index.bytes.size() + stream.bytes.size()));
  big.U32BE(8, 2);
  big.U32BE(12, static_cast<u32>(header));
  size_t offset = header;
  for (int i = 0; i < 2; ++i) {
    const size_t size = (i == 0 ? index : stream).bytes.size(), at = big.bytes.size();
    big.U32BE(at, static_cast<u32>(offset));
    big.U32BE(at + 4, static_cast<u32>(size));
    big.Add({names[i].begin(), names[i].end()});
    big.U8(big.bytes.size(), 0);
    offset += size;
  }
  big.Add(index.bytes);
  big.Add(stream.bytes);
  return big.bytes;
}

// A folder of unpacked files with that world in it, gone again afterwards.
struct TestInstall {
  // Its own each time: the tests of two builds may run at once.
  std::filesystem::path dir = std::filesystem::temp_directory_path() / ("ssx_online_test_" + std::to_string(std::random_device{}()));
  explicit TestInstall(const std::vector<u8>& world) { Write("DATA/WORLDS/BAM.BIG", world); }
  void Write(const char* path, const std::vector<u8>& bytes) const {
    std::filesystem::create_directories((dir / path).parent_path());
    std::FILE* f = nullptr;
#ifdef _MSC_VER
    fopen_s(&f, (dir / path).string().c_str(), "wb");
#else
    f = std::fopen((dir / path).string().c_str(), "wb");
#endif
    CHECK(f != nullptr);
    if (!f) return;
    std::fwrite(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
  }
  ~TestInstall() {
    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
  }
};

// A straight line, 20 m along.
std::vector<u8> TestSpline() {
  Blob s(0x30 + 0x90);
  s.U32(0x20, 1);
  s.F32(0x30 + 0xC, 2000);
  s.V3(0x30 + 0x30, 2000, 0, 0);
  s.V3(0x30 + 0x40, 0, 500, 300);
  return s.bytes;
}

std::vector<std::pair<std::string, std::vector<TestResource>>> SmallWorld() {
  Blob material(0x10);
  material.U16(0, 7);
  material.U32(0xC, 0x20000);
  return {
      {"ARA1",
       {{9, 7 << 8 | 0xFF, TestTexture(10, 20, 30, 128)},
        {9, 7 << 8 | 0xFF, TestTexture(99, 99, 99, 128)},  // a repeat, which changes nothing
        {10, Id(3), TestTexture(0, 0, 0, 128)},
        {0, Id(5), material.bytes},
        {1, Id(0), TestPatch()},
        {2, Id(1), TestModel()},
        {3, Id(0), TestInstance()},
        {3, Id(1), TestInstance()},
        {14, Id(0), TestPaths()},
        {8, Id(0), TestSpline()},
        {8, Id(1), TestSpline()},
        {16, Id(0), TestScripts()}}},
      {"ARA1_B", {{9, 8 << 8 | 0xFF, TestTexture(1, 2, 3, 64)}}},
      {"BRA2", {{9, 9 << 8 | 0xFF, TestTexture(1, 2, 3, 64)}}},
      {"ASKY", {{9, 10 << 8 | 0xFF, TestTexture(4, 5, 6, 128)}}},
  };
}

SSX_TEST(Ssx3CourseLoadsFromItsWorld) {
  const TestInstall install(TestWorld(SmallWorld()));
  const auto content = online::ssx3::MakeOnlineContent(install.dir.string());
  CHECK_EQ(std::string(content->GameId()), "ssx3");
  Course course;
  std::string error;
  CHECK(content->LoadCourse("ssx3/course/ARA1", course, &error));
  CHECK_EQ(error, "");
  CHECK_EQ(course.id, "ssx3/course/ARA1");
  CHECK_EQ(course.name, "Snow Jam");

  // Its own textures, the stretch beside it's and the sky's, but not another course's.
  CHECK_EQ(course.textures.size(), 3u);
  if (course.textures.size() == 3) {
    CHECK(course.textures[0].rgba[0] == 10 && course.textures[0].rgba[3] == 255);  // opaque, and the first wins
    CHECK_EQ(course.textures[1].rgba[3], 128);
  }
  CHECK_EQ(course.lightMaps.size(), 1u);
  if (!course.lightMaps.empty()) CHECK_EQ(course.lightMaps[0].rgba[3], kLightOne);

  // What is ridden on: the same patch, in metres.
  CHECK_EQ(course.ground.size(), 1u);
  if (!course.ground.empty()) {
    const GroundPatch& ice = course.ground[0];
    CHECK(ice.kind == GroundKind::Ice && ice.landing && ice.lip && !ice.resets && !ice.boosts && !ice.halfpipe);
    CHECK(ice.c[11] == (Vec3{10, 0, 0}) && ice.c[15] == (Vec3{0, 0, 2}));
  }
  CHECK_EQ(course.paths.size(), 2u);
  CHECK_EQ(course.rails.size(), 1u);
  if (course.rails.size() == 1) CHECK(course.rails[0].path == 1 && course.rails[0].slippery && course.rails[0].kind == GroundKind::PackedSnow);
  // The patch and the one model that can be seen.
  CHECK_EQ(course.world.parts.size(), 2u);
  if (course.world.parts.size() != 2) return;
  const CourseMaterial& snow = course.materials[course.world.parts[0].material];
  CHECK(snow.texture == 0 && snow.lightMap == 0 && snow.clampU && !snow.clampV && snow.blend == CourseBlend::Opaque);
  const Vec3 middle = course.world.parts[0].centre;
  CHECK(Near(middle.x, 5) && Near(middle.y, 5) && Near(middle.z, 2));  // metres

  const CoursePart& model = course.world.parts[1];
  const CourseMaterial& cutout = course.materials[model.material];
  CHECK(cutout.blend == CourseBlend::Cutout && cutout.texture == 0 && cutout.lightMap == -1 && cutout.alphaCutoff > 0.5f);
  CHECK_EQ(model.indexCount, 3u);
  CHECK(Near(cutout.scroll.speed.x, 30) && Near(cutout.scroll.speed.y, 1));  // textures per second, from a tick's worth
  const CourseVertex& corner = course.world.vertices[course.world.indices[model.firstIndex + 1]];
  CHECK(Near(corner.position.x, 21) && Near(corner.position.y, 0));
  CHECK(corner.colour[0] == 64 && corner.colour[3] == kLightOne);

  CHECK(Near(course.start.x, 3) && Near(course.startDirection.y, -1));
  const CourseRoute& route = course.route;
  CHECK(route.lines.size() == 2 && route.ways.size() == 1);
  if (route.lines.size() == 2 && route.ways.size() == 1) {
    CHECK(Near(route.ways[0].left, 15) && Near(LengthOf(route.ways[0]), 20) && route.ways[0].points.size() == 3);
    CHECK(!route.lines[0].resets && route.lines[1].resets && route.lines[1].marks.size() == 1);
    const RouteMark& jump = route.lines[1].marks[0];
    CHECK(Near(jump.speed, 25) && jump.spins && !jump.flips && !jump.ontoRail);
    CHECK(course.starts.size() == 2 && Near(course.starts[0].place.x, 3) && Near(course.starts[1].place.x, 2));
    CHECK(Near(route.lines[1].points[2].x, 3) && Near(route.lines[1].points[2].y, -20));
    // Beside the first line, but put back on the one that allows it, past the jump.
    Vec3 place, heading;
    CHECK(FindResetPlace(route, {0, -6, 0}, place, heading));
    CHECK(Near(place.x, 3) && Near(place.y, -8) && Near(heading.y, -1));
  }
  CHECK(ValidCourse(course, &error));
}

// A slope of 30 m squares that falls along x, `across` and `along` of them, with its near corner at the origin.
std::vector<GroundPatch> Slope(int along, int across, float fall) {
  std::vector<GroundPatch> patches;
  for (int i = 0; i < along; ++i) {
    for (int j = 0; j < across; ++j) {
      GroundPatch p{.landing = true};
      p.c[11] = {30, 0, -30 * fall};  // v
      p.c[14] = {0, 30, 0};           // u
      p.c[15] = {30.0f * static_cast<float>(i), 30.0f * static_cast<float>(j), -30.0f * static_cast<float>(i) * fall};
      patches.push_back(p);
    }
  }
  return patches;
}

// While word of somebody is late, the guess of where they have got to follows the snow and stops at what is solid.
SSX_TEST(LateRidersAreGuessedAlongTheGround) {
  std::vector<GroundPatch> patches = Slope(4, 3, -0.25f);  // rises a quarter of a metre a metre along x
  GroundPatch wall;
  wall.c[11] = {0, 0, 200};
  wall.c[14] = {0, 90, 0};
  wall.c[15] = {80, 0, -100};
  patches.push_back(wall);  // across the way at x = 80
  const Ground ground(patches);
  const auto guess = [&](float x, const Ground* on) {
    RemoteRider r;
    RiderState s;
    s.board.offset = {x, 45, x * 0.25f};
    s.velocity = {20, 0, 0};  // along, not up: the snow has to take them up
    r.Add(0.0, 0.0, s);
    (void)r.At(0.0, on);
    return r.At(0.5, on)->board.offset;  // half a second without word
  };
  const Vec3 straight = guess(20, nullptr), along = guess(20, &ground);
  CHECK(straight.x > 25.0f && std::abs(straight.z - 5.0f) < 0.01f);
  CHECK(std::abs(along.x - straight.x) < 0.01f && std::abs(along.z - along.x * 0.25f) < 0.1f);
  const Vec3 walled = guess(77, &ground);
  CHECK(walled.x < 80.0f && walled.x > 77.0f);
  CHECK(guess(77, nullptr).x > 80.0f);

  // Where the snow falls away faster than they could fall, they fly on: they aren't pulled down it, to jump back up once word
  // comes that they were in the air.
  const Ground steep(Slope(4, 3, 1.0f));
  RemoteRider r;
  RiderState s;
  s.board.offset = {20, 45, -20};
  s.velocity = {20, 0, -1};
  r.Add(0.0, 0.0, s);
  (void)r.At(0.0, &steep);
  const Vec3 flying = r.At(0.15, &steep)->board.offset;  // 3 m on, where the snow is 3 m lower
  CHECK(flying.x > 22.0f && flying.z > -20.3f - 0.5f * 9.81f * 0.15f * 0.15f - 0.05f && flying.z < -20.0f);
}

SSX_TEST(GroundIsMetWhereItIs) {
  std::vector<GroundPatch> patches = Slope(3, 2, 0.5f);
  patches[0].c[7] = {0, 0, 4};  // v squared: this one is curved
  const Ground ground(patches);
  GroundHit hit;
  CHECK(ground.Nearest({45, 10, 50}, {45, 10, -100}, 0.0f, hit));
  CHECK(hit.patch == 2 && Near(hit.place.z, -22.5f) && Near(hit.along, 72.5f / 150.0f));
  CHECK(Near(hit.normal.x, 0.4472f) && Near(hit.normal.z, 0.8944f));
  // The true curve, not the grid that finds it.
  CHECK(ground.Nearest({16, 5, 50}, {16, 5, -100}, 0.0f, hit));
  const float v = 16.0f / 30.0f;
  CHECK(hit.patch == 0 && Near(hit.place.z, -15.0f * v + 4.0f * v * v, 0.0005f));
  // Along the whole of it, through one patch only; beside it; and above it.
  std::vector<GroundHit> hits;
  ground.Hits({-5, 40, -10}, {80, 40, -10}, hits);
  CHECK(hits.size() == 1 && hits[0].patch == 1 && Near(hits[0].place.x, 20.0f));
  CHECK(!ground.Nearest({10, -1, 50}, {10, -1, -50}, 0.0f, hit));
  CHECK(!ground.Nearest({10, 10, 50}, {10, 10, 20}, 0.0f, hit));
}

// A box of triangles around the origin, facing out.
SolidShape TriangleBox(Vec3 half) {
  SolidShape s{.low = half * -1.0f, .high = half};
  for (u32 i = 0; i < 8; ++i) s.points.push_back({(i & 1) != 0 ? half.x : -half.x, (i & 2) != 0 ? half.y : -half.y, (i & 4) != 0 ? half.z : -half.z});
  s.faces = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
  return s;
}

// Where riders stand who are put beside or behind a place on it, and what a game's own tests of bodies go by.
SSX_TEST(GroundSaysWhatIsNearAndWhereToStand) {
  std::vector<GroundPatch> patches = Slope(3, 2, 0.5f);  // half a metre down for each along x
  const std::vector<SolidShape> shapes{TriangleBox({1, 1, 1})};
  Placement at;
  at.offset = {45, 10, 0};
  const Ground ground(patches, shapes, {{{.shape = 0, .place = at, .size = 3.0f}, {.shape = 0, .place = at, .ridden = true}}});
  Vec3 stands = ground.Onto({40, 10, -18.0f}, 5.0f);
  CHECK(Near(stands.x, 40) && Near(stands.y, 10) && Near(stands.z, -20));
  stands = ground.Onto({40, 10, -23.0f}, 5.0f);  // from below, too
  CHECK(Near(stands.z, -20));
  CHECK(Near(ground.Onto({40, 10, -30}, 5.0f).z, -30) && Near(ground.Onto({-40, 10, 7}, 5.0f).z, 7));  // too far, and none
  std::vector<u32> found;
  ground.PatchesNear({44, 9, -100}, {46, 11, 100}, found);
  CHECK(found.size() == 1 && found[0] == 2);
  const auto points = ground.PatchPoints(2);
  CHECK(points.size() == 100 && std::ranges::all_of(points, [](Vec3 p) { return Near(p.z, p.x * -0.5f); }));
  found.clear();
  ground.PatchesNear({-20, 0, -100}, {-10, 10, 100}, found);
  CHECK(found.empty());
  ground.SolidsNear({47.5f, 9, -1}, {48.5f, 11, 1}, false, found);  // three times its size
  CHECK(found.size() == 1 && ground.Solid(static_cast<i32>(found[0])).size == 3.0f && ground.Shape(found[0]).faces.size() == 12 && Near(ground.PlaceNow(found[0]).offset.x, 45));
  found.clear();
  ground.SolidsNear({47.5f, 9, -1}, {48.5f, 11, 1}, true, found);
  CHECK(found.empty());
  ground.SolidsNear({45, 9, -1}, {46, 11, 1}, true, found);
  CHECK(found.size() == 1 && ground.Solid(static_cast<i32>(found[0])).ridden);
}

SSX_TEST(SolidThingsAreMet) {
  SolidShape box{.low = {-1, -1, -1}, .high = {1, 1, 1}}, ball{.balls = {{{0, 0, 0}, 1.0f}}, .low = {-1, -1, -1}, .high = {1, 1, 1}};
  const std::vector<SolidShape> shapes{TriangleBox({1, 1, 1}), box, ball};
  const Placement turned{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}, {}};
  const auto at = [&](Vec3 place) { Placement p = turned; p.offset = place; return p; };
  std::vector<CourseMotion> motions{{.keyed = true, .to = 10.0f}};
  motions[0].curves[0].pieces = {{.c = {0, 0, 2, 0}, .start = 0, .end = 10}};  // 2 m/s along x
  const std::vector<CourseSolid> solids{
      {.shape = 0, .place = at({10, 0, 0}), .size = 2.0f, .bounce = 0.25f},
      {.shape = 1, .place = at({20, 0, 0})},
      {.shape = 2, .place = at({30, 0, 0})},
      {.shape = 0, .place = at({100, 0, 0}), .motion = 0, .ridden = true, .kind = GroundKind::Wood},
  };
  Ground ground({}, shapes, solids, motions);
  CHECK(ground.Count() == 1 && ground.Moving() == 1);
  const auto touches = [&](Vec3 place, bool floor = false) {
    const Ball part{place, 0.25f};
    std::vector<Touch> found;
    if (floor) ground.TouchesGround({{place, 0.5f}, {&part, 1}}, {0, 0, 1}, found);
    else ground.TouchesThings({{place, 0.5f}, {&part, 1}}, found);
    return found;
  };
  // Twice its size, so its side is at 8; both of that side's triangles are met.
  auto t = touches({7.9f, 0, 0});
  CHECK(t.size() == 2 && Near(t[0].normal.x, -1) && Near(t[0].depth, 0.15f) && Near(t[0].place.x, 8) && Near(t[0].bounce, 0.25f));
  CHECK(touches({7.7f, 0, 0}).empty() && touches({10, 0, 5}).empty());
  t = touches({18.9f, 0.5f, 0});
  CHECK(t.size() == 1 && Near(t[0].normal.x, -1) && Near(t[0].place.x, 19));
  t = touches({30, 0, 1.2f});
  CHECK(t.size() == 1 && Near(t[0].normal.z, 1) && Near(t[0].depth, 0.05f));

  // The one that moves is ground: to be ridden on, where it is at the time.
  GroundHit hit;
  CHECK(ground.Nearest({100, 0.2f, 5}, {100, 0.2f, 0}, 0, hit) && Near(hit.place.z, 1) && Near(hit.normal.z, 1) && Near(hit.velocity.x, 2));
  CHECK(ground.Patch(hit.patch).kind == GroundKind::Wood);
  ground.MoveTo(5, 1.0 / 60.0);
  CHECK(!ground.Nearest({100, 0.2f, 5}, {100, 0.2f, 0}, 0, hit) && ground.Nearest({110, 0.2f, 5}, {110, 0.2f, 0}, 0, hit));
  t = touches({108.9f, 0.1f, 0.2f}, true);
  CHECK(!t.empty() && Near(t[0].normal.x, -1) && Near(t[0].velocity.x, 2));
  CHECK(touches({110, 0, 1.1f}, true).empty());  // its top is to ride on, not to bump into
}

// One that goes by itself until the course's game says where it is.
SSX_TEST(MovingThingsCanBePutToo) {
  const std::vector<SolidShape> shapes{TriangleBox({1, 1, 1})};
  std::vector<CourseMotion> motions{{.keyed = true, .to = 10.0f}};
  motions[0].curves[0].pieces = {{.c = {0, 0, 2, 0}, .start = 0, .end = 10}};
  Placement at;
  at.offset = {100, 0, 0};
  Ground ground({}, shapes, {{{.shape = 0, .place = at, .motion = 0, .ridden = true, .kind = GroundKind::Wood, .loose = true}}}, motions);
  const auto under = [&](float x) {
    GroundHit hit;
    return ground.Nearest({x, 0.2f, 5}, {x, 0.2f, 0}, 0, hit) ? std::optional(hit) : std::nullopt;
  };
  ground.MoveTo(1, 1.0 / 60.0);
  CHECK(under(102) && Near(under(102)->velocity.x, 2));
  at.offset = {50, 0, 0};
  ground.Put(0, true, at);
  ground.MoveTo(2, 1.0 / 60.0);
  CHECK(!under(104) && under(50) && Near(under(50)->velocity.x, 0));
  at.offset = {50.1f, 0, 0};
  ground.Put(0, true, at);
  CHECK(under(50) && std::abs(under(50)->velocity.x - 6) < 0.01f);  // whoever is on it is taken along
  const Ball part{{48.9f, 0, 0}, 0.25f};
  std::vector<Touch> touches;
  ground.TouchesGround({{part.centre, 0.5f}, {&part, 1}}, {0, 0, 1}, touches);
  CHECK(touches.size() == 2);  // the two triangles of its side, once
  ground.Put(0, false, at);
  CHECK(!under(50));
}

// What SSX 3's players do, on the controller as that game has it.
struct Hold {
  float x = 0.0f, y = 0.0f;
  bool jump = false, boost = false;
  float trickX = 0.0f, trickY = 0.0f;
  RidePhase phase = RidePhase::Riding;
  operator RideInput() const {
    RideInput in{.left = {x, y}, .phase = phase};
    if (jump) in.Press(PadButton::South);
    if (boost) in.Press(PadButton::West);
    if (trickX != 0.0f) in.Press(trickX < 0.0f ? PadButton::Left : PadButton::Right);
    if (trickY != 0.0f) in.Press(trickY < 0.0f ? PadButton::Down : PadButton::Up);
    return in;
  }
};
// By value: the state it is from may be gone by the time it is looked at.
online::ssx3::RideShow Show(const RiderState& s) { return static_cast<const online::ssx3::RideShow&>(*s.details); }

SSX_TEST(Ssx3RidersHitThings) {
  const std::vector<GroundPatch> slope = Slope(40, 11, 0.3f);
  const auto style = online::ssx3::MakeOnlineStyle();
  const auto ride = [&](const CourseSolid& thing, int steps, auto&& see) {
    const std::vector<SolidShape> shapes{TriangleBox({1, 20, 8})};
    const Ground ground(slope, shapes, {&thing, 1});
    auto rider = style->NewRider(ground, kNoRoute, nullptr, {5, 165, 0}, {1, 0, 0});
    for (int i = 0; i < steps; ++i) {
      rider->Step(Hold{.y = 1.0f});
      see(rider->State());
    }
  };
  // Straight into a wall: down, not through it, and up again.
  float furthest = 0.0f;
  bool down = false, up = false;
  ride({.place = {.offset = {100, 165, -30}}}, 1000, [&](const RiderState& s) {
    if (std::abs(s.board.offset.y - 165.0f) < 19.0f) furthest = std::max(furthest, s.board.offset.x);
    down |= Show(s).down > 0.9f;
    up |= down && Show(s).down == 0.0f;
  });
  CHECK(furthest > 95.0f && furthest < 100.0f && down && up);
  // Along one at a narrow angle: off it and on.
  const float a = 0.08f;
  const Placement beside{{std::sin(a), -std::cos(a), 0}, {std::cos(a), std::sin(a), 0}, {0, 0, 1}, {100, 168, -30}};
  down = false;
  ride({.place = beside}, 700, [&](const RiderState& s) {
    furthest = std::max(furthest, s.board.offset.x);
    down |= Show(s).down > 0.0f;
  });
  CHECK(furthest > 150.0f && !down);
}

SSX_TEST(Ssx3RidersRide) {
  const Ground ground(Slope(40, 11, 0.3f));
  const auto style = online::ssx3::MakeOnlineStyle();
  const auto ride = [&](int steps, auto&& input) {
    auto rider = style->NewRider(ground, kNoRoute, nullptr, {5, 165, 0}, {1, 0, 0});
    for (int i = 0; i < steps; ++i) rider->Step(input(i));
    return rider;
  };
  const auto straight = ride(300, [](int) { return Hold{}; })->State();
  CHECK(straight.board.offset.x > 60.0f && Near(straight.board.offset.y, 165.0f, 0.5f));
  CHECK(Near(straight.board.offset.z, -0.3f * straight.board.offset.x, 0.1f) && !straight.inAir);
  CHECK(Length(straight.velocity) > 10.0f && Length(straight.velocity) < 28.0f);  // 36 to 100 km/h

  // Right is right, crouching is faster than standing, braking slower, boosting fastest.
  const auto right = ride(200, [](int i) { return Hold{.x = i > 60 ? 0.6f : 0.0f}; })->State();
  CHECK(right.board.offset.y < 160.0f && right.board.y.y < -0.1f && right.board.x.z < -0.1f);
  const auto speed = [&](Hold input) { return Length(ride(240, [&](int) { return input; })->State().velocity); };
  CHECK(speed({.y = -1.0f}) < speed({}) && speed({}) < speed({.y = 1.0f}));
  // Boost has to be earned: none at first, some for landing a jump with a spin.
  CHECK(speed({.y = 1.0f}) == speed({.y = 1.0f, .boost = true}));
  const auto spun = [&](float spin, bool boost) {
    return ride(520, [&](int i) { return Hold{.y = i > 300 ? 1.0f : 0.0f, .jump = i >= 60 && i < 130, .boost = boost && i > 300, .trickX = i < 160 ? spin : 0.0f}; })->State();
  };
  CHECK(Show(spun(0, false)).boost == 0.0f && Show(spun(1, false)).boost > 0.03f && Near(Show(spun(-1, false)).boost, Show(spun(1, false)).boost, 1e-3f));
  CHECK(Length(spun(1, true).velocity) > Length(spun(1, false).velocity) && Show(spun(1, true)).boost < Show(spun(1, false)).boost);
  CHECK(!spun(1, false).inAir && Show(spun(1, false)).down == 0.0f);
  // Half a turn comes down backwards: they ride on the other way round, having changed over once and for all.
  for (const float turned : {-1.0f, 1.0f}) {
    auto half = style->NewRider(ground, kNoRoute, nullptr, {5, 165, 0}, {1, 0, 0});
    int changes = 0;
    bool was = false;
    for (int i = 0; i < 700; ++i) {
      half->Step(Hold{.jump = i >= 60 && i < 130, .trickX = i >= 120 && i < 135 ? turned : 0.0f});
      const bool now = Show(half->State()).backwards;
      changes += now != was;
      was = now;
    }
    CHECK(changes == 1 && was && !half->State().inAir && half->State().board.y.x > 0.9f);
  }
  // A flip that has no time to come round ends on the head.
  bool fell = false;
  auto flips = style->NewRider(ground, kNoRoute, nullptr, {5, 165, 0}, {1, 0, 0});
  for (int i = 0; i < 400; ++i) {
    flips->Step(Hold{.jump = i >= 60 && i < 100, .trickY = i > 130 ? 1.0f : 0.0f});
    fell |= Show(flips->State()).down > 0.0f;
  }
  CHECK(fell);

  // A jump goes up when the button is let go, and comes down again.
  const auto jump = [](int i) { return Hold{.jump = i >= 100 && i < 150}; };
  CHECK(!ride(150, jump)->State().inAir);
  const auto up = ride(170, jump)->State();
  CHECK(up.inAir && up.board.offset.z > -0.3f * up.board.offset.x + 0.5f);
  CHECK(!ride(300, jump)->State().inAir);
  // The same again is the same ride.
  CHECK(ride(300, jump)->State().board.offset == ride(300, jump)->State().board.offset);

  // Off the side of the world, and then back on it.
  const auto off = [](int i) { return Hold{.x = i < 400 ? 1.0f : 0.0f, .boost = true}; };
  bool faded = false, back = false;
  auto rider = style->NewRider(ground, kNoRoute, nullptr, {5, 8, 0}, {0, -1, 0});
  for (int i = 0; i < 1200; ++i) {
    rider->Step(off(i));
    faded |= rider->State().fade > 0.9f;
    back |= faded && rider->State().fade == 0.0f && rider->State().board.offset.z > -400.0f;
  }
  CHECK(faded && back);
  // A rail over the slope, along it: a jump that comes down on it slides to its end and falls off.
  CoursePath path;
  path.pieces.push_back({.c = {Vec3{}, {}, {50, 0, -15}, {50, 165, -14.4f}}, .length = 52.2f});
  path.length = 52.2f;
  const CourseRail rail{.path = 0, .kind = GroundKind::Wood};
  const Ground railed(Slope(40, 11, 0.3f), {}, {}, {}, {&path, 1}, {&rail, 1});
  RailHit found;
  CHECK(railed.NearestRail({70, 166, -20}, 3, found) && Near(found.place.x, 70, 0.3f) && Near(found.direction.x, 0.958f, 0.01f) && found.rail == 0);
  CHECK(!railed.NearestRail({70, 180, -19}, 3, found) && !ground.NearestRail({70, 166, -19}, 3, found));
  for (const float turned : {0.0f, 1.0f}) {
    auto slider = style->NewRider(railed, kNoRoute, nullptr, {5, 165, 0}, {1, 0, 0});
    int steps = 0;
    float from = 0.0f, to = 0.0f;
    for (int i = 0; i < 900; ++i) {
      slider->Step(Hold{.jump = i >= 80 && i < 165, .trickX = steps > 40 ? turned : 0.0f});
      if (!slider->State().onRail) continue;
      const Vec3 at = slider->State().board.offset;
      if (steps++ == 0) from = at.x;
      to = at.x;
      if (steps > 20) CHECK(Near(at.y, 165, 0.3f) && Near(at.z, 0.6f - 0.3f * at.x, 0.3f));
    }
    CHECK(steps > 60 && to - from > 15.0f && to < 103.0f);
    CHECK(!slider->State().onRail && Show(slider->State()).boost > 0.0f);
  }
  // Nothing to ride on is no reason to crash.
  const Ground none;
  // Held at the gate until it opens, off sooner for leaning forward, and stopped past the finish.
  float pushed[2] = {};
  for (int leans = 0; leans < 2; ++leans) {
    auto racer = style->NewRider(ground, kNoRoute, nullptr, {5, 165, 0}, {1, 0, 0});
    const Vec3 at = racer->State().board.offset;
    for (int i = 0; i < 60; ++i) racer->Step(Hold{.y = leans ? 1.0f : 0.0f, .phase = RidePhase::Waiting});
    CHECK(Near(Length(racer->State().board.offset - at), 0, 0.01f));
    for (int i = 0; i < 30; ++i) racer->Step(Hold{});
    pushed[leans] = Length(racer->State().board.offset - at);
    for (int i = 0; i < 600; ++i) racer->Step(Hold{.x = 1, .boost = true, .phase = RidePhase::Finished});
    CHECK(Length(racer->State().velocity) < 0.1f);
  }
  CHECK(pushed[0] > 0.5f && pushed[1] > pushed[0] + 1.0f);

  auto lost = style->NewRider(none, kNoRoute, nullptr, {}, {});
  for (int i = 0; i < 300; ++i) lost->Step(Hold{.x = NAN, .y = 1.0f, .jump = i % 7 == 0});
}

// What a slope is made of from the third row of pieces on, and what it asks for, is what a rider gets there.
SSX_TEST(Ssx3GroundDoesWhatItIsFor) {
  const auto style = online::ssx3::MakeOnlineStyle();
  struct Came {
    bool putBack = false, down = false;
    float speed = 0.0f;
  };
  const auto ride = [&](auto change, const CourseRoute& route = kNoRoute, float fall = 0.3f) {
    std::vector<GroundPatch> patches = Slope(40, 11, fall);
    for (size_t i = 2 * 11; i < patches.size(); ++i) change(patches[i]);
    const Ground ground(patches);
    auto rider = style->NewRider(ground, route, nullptr, {50, 165, -50 * fall}, {1, 0, 0});
    Came came;
    for (int i = 0; i < 500; ++i) {
      rider->Step(Hold{});
      const RiderState s = rider->State();
      came.putBack |= s.fade > 0.0f;
      came.down |= Show(s).down > 0.0f;
      came.speed = Length(s.velocity);
    }
    return came;
  };
  const Came plain = ride([](GroundPatch&) {});
  CHECK(!plain.putBack && !plain.down);
  for (int kind = 0; kind < static_cast<int>(GroundKind::Count); ++kind) {
    const Came over = ride([&](GroundPatch& p) { p.kind = static_cast<GroundKind>(kind); });
    const bool hazard = kind == static_cast<int>(GroundKind::Hazard);
    CHECK(over.down == hazard);
    CHECK(!over.putBack || hazard);
    const Came back = ride([&](GroundPatch& p) { p.kind = static_cast<GroundKind>(kind), p.resets = true; });
    CHECK(back.putBack || (hazard && back.down));
  }
  // Riders are pushed along as far as they face down the course; on these, whichever way they face.
  RouteLine back;
  back.points = {{1200, 165, -48}, {0, 165, 0}};
  MeasureLine(back);
  back.left = LengthOf(back);
  const CourseRoute up{.ways = {back}, .lines = {back}};
  const Came turned = ride([](GroundPatch&) {}, up, 0.04f), boosted = ride([](GroundPatch& p) { p.boosts = true; }, up, 0.04f);
  CHECK(!turned.putBack && !boosted.putBack);
  CHECK(boosted.speed > turned.speed + 2.0f);
  CHECK(ride([](GroundPatch& p) { p.kind = GroundKind::OffTrack; }).speed < plain.speed * 0.8f);
}

// Riders in the air turn to the slope they come down on where the course has it so, whichever game's course it is.
SSX_TEST(Ssx3RidersTurnToMeetTheLanding) {
  const auto style = online::ssx3::MakeOnlineStyle();
  const auto offBy = [&](bool landing) {
    std::vector<GroundPatch> patches = Slope(40, 11, 0.3f);
    for (size_t i = 2 * 11; i < patches.size(); ++i) {  // from x = 60 on: 6 m lower, and far steeper
      GroundPatch& p = patches[i];
      p.landing = landing;
      p.c[11].z = -30.0f;
      p.c[15].z = -24.0f - (p.c[15].x - 60.0f);
    }
    const Ground ground(patches);
    auto rider = style->NewRider(ground, kNoRoute, nullptr, {5, 165, -1.5f}, {1, 0, 0});
    const Vec3 slope = Vec3{1, 0, 1} * std::sqrt(0.5f);
    float off = -1.0f;
    int air = 0;
    for (int i = 0; i < 900; ++i) {
      rider->Step(Hold{});
      const RiderState s = rider->State();
      if (!s.inAir && air > 30) return off;
      air = s.inAir ? air + 1 : 0;
      off = std::acos(std::clamp(Dot(s.board.z, slope), -1.0f, 1.0f)) * 57.2958f;
    }
    return -1.0f;
  };
  const float turned = offBy(true), kept = offBy(false);
  CHECK(turned >= 0.0f && turned < 12.0f);
  CHECK(kept > turned + 10.0f);

  // Things to ride on say it too.
  const std::vector<SolidShape> shapes{TriangleBox({1, 1, 1})};
  const std::vector<CourseSolid> solids{{.shape = 0, .ridden = true, .landing = true}, {.shape = 0, .place = {.offset = {9, 0, 0}}, .ridden = true}};
  const Ground things({}, shapes, solids);
  CHECK(things.Count() == 2 && things.Patch(0).landing && !things.Patch(1).landing);
}

SSX_TEST(Ssx3RidersMeet) {
  const Ground ground(Slope(40, 11, 0.3f));
  const auto style = online::ssx3::MakeOnlineStyle();
  const auto pair = [&](MovedBy other, float beside, const CourseRoute& route = kNoRoute) {
    const RiderSetup both[] = {{nullptr, {5, 165, 0}, {1, 0, 0}}, {nullptr, {5, 165 + beside, 0}, {1, 0, 0}, other}};
    return style->NewRiders(ground, route, "ssx3/course/ARA1", both, {});
  };
  const RideInput none[2];
  // Two in the same place push each other apart; two who are far enough from each other ride as if alone.
  for (const float beside : {0.2f, 10.0f}) {
    auto two = pair(MovedBy::Player, beside);
    for (int i = 0; i < 60; ++i) two->Step(none);
    const float apart = two->State(1).board.offset.y - two->State(0).board.offset.y;
    CHECK(beside < 1.0f ? apart > 0.4f : Near(apart, beside, 0.01f));
  }

  // Who is moved elsewhere is only as solid as they are known to be there, and stays where that says.
  for (const bool known : {true, false}) {
    auto two = pair(MovedBy::Elsewhere, 10.0f);
    RiderState there;
    for (int i = 0; i < 60; ++i) {
      there.board = two->State(0).board;
      there.board.offset.y += 0.2f;
      there.velocity = two->State(0).velocity;
      two->Place(1, known ? &there : nullptr);
      two->Step(none);
    }
    CHECK(known ? two->State(0).board.offset.y < 164.8f : Near(two->State(0).board.offset.y, 165.0f, 0.01f));
  }

  // A blow from there is felt, unless it can't have been: from nobody near, or damaged.
  const auto hit = [&](bool near, float strength, size_t bytes) {
    auto two = pair(MovedBy::Elsewhere, 10.0f);
    for (int i = 0; i < 120; ++i) {
      RiderState there;
      there.board = two->State(0).board;
      there.board.offset.y += near ? -1.4f : -30.0f;
      there.velocity = two->State(0).velocity;
      two->Place(1, &there);
      if (i == 60) {
        std::vector<u8> what;
        for (const float v : {strength, 0.0f, 1.0f, 0.0f}) {
          for (int b = 0; b < 4; ++b) what.push_back(static_cast<u8>(std::bit_cast<u32>(v) >> (8 * b)));
        }
        what.resize(bytes);
        two->Receive({1, 0, what});
        two->Receive({7, 9, what});
      }
      two->Step(none);
    }
    return two->State(0).board.offset.y - 165.0f;
  };
  CHECK(std::abs(hit(true, 400.0f, 16)) > 0.5f);
  CHECK(std::abs(hit(false, 400.0f, 16)) < 0.01f && std::abs(hit(true, NAN, 16)) < 0.01f && std::abs(hit(true, 400.0f, 7)) < 0.01f);

  // A computer rider waits for the start, finds its own way down, the same each time, and needs no controller.
  CourseRoute route;
  RouteLine& line = route.lines.emplace_back();
  for (int i = 0; i <= 10; ++i) {
    const float x = 5.0f + static_cast<float>(i) * 35.0f;
    line.points.push_back({x, 165, -0.3f * x}), line.along.push_back(static_cast<float>(i) * 35.0f * std::sqrt(1.09f));
  }
  route.ways.push_back(line);
  route.ways[0].left = line.along.back();
  float ends[2] = {};
  for (float& end : ends) {
    auto two = pair(MovedBy::Computer, 3.0f, route);
    RideInput wait[2];
    for (RideInput& in : wait) in.phase = RidePhase::Waiting;
    for (int i = 0; i < 180; ++i) {
      for (RideInput& in : wait) in.waits = static_cast<float>(180 - i) / 60.0f;
      two->Step(wait);
    }
    CHECK(Length(two->State(1).board.offset - Vec3{5, 168, 0}) < 2.5f);
    for (int i = 0; i < 400; ++i) two->Step(none);
    end = two->State(1).board.offset.x;
    CHECK(end > 50.0f && std::abs(two->State(1).board.offset.y - 165.0f) < 10.0f);
  }
  CHECK(ends[0] == ends[1]);
}

// A font of 2 x 2 letters, from the space to the Z.
std::vector<u8> TestFont() {
  constexpr u32 kFirst = 32, kLetters = 59, kTable = 0x20, kShape = kTable + kLetters * 12;
  Blob f(kShape + 16 + 16 * 16 / 2);
  f.U16(0xA, kLetters);
  f.U32(0x14, kTable);
  f.U32(0x1C, kShape);
  for (u32 i = 0; i < kLetters; ++i) {
    f.U16(kTable + i * 12, kFirst + i);
    f.U8(kTable + i * 12 + 2, 2);
    f.U8(kTable + i * 12 + 3, 10);
    f.U8(kTable + i * 12 + 8, 3);
  }
  f.U16(kShape + 4, 16);
  f.U16(kShape + 6, 16);
  return f.bytes;
}

// A program with nothing in it but tables, each at its place in memory.
std::vector<u8> TestElf(const std::vector<std::pair<u32, std::vector<u8>>>& tables) {
  Blob elf(0x40 + 32 * tables.size());
  elf.U32(0, 0x464C457F);
  elf.U32(28, 0x40);
  elf.U16(42, 32);
  elf.U16(44, static_cast<u32>(tables.size()));
  for (size_t i = 0; i < tables.size(); ++i) {
    const size_t head = 0x40 + i * 32;
    elf.U32(head + 4, static_cast<u32>(elf.bytes.size()));
    elf.U32(head + 8, tables[i].first);
    elf.U32(head + 16, static_cast<u32>(tables[i].second.size()));
    elf.Add(tables[i].second);
  }
  return elf.bytes;
}
// What the game's program is read for: which of the 472 animations each thing a rider does may use. Here each has its own,
// which gives riding straight on the one above.
std::vector<u8> TestProgram() {
  Blob table;
  for (u32 i = 0; i < 472; ++i) table.U32(i * 4, std::min(i, 436u));
  return TestElf({{0x489D60, table.bytes}});
}

// Where things go on the race display: each element in a place of its own, and the few a test looks for.
std::vector<u8> TestPlaces() {
  struct Place {
    int x, y, w, h;
    float scale;
    int sideX, sideY, layer;
  };
  const auto put = [](Blob& b, size_t at, const Place& p, float shade) {
    b.U16(at, static_cast<u32>(p.x)), b.U16(at + 2, static_cast<u32>(p.y)), b.U16(at + 4, static_cast<u32>(p.w)), b.U16(at + 6, static_cast<u32>(p.h));
    for (const size_t k : {8, 12}) b.F32(at + k, p.scale);
    for (const size_t k : {16, 20, 24, 28}) b.F32(at + k, shade);
    b.U8(at + 32, static_cast<u8>(p.sideX)), b.U8(at + 33, static_cast<u8>(p.sideY)), b.U8(at + 34, static_cast<u8>(p.layer));
    b.Grow(at + 36);
  };
  Blob places, ranks, events;
  for (int i = 0; i < 80; ++i) {
    Place p{300 + i % 3, 100 + i, 30, 20, 1.0f, 0, 0, 10};
    if (i >= 4 && i <= 7) p = {580, 400, i == 4 || i == 6 ? 50 : 8, 240, 1.0f, 0, 1, i == 6 ? 14 : 12};
    if (i >= 8 && i <= 11) p = {320, 120, 50, 50, 1.0f, 0, -1, 15};
    if (i == 17) p = {620, 20, -1, -1, 1.0f, 1, -1, 19};
    if (i == 60) p = {20, 460, -1, -1, 0.8f, -1, 1, 20};
    put(places, static_cast<size_t>(i) * 36, p, 1.0f);
  }
  for (int i = 0; i < 9; ++i) put(ranks, static_cast<size_t>(i) * 36, {0, 0, 26, 42, 1.0f, 0, -1, 10}, 1.0f);
  for (size_t i = 0; i < 14; ++i) events.U32(i * 4, 0x1530C047);
  return TestElf({{0x4768B0, places.bytes}, {0x477F30, ranks.bytes}, {0x478078, events.bytes}});
}

// One sheet of 4 x 4 in 32 bits, and where on it the pieces of the race display are: all of them in the same place.
std::vector<u8> TestSheet() {
  Blob s(0x30 + 16 + 64);
  const std::string_view magic = "SHPS", directory = "G355", name = "ov01";
  for (size_t i = 0; i < 4; ++i) s.U8(i, static_cast<u8>(magic[i])), s.U8(12 + i, static_cast<u8>(directory[i])), s.U8(16 + i, static_cast<u8>(name[i]));
  s.U32(4, static_cast<u32>(s.bytes.size()));
  s.U32(8, 1);
  s.U32(20, 0x30);
  s.U8(0x30, 5);
  s.U16(0x34, 4);
  s.U16(0x36, 4);
  for (size_t i = 0; i < 64; ++i) s.U8(0x40 + i, 128);
  return s.bytes;
}
std::vector<u8> TestLayout(size_t leaveOut) {
  const char* const names[] = {"go", "nm1w", "nm2w", "nm3w", "Sphere", "fini", "switch", "nm4w", "nm5w", "nm6w", "st_w", "nd_w", "rd_w", "th_w", "slash",
                               "radarline", "radar1P ply", "radar1P encpu", "radar1P enply", "offup", "chkstart", "chkpt", "radar2P ply", "radar2P encpu", "radar2P enply",
                               "Empty Coil Top", "Empty Coil Mid Stacker", "Empty Coil Bottom", "Empty Stem BG Top", "Empty Stem BG Mid Stacker", "Empty Stem BG Bottom",
                               "White Coil Top", "White Coil Mid Stacker", "White Coil Bottom", "White Stem Fill Top", "White Stem Fill Mid Stacker", "White Stem Fill Bottom",
                               "White Stem BG Top", "White Stem BG Mid Stacker", "White Stem BG Bottom", "ubercharbkgd", "knkd", "timeup", "ptstar", "mail_icon", "collectibles_icon",
                               "ckpt", "tmbo", "cc_bg", "cc_25", "cc_50", "cc_75", "cc_100", "bigc", "bigcCIRC", "Wipeout Bar Cap", "Wipeout Bar Mid", "square NML", "x NML",
                               "circle NML", "triangle NML", "chyronleft", "chyron", "chyronright", "bsl1", "bsl2", "bsr1", "bsr2", "stylebonus", "monster trick", "Off Limits"};
  Blob l(0x18);
  l.U32(0x10, 0x14);
  u32 count = 0;
  for (size_t i = 0; i < std::size(names); ++i) {
    if (i == leaveOut) continue;
    u32 hash = 0;
    for (const char* c = names[i]; *c; ++c) {
      hash = (hash << 4) + static_cast<u8>(*c);
      if (const u32 top = hash & 0xF0000000) hash = (hash ^ (top >> 23)) ^ top;
    }
    const size_t at = 0x18 + size_t{count++} * 24;
    l.U32(at, hash);
    l.F32(at + 8, 0.25f);
    l.F32(at + 16, 0.75f);
    l.F32(at + 20, 1.0f);
  }
  l.U32(0x14, count);
  return l.bytes;
}

// A .lui's name hash.
u32 LuiHash(std::string_view name) {
  u32 hash = 0;
  for (const char c : name) {
    hash = (hash << 4) + static_cast<u8>(c);
    if (const u32 top = hash & 0xF0000000) hash = (hash ^ (top >> 23)) ^ top;
  }
  return hash;
}

// The layout above with screens as small as they can be: texts, of which the last ones are in the menu, icons and a shape.
struct TestScreen {
  const char* name;
  std::vector<std::string> texts;
  std::string_view menu;
  size_t items = 0;
  std::vector<std::string> icons = {};
};
std::vector<u8> TestScreenFile(const std::vector<TestScreen>& screens) {
  Blob l;
  l.bytes = TestLayout(99);
  const auto screen = [](const TestScreen& of) {
    const auto& [title, texts, menu, items, icons] = of;
    Blob s(0x14);
    s.U32(4, 0x10);
    u32 count = 0;
    const auto object = [&](u32 tag, std::string_view name, size_t size) {
      const size_t at = s.bytes.size();
      s.Grow(at + size);
      s.U16(at, tag), s.U16(at + 2, static_cast<u32>(size)), s.U32(at + 4, LuiHash(name)), s.U32(at + 8, 0x24C);
      for (size_t i = 0; i < 10; ++i) s.U16(at + 0xC + i * 2, 0xFFFF);
      ++count;
      return at;
    };
    for (const std::string& name : texts) object(0x17, name, 0x2C);
    for (const std::string& name : icons) object(0x11, name, 0x2C);
    if (items > 0) {
      const size_t at = object(0x13, menu, 0x24 + items * 4);
      s.U8(at + 0x20, static_cast<u32>(items));
      for (size_t i = 0; i < items; ++i) s.U32(at + 0x24 + i * 4, LuiHash(texts[texts.size() - items + i]));
    }
    const size_t shape = object(0x18, "shape", 0x28);
    s.U8(shape + 0x20, 3), s.U8(shape + 0x21, 1), s.U8(shape + 0x22, 1);
    s.U8(shape + 0x25, 1), s.U8(shape + 0x26, 2);
    s.U32(0x10, count);
    // One keyframe: the shape's corners, the focus, and that this is all.
    const size_t frames = s.bytes.size(), corners = 3 * 3;
    s.U32(8, static_cast<u32>(frames));
    s.U32(frames, 1);
    const size_t packet = 12 + corners * 4;
    s.U32(frames + 8, static_cast<u32>(12 + packet + 8)), s.U16(frames + 14, 3);
    size_t at = frames + 16;
    s.U8(at, 0x21), s.U16(at + 2, static_cast<u32>(packet)), s.U32(at + 4, LuiHash("shape")), s.U32(at + 8, corners);
    for (u32 i = 0; i < corners; ++i) {
      constexpr u32 kParts[] = {0, 1, 5};  // x, y and the alpha of each
      s.U16(at + 12 + i * 4, 21 + i / 3 * 9 + kParts[i % 3]);
      s.U16(at + 14 + i * 4, i % 3 == 2 ? 128 : i * 10);
    }
    at += packet;
    s.U8(at, 0x42), s.U16(at + 2, 4), s.U8(at + 4, 0x10), s.U16(at + 6, 4);
    return s.bytes;
  };
  const size_t table = l.bytes.size();
  l.U32(0xC, static_cast<u32>(table));
  l.U32(table, static_cast<u32>(screens.size()));
  l.Grow(table + 4 + screens.size() * 8);
  for (size_t i = 0; i < screens.size(); ++i) {
    l.U32(table + 4 + i * 8, LuiHash(screens[i].name));
    l.U32(table + 8 + i * 8, static_cast<u32>(l.bytes.size() - table));
    l.Add(screen(screens[i]));
  }
  // The animations go last, as they are read up to the end: one, which the player's row plays.
  const size_t moves = l.bytes.size();
  l.U32(8, static_cast<u32>(moves));
  l.U32(moves, 1);
  l.U16(moves + 6, 10), l.U32(moves + 8, 1), l.U32(moves + 12, LuiHash("@TextPulseWhiteOrange")), l.U32(moves + 16, 32);
  l.U16(moves + 22, 14), l.U16(moves + 24, 16), l.U16(moves + 26, 2);
  l.U16(moves + 30, 255), l.U16(moves + 32, 10), l.U16(moves + 34, 100);
  return l.bytes;
}
// Those that come after the finish.
std::vector<u8> TestScreens() {
  std::vector<std::string> rows{"track_event", "title", "finalScoreTime", "helptext"};
  for (int i = 1; i <= 6; ++i) {
    for (const char* what : {"rank", "rider", "timePoints"}) rows.push_back(what + std::to_string(i));
  }
  for (int i = 0; i < 5; ++i) rows.push_back("overlayOpt" + std::to_string(i));
  return TestScreenFile({{"finishov", {"pointstotal", "new_record", "place1", "place2", "place3", "item"}, "Menu0000", 1}, {"43final_standings", rows, "overlayMenu", 5}, {"OV_darkblue", {}, "", 0}});
}

// Somebody riding at 20 m/s on another machine, of whom word comes late and unevenly: their mark on the race display moves
// steadily all the same, and stays close to where they are. Far off, it goes there at once.
SSX_TEST(MarksOnTheRaceDisplayMoveSteadily) {
  constexpr float kStep = 1.0f / 60.0f, kSpeed = 20.0f;
  online::ShownLeft mark;
  mark.Start(1000.0f);
  float said = 1000.0f, before = 1000.0f, jump = 0.0f, off = 0.0f;
  for (int i = 1; i <= 1800; ++i) {
    const float is = 1000.0f - kSpeed * kStep * static_cast<float>(i);
    if (i % 4 == 0 && i % 60 < 45) said = is + kSpeed * 0.1f;  // nothing for a quarter of a second now and then
    mark.Step(said, kSpeed, kStep);
    if (i > 120) {
      jump = std::max(jump, std::abs(before - mark.Left() - kSpeed * kStep));
      off = std::max(off, std::abs(mark.Left() - is));
    }
    before = mark.Left();
  }
  CHECK(jump < 0.2f);  // m in a step; as word comes it would be 5
  CHECK(off < 5.0f);
  mark.Step(200.0f, kSpeed, kStep);
  CHECK_EQ(mark.Left(), 200.0f);
}

SSX_TEST(Ssx3ThingsThatOnlySoundWhenHitAreKept) {
  constexpr u32 kSign = 0x100, kStream = 0x101, kGone = 0x102, kBroken = 0x103;
  Blob s;
  s.U32(0xC, 4);
  const auto thing = [&](size_t i, u32 id, u32 at) { s.U32(0x10 + i * 0x18 + 0xC, id), s.U32(0x10 + i * 0x18 + 0x10, at); };
  thing(0, kSign, 0x80), thing(1, kStream, 0x90), thing(2, kGone, 0x80), thing(3, kBroken, 0xC0);
  s.U32(0x80, 1), s.U32(0x84, 0), s.U32(0x88, 16);  // a sound for being hit, and no place
  s.U32(0x90, 0), s.U32(0x94, 1), s.U32(0x98, 0), s.U32(0x9C, 5);  // no such sound, but a place: a sphere
  s.Grow(0x98 + 0x1C);
  s.U32(0xC0, 1000), s.U32(0xC4, 0);  // more than the file holds
  std::vector<u8> file = s.bytes;
  const std::unordered_map<u32, std::array<float, 3>> stands{{kSign, {}}, {kStream, {}}, {kBroken, {}}};
  const auto sounding = online::ssx3::CheckSoundingThings(file, stands, 94);
  CHECK_EQ(sounding.size(), 2u);
  if (sounding.size() == 2) {
    CHECK_EQ(sounding[0].id, kSign);
    CHECK_EQ(sounding[1].id, kStream);
  }
}

SSX_TEST(RidersInTheCameraFillTheView) {
  online::RiderState rider;
  CHECK(!online::FillsTheView(rider, {}));  // without a figure there is nothing in the way
  rider.bones = {{.offset = {0, 0, 1}}, {.offset = {0, 0, 2}}};
  CHECK(online::FillsTheView(rider, {0.3f, 0, 2.2f}));
  CHECK(!online::FillsTheView(rider, {2.5f, 0, 1.5f}));
}

SSX_TEST(PicturesMoveAtAnEvenPace) {
  constexpr double kPicture = 1.0 / 144.0;
  online::Pace pace;
  double passed = 0.0, moved = 0.0, uneven = 0.0, behind = 0.0;
  for (int i = 0; i < 3000; ++i) {
    // Shown evenly, measured up to 15 % early or late.
    const double late = kPicture * 0.15 * std::sin(i * 2.39996), before = i > 0 ? kPicture * 0.15 * std::sin((i - 1) * 2.39996) : 0.0;
    const double measured = kPicture + late - before, now = pace.Step(measured);
    passed += measured, moved += now;
    if (i < 200) continue;
    uneven = std::max(uneven, std::abs(now - kPicture) / kPicture);
    behind = std::max(behind, std::abs(passed - moved));
  }
  CHECK(uneven < 0.05);  // as measured it would be up to 0.28
  CHECK(behind < 0.005);
  // A hitch is over at once.
  CHECK(std::abs(pace.Step(0.1) + moved - passed - 0.1) < 1e-9);
  // Another frame rate is found soon, and no time is lost on the way.
  passed = moved = 0.0;
  for (int i = 0; i < 200; ++i) passed += 1.0 / 30.0, moved += pace.Step(1.0 / 30.0);
  CHECK(std::abs(passed - moved) < 0.001);
  // A shared clock put right by a little never goes back.
  for (const double by : {-0.004, 1.0 / 30.0, 1.0 / 30.0}) CHECK(pace.Step(by) >= 0.0);
}

// After the finish: the time and the place, then everybody's, with a menu. The screens are the game's own code.
SSX_TEST(Ssx3RacesEndWithTheirOwnResults) {
  const TestInstall install(TestWorld(SmallWorld()));
  install.Write("DATA/UI/OV.LUI", TestScreens());
  install.Write("DATA/UI/OV_1.SSH", TestSheet());
  install.Write("DATA/FONTS/HUDFONT.SFN", TestFont());
  install.Write("DATA/FONTS/FEFONT.SFN", TestFont());
  install.Write("SLUS_207.72", TestPlaces());
  const auto style = online::ssx3::MakeOnlineStyle(install.dir.string());
  std::string error;
  const auto hud = style->LoadHud(&error);
  CHECK(hud && hud->ShowsResults());
  if (!hud) return;
  HudView v{.phase = RidePhase::Finished, .clock = 100.0, .time = 90.0, .distance = 1000.0f, .length = 1000.0f, .course = "AA"};
  v.standings = {{"A", false, true, 80.0}, {"AA", true, true, 90.0}, {"AAA", false, true, std::nullopt}};
  const auto play = [&](Hud& on, int steps) {
    for (int i = 0; i < steps; ++i) on.Step(v);
    std::vector<HudQuad> quads;
    on.Draw(v, quads);
    for (const HudQuad& q : quads) CHECK(q.layer >= 0);
    return static_cast<int>(std::count_if(quads.begin(), quads.end(), [](const HudQuad& q) { return q.shape == HudQuad::Shape::Triangle; }));
  };
  std::vector<i32> sounds;
  CHECK_EQ(play(*hud, 170), 0);  // the game waits a while first
  CHECK_EQ(play(*hud, 30), 1);
  hud->TakeSounds(sounds);
  CHECK_EQ(sounds.size(), 1u);
  hud->Press(HudKey::Accept);    // on to the standings, which have a background too
  CHECK_EQ(play(*hud, 10), 2);
  CHECK(hud->TakeChoice() == HudChoice::None);
  hud->Press(HudKey::Accept);
  play(*hud, 2);
  CHECK(hud->TakeChoice() == HudChoice::Again);  // which the menu starts on
  hud->Press(HudKey::Up);
  play(*hud, 2);
  hud->Press(HudKey::Accept);
  play(*hud, 2);
  CHECK(hud->TakeChoice() == HudChoice::Lobby);
  hud->Press(HudKey::Down);
  play(*hud, 2);
  hud->Press(HudKey::Down);
  play(*hud, 2);
  hud->Press(HudKey::Accept);
  play(*hud, 2);
  CHECK(hud->TakeChoice() == HudChoice::Leave);

  // Who has to wait can't race again yet, and whoever isn't asked starts on the way to the lobby.
  hud->Begin();
  v.party = true, v.canAgain = false, v.status = "A A";
  play(*hud, 400);
  hud->Press(HudKey::Accept);
  play(*hud, 2);
  CHECK(hud->TakeChoice() == HudChoice::None);
  hud->Begin();
  v.offersAgain = false;
  play(*hud, 400);
  hud->Press(HudKey::Accept);
  play(*hud, 2);
  CHECK(hud->TakeChoice() == HudChoice::Lobby);

  // More riders than rows, and then fewer; names of any length.
  for (int i = 0; i < 20; ++i) v.standings.insert(v.standings.begin(), HudPlaced{std::string(static_cast<size_t>(i) * 9, 'A'), false, i % 2 == 0, std::nullopt});
  play(*hud, 3);
  v.standings.clear();
  v.status = std::string(5000, 'A');
  play(*hud, 3);

  // A damaged file is refused, shown without results or looks wrong, no more.
  const std::vector<u8> layout = TestScreens();
  const size_t from = TestLayout(99).size();
  for (size_t i = 0; i < 400; ++i) {
    std::vector<u8> bytes = layout;
    bytes[from + (i * 13) % (bytes.size() - from)] ^= static_cast<u8>(1u << i % 8);
    if (i % 10 == 0) bytes.resize(from + (bytes.size() - from) * i / 400);
    install.Write("DATA/UI/OV.LUI", bytes);
    if (const auto odd = style->LoadHud(&error)) {
      odd->Press(HudKey::Accept);
      play(*odd, 200);
      for (const HudKey key : {HudKey::Accept, HudKey::Down, HudKey::Up, HudKey::Accept}) {
        odd->Press(key);
        play(*odd, 4);
      }
    }
  }
}

// The game's own screen for dressing its riders, with lists of any length in its six rows.
SSX_TEST(Ssx3RidersAreDressedOnTheirOwnScreen) {
  const TestInstall install(TestWorld(SmallWorld()));
  const std::vector<u8> layout = TestScreenFile({{"snowanim", {}, "", 0},
                                                 {"12equ_char", {"title equip character", "heading", "helptext", "btext3", "btext4", "1", "2", "3", "4", "5", "6"}, "MnuGroups", 6,
                                                  {"check1", "check2", "check3", "check4", "check5", "check6", "bolt01"}}});
  install.Write("DATA/UI/FE.LUI", layout);
  install.Write("DATA/UI/FE_1.SSH", TestSheet());
  install.Write("DATA/FONTS/HUDFONT.SFN", TestFont());
  install.Write("DATA/FONTS/FEFONT.SFN", TestFont());
  const auto content = online::ssx3::MakeOnlineContent(install.dir.string());
  std::string error;
  CHECK(content->HasDressingRoom());
  const auto room = content->LoadDressingRoom("ssx3/rider/zoe", &error);
  CHECK(room != nullptr);
  if (!room) return;
  CHECK(!room->Stage() && !room->OneByOne(1));

  using Spot = DressingRoom::Spot;
  std::vector<Wardrobe::Entry> entries;
  const auto show = [&](DressingRoom& on, i32 list, i32 entry, int steps) {
    const DressingRoom::View view{.width = 853.0f, .list = list, .entry = entry, .entries = entries};
    for (int i = 0; i < steps; ++i) on.Step(view, 1.0f / 60.0f);
    std::vector<HudQuad> quads;
    std::vector<Spot> spots;
    on.Draw(view, quads, spots);
    for (const HudQuad& q : quads) CHECK(q.picture < static_cast<i32>(on.Pictures().size()));
    return std::pair{quads.size(), spots};
  };
  const auto shown = [](const std::vector<Spot>& spots) {
    std::vector<i32> ids;
    for (const Spot& s : spots) if (s.does == Spot::Does::Entry && s.shown) ids.push_back(s.entry);
    return ids;
  };
  for (i32 i = 0; i < 3; ++i) entries.push_back({.id = i, .name = "AA", .opens = true});
  auto [some, spots] = show(*room, Wardrobe::kTop, 0, 5);
  CHECK(some > 0);
  CHECK((shown(spots) == std::vector<i32>{0, 1, 2}));
  for (const Spot::Does does : {Spot::Does::Previous, Spot::Does::Next, Spot::Does::Accept, Spot::Does::Back}) CHECK_EQ(std::count_if(spots.begin(), spots.end(), [&](const Spot& s) { return s.does == does; }), 1);

  // A longer one goes along with what is chosen, and every entry has a place, shown or not.
  entries.clear();
  for (i32 i = 0; i < 20; ++i) entries.push_back({.id = 100 + i, .name = std::string(static_cast<size_t>(i) * 5, 'A'), .worn = i == 9, .allowed = i != 3});
  for (const i32 chosen : {100, 109, 119, 104}) {
    spots = show(*room, 1, chosen, 5).second;
    const std::vector<i32> ids = shown(spots);
    CHECK_EQ(ids.size(), 6u);
    CHECK(std::find(ids.begin(), ids.end(), chosen) != ids.end());
    CHECK_EQ(std::count_if(spots.begin(), spots.end(), [](const Spot& s) { return s.does == Spot::Does::Entry; }), 20);
  }
  entries.clear();
  CHECK(shown(show(*room, 2, 0, 3).second).empty());
  for (i32 i = 0; i < 700; ++i) entries.push_back({.id = i, .name = "A"});
  show(*room, 3, 650, 3);

  // A front end without it, or a damaged one, is refused or looks wrong, no more.
  install.Write("DATA/UI/FE.LUI", TestScreens());
  CHECK(!content->LoadDressingRoom("ssx3/rider/zoe", &error) && !error.empty());
  entries.resize(9);
  const size_t from = TestLayout(99).size();
  for (size_t i = 0; i < 300; ++i) {
    std::vector<u8> bytes = layout;
    bytes[from + (i * 13) % (bytes.size() - from)] ^= static_cast<u8>(1u << i % 8);
    if (i % 10 == 0) bytes.resize(from + (bytes.size() - from) * i / 300);
    install.Write("DATA/UI/FE.LUI", bytes);
    if (const auto odd = content->LoadDressingRoom("ssx3/rider/zoe", &error)) {
      for (const i32 chosen : {0, 8, 3}) show(*odd, chosen, chosen, 10);
    }
  }
}

SSX_TEST(EventChoicesAreSentAsText) {
  const EventChoices some{{"abilities", "7"}, {"difficulty", "2"}};
  CHECK(ReadChoices(WriteChoices(some)) == some);
  CHECK(ReadChoices("").empty() && WriteChoices({}).empty());
  CHECK((ReadChoices("a=1;;=;b;c=;=d;E=1;a b=2;x=y=z;d=4") == EventChoices{{"a", "1"}, {"d", "4"}}));
  CHECK(WriteChoices({{"a;b", "1"}, {"c", "="}}).empty());
  CHECK(ReadChoices(std::string(100000, 'a') + "=1").empty());
}

SSX_TEST(Ssx3RidersAreAsAbleAsChosen) {
  const Ground ground(Slope(40, 11, 0.3f));
  const auto style = online::ssx3::MakeOnlineStyle();
  const auto gets = [&](const EventChoices& choices, const char* course) {
    const RiderSetup one{nullptr, {5, 165, 0}, {1, 0, 0}};
    const auto riders = style->NewRiders(ground, kNoRoute, course, {&one, 1}, {.choices = choices});
    for (int i = 0; i < 400; ++i) riders->Step(std::array<RideInput, 1>{RideInput{.left = {0.0f, 1.0f}}});
    return riders->State(0).board.offset.x;
  };
  const float first = gets({{"abilities", "1"}}, "ssx3/course/ARA1");
  CHECK(gets({{"abilities", "11"}}, "ssx3/course/ARA1") > first + 0.1f);
  CHECK_EQ(gets({}, "ssx3/course/ARA1"), first);  // as the peak has it
  CHECK_EQ(gets({}, "ssx3/course/DRA4"), gets({{"abilities", "7"}}, "ssx3/course/DRA4"));
  for (const char* odd : {"0", "12", "-1", "x", "99999999999999"}) CHECK_EQ(gets({{"abilities", odd}}, "ssx3/course/ARA1"), first);
  for (const EventOption& o : style->Options()) {
    CHECK(std::any_of(o.choices.begin(), o.choices.end(), [&](const EventOption::Choice& c) { return c.id == o.standard; }));
  }
}

SSX_TEST(Ssx3RidersElsewhereAreHeard) {
  const Ground ground(Slope(40, 11, 0.3f));
  const auto style = online::ssx3::MakeOnlineStyle();
  const RiderSetup there{nullptr, {5, 165, 0}, {1, 0, 0}};
  const RiderSetup here[] = {{nullptr, {5, 185, 0}, {1, 0, 0}}, {nullptr, {5, 165, 0}, {1, 0, 0}, MovedBy::Elsewhere}};
  const auto real = style->NewRiders(ground, kNoRoute, "ssx3/course/ARA1", {&there, 1}, {});
  const auto seen = style->NewRiders(ground, kNoRoute, "ssx3/course/ARA1", here, {});
  const auto noiseOf = [](const RiderState& s) { return s.details ? &static_cast<const online::ssx3::RideShow&>(*s.details).noise : nullptr; };
  const RideInput none[2];
  std::vector<int> made, heard;
  float speed = 0.0f;
  RiderState last;
  for (int i = 0; i < 400; ++i) {
    RideInput in{.left = {0.0f, 1.0f}};
    if (i % 100 >= 30 && i % 100 < 60) in.Press(PadButton::South);
    real->Step({&in, 1});
    for (const auto& c : noiseOf(real->State(0))->calls) made.push_back(c.what);
    // Word of them goes out every third step, and every fourth of it is lost.
    if (i % 3 == 0 && i % 12 != 6) {
      std::vector<u8> data;
      WriteRider(real->State(0), data);
      CHECK(ReadRider(data, last));
    }
    seen->Place(1, &last);
    seen->Step(none);
    const auto* noise = noiseOf(seen->State(1));
    CHECK(noise != nullptr);
    if (!noise) return;
    for (const auto& c : noise->calls) heard.push_back(c.what);
    speed = std::max(speed, noise->speed);
  }
  // Each jump and landing, once.
  for (const auto what : {0, 1}) {  // kSC_Lift, kSC_Land
    CHECK(std::count(made.begin(), made.end(), what) >= 3);
    CHECK_EQ(std::count(heard.begin(), heard.end(), what), std::count(made.begin(), made.end(), what));
  }
  CHECK(speed > 0.1f);
  // What makes no sense isn't heard, whatever it is.
  std::mt19937 random(7);
  for (int i = 0; i < 2000; ++i) {
    RiderState bad = last;
    for (int k = 0; k < 3; ++k) bad.heard[random() % bad.heard.size()] = static_cast<u8>(random());
    if (i % 4 == 0) bad.heard.resize(random() % bad.heard.size());
    seen->Place(1, &bad);
    const auto* noise = noiseOf(seen->State(1));
    if (!noise) continue;
    CHECK(noise->surface >= 0 && noise->surface < 19 && noise->identity <= 99 && noise->calls.size() <= 20);
  }
}

SSX_TEST(Ssx3RidersElsewhereShowTheirDisplay) {
  const Ground ground(Slope(40, 11, 0.3f));
  const auto style = online::ssx3::MakeOnlineStyle();
  const RiderSetup there{nullptr, {5, 165, 0}, {1, 0, 0}};
  const RiderSetup here[] = {{nullptr, {5, 185, 0}, {1, 0, 0}}, {nullptr, {5, 165, 0}, {1, 0, 0}, MovedBy::Elsewhere}};
  const auto real = style->NewRiders(ground, kNoRoute, "ssx3/course/ARA1", {&there, 1}, {});
  const auto seen = style->NewRiders(ground, kNoRoute, "ssx3/course/ARA1", here, {});
  const auto showOf = [](const RiderState& s) { return s.details ? &static_cast<const online::ssx3::RideShow&>(*s.details) : nullptr; };
  const RideInput none[2];
  RiderState last;
  size_t most = 0;
  for (int i = 0; i < 300; ++i) {
    RideInput in{.left = {0.0f, 1.0f}};
    in.Press(PadButton::West);
    if (i % 100 >= 30 && i % 100 < 60) in.Press(PadButton::South);
    real->Step({&in, 1});
    std::vector<u8> data;
    WriteRider(real->State(0), data);
    CHECK(ReadRider(data, last) && last.display == real->State(0).display);
    seen->Place(1, &last);
    seen->Step(none);
    const auto *is = showOf(real->State(0)), *shown = showOf(seen->State(1));
    CHECK(is && shown);
    if (!is || !shown) return;
    CHECK_EQ(shown->effects.size(), is->effects.size());
    CHECK(Near(shown->boost, std::clamp(is->boost, 0.0f, 1.0f), 0.01f) && shown->backwards == is->backwards);
    for (size_t k = 0; k < std::min(is->effects.size(), shown->effects.size()); ++k) {
      const auto &a = is->effects[k], &b = shown->effects[k];
      CHECK(a.slot == b.slot && a.id == b.id && a.number == b.number && Near(std::clamp(a.age / a.lasts, 0.0f, 1.0f), b.age / b.lasts, 0.001f));
    }
    most = std::max(most, is->effects.size());
  }
  CHECK(most > 0);
  // Unless somebody watches it isn't sent.
  std::vector<u8> data;
  WriteRider(last, data, false);
  RiderState plain;
  CHECK(ReadRider(data, plain) && plain.display.empty());
  // What makes no sense isn't shown.
  std::mt19937 random(9);
  for (int i = 0; i < 2000; ++i) {
    RiderState bad = last;
    for (int k = 0; k < 3; ++k) bad.display[random() % bad.display.size()] = static_cast<u8>(random());
    if (i % 4 == 0) bad.display.resize(random() % bad.display.size());
    seen->Place(1, &bad);
    const auto* show = showOf(seen->State(1));
    if (!show) continue;
    for (const auto& e : show->effects) CHECK(e.slot >= 0 && e.slot < 44 && e.id >= 0 && e.lasts != 0.0f && e.text.size() <= 48 && std::isfinite(e.age));
  }
}

SSX_TEST(Ssx3CameraFollowsWhoIsWatched) {
  const Ground ground(Slope(40, 11, 0.3f));
  const auto style = online::ssx3::MakeOnlineStyle();
  const RiderSetup there{nullptr, {5, 165, 0}, {1, 0, 0}};
  const RiderSetup here[] = {{nullptr, {5, 185, 0}, {1, 0, 0}}, {nullptr, {5, 165, 0}, {1, 0, 0}, MovedBy::Elsewhere}};
  const auto real = style->NewRiders(ground, kNoRoute, "ssx3/course/ARA1", {&there, 1}, {});
  const auto seen = style->NewRiders(ground, kNoRoute, "ssx3/course/ARA1", here, {});
  const auto ride = [&](int steps) {  // and how far behind them the camera is then
    const RideInput in{.left = {0.0f, 1.0f}}, none[2];
    for (int i = 0; i < steps; ++i) {
      real->Step({&in, 1});
      seen->Place(1, &real->State(0));
      seen->Step(none);
    }
    const Vec3 to = real->State(0).board.offset - seen->State(0).camera.position;
    CHECK(Dot(Normalised(real->State(0).velocity), Normalised(to)) > 0.7f);
    return Length(to);
  };
  seen->NextCamera();  // of nobody
  seen->Watch(1);
  const float usual = ride(150);
  seen->NextCamera();
  const float further = ride(90);
  seen->NextCamera();
  const float nearer = ride(90);
  seen->NextCamera();
  const float again = ride(90);
  CHECK(further > usual * 1.1f && nearer < usual * 0.95f && again > nearer && again < further);
  seen->Watch(0);
  seen->Step(std::array<RideInput, 2>{});
  CHECK(Length(seen->State(0).camera.position - seen->State(0).board.offset) < 20.0f);
}

SSX_TEST(Ssx3ModifiersChangeTheGame) {
  const Ground ground(Slope(40, 11, 0.3f));
  const auto style = online::ssx3::MakeOnlineStyle();
  struct Ride {
    float far = 0.0f;
    int inAir = 0;
  };
  // Boosting all the way down, with a jump after a second.
  const auto ride = [&](const EventChoices& choices) {
    const RiderSetup one{nullptr, {5, 165, 0}, {1, 0, 0}};
    const auto riders = style->NewRiders(ground, kNoRoute, "ssx3/course/ARA1", {&one, 1}, {.choices = choices});
    Ride r;
    for (int i = 0; i < 240; ++i) {
      RideInput in{.left = {0.0f, 1.0f}};
      in.Press(PadButton::West);
      if (i >= 60 && i < 100) in.Press(PadButton::South);
      riders->Step(std::array<RideInput, 1>{in});
      r.inAir += riders->State(0).inAir;
    }
    r.far = riders->State(0).board.offset.x;
    return r;
  };
  const Ride usual = ride({});
  CHECK(usual.inAir > 0);
  CHECK(ride({{"push", "fast"}}).far > usual.far + 5.0f);
  CHECK(ride({{"boost", "endless"}}).far > usual.far + 1.0f);
  CHECK(ride({{"spectral", "on"}}).far > ride({{"boost", "endless"}}).far + 1.0f);
  CHECK(ride({{"jumps", "floaty"}}).inAir > usual.inAir * 3 / 2);
  for (const EventOption& o : style->Options()) {
    if (!o.modifier) continue;
    // Words it doesn't know, as a party could send, change nothing.
    CHECK_EQ(ride({{o.key, "nonsense"}}).far, usual.far);
    CHECK(!Modified(style->Options(), {{o.key, "nonsense"}}));
    CHECK(!Modified(style->Options(), {{o.key, o.standard}}));
    CHECK(Modified(style->Options(), {{o.key, (o.choices[0].id == o.standard ? o.choices[1] : o.choices[0]).id}}));
  }
  CHECK(!Modified(style->Options(), {{"abilities", "11"}}));
}

SSX_TEST(Ssx3UbersAreKeptWithTheOutfit) {
  using namespace online::ssx3;
  CHECK_EQ(UberGrabs().size(), 6u);
  for (const int grab : UberGrabs()) CHECK(UbersFor(grab).size() >= 4 && !GrabName(grab).empty() && !UbersFor(grab)[0].name.empty());
  std::string_view outfit = "+12-5~4.6~0.3~5.2~0.99~x~1.~~2.2.2~9";
  const UberChoices ubers = TakeUbers(outfit);
  CHECK(outfit == "+12-5");
  CHECK(ubers.second[4] == 6 && ubers.second[0] == 3 && ubers.second[5] == -1 && ubers.second[1] == -1 && ubers.second[2] == -1);
  const std::string text = UbersText(ubers);
  std::string_view again = text;
  CHECK(TakeUbers(again) == ubers && again.empty());
  CHECK_EQ(ChosenUber(0, ubers, 4), 6);
  CHECK_EQ(ChosenUber(0, {}, 4), 7);  // what the rider begins with
}

// Riding throws up snow in the colour of the ground, and nothing of it changes the ride.
SSX_TEST(Ssx3RidersThrowUpSnow) {
  std::vector<GroundPatch> patches = Slope(40, 11, 0.3f);
  for (GroundPatch& p : patches) p.kind = GroundKind::LooseSnow, p.colour.fill({255, 128, 0});
  const Ground ground(patches);
  GroundKind kind{};
  Vec3 colour;
  CHECK(ground.Under({5, 165, 0}, kind, colour) && kind == GroundKind::LooseSnow);
  CHECK(std::abs(colour.x - 1.0f) < 0.01f && std::abs(colour.y - 0.5f) < 0.01f && colour.z < 0.01f);
  CHECK(!ground.Under({-5000, 165, 0}, kind, colour));
  const auto style = online::ssx3::MakeOnlineStyle();
  auto rider = style->NewRider(ground, kNoRoute, nullptr, {5, 165, 0}, {1, 0, 0});
  size_t puffs = 0, ribbons = 0;
  bool known = true, near = true;
  for (int i = 0; i < 400; ++i) {
    RideInput in;
    in.left = {i > 200 ? 1.0f : 0.0f, i > 200 ? 0.0f : 1.0f};
    rider->Step(in);
    const RiderSpray* spray = rider->State().spray.get();
    if (!spray) continue;
    puffs += spray->puffs.size(), ribbons += spray->ribbons.size();
    for (const RiderSpray::Ribbon& r : spray->ribbons) known = known && r.first + r.count <= spray->edges.size();
    for (const RiderSpray::Puff& p : spray->puffs) known = known && std::isfinite(Length(p.place)) && p.radius < 10.0f && p.colour[2] <= p.colour[0];
    // All of it comes from the rider, also what falls off bones that this plain one doesn't have.
    for (const RiderSpray::Puff& p : spray->puffs) near = near && Length(p.place - rider->State().board.offset) < 50.0f;
  }
  CHECK(puffs > 100 && ribbons > 10);
  CHECK(known);
  CHECK(near);
}

SSX_TEST(Ssx3BoostsTrailLight) {
  const Ground ground(Slope(40, 11, 0.3f));
  const auto style = online::ssx3::MakeOnlineStyle();
  const auto light = [](const RiderState& s) {
    size_t ribbons = 0;
    if (s.spray) {
      for (const RiderSpray::Ribbon& r : s.spray->ribbons) {
        if (r.blend != SpriteBlend::Add) continue;
        ++ribbons;
        for (u32 i = r.first; i < r.first + r.count; ++i) CHECK(Length(s.spray->edges[i].place - s.board.offset) < 60.0f);
      }
    }
    return ribbons;
  };
  // From both hands and off the board while boosting on the snow, with what a jump with a spin earned; two in the air.
  auto rider = style->NewRider(ground, kNoRoute, nullptr, {5, 165, 0}, {1, 0, 0});
  size_t cruising = 0, flying = 0, boosting = 0;
  for (int i = 0; i < 520; ++i) {
    rider->Step(Hold{.jump = i >= 60 && i < 130, .boost = i > 300, .trickX = i < 160 ? 1.0f : 0.0f});
    const size_t n = light(rider->State());
    if (i >= 45 && i < 60) cruising = std::max(cruising, n);  // it lands from its start at about 33, and what trailed in the air is soon gone
    if (rider->State().inAir) flying = std::max(flying, n);
    if (i > 300) boosting = std::max(boosting, n);
  }
  CHECK_EQ(cruising, 0u);
  CHECK_EQ(flying, 2u);
  CHECK_EQ(boosting, 3u);
}

// What the others see of somebody's jump, sent over the internet: where they are and how they stand belong together, and
// the snow is never gone through.
SSX_TEST(Ssx3JumpsLookRightElsewhere) {
  const Ground ground(Slope(40, 11, 0.3f));
  const auto above = [&](Vec3 at) {
    GroundHit hit;
    return ground.Nearest(at + Vec3{0, 0, 30}, at - Vec3{0, 0, 30}, 0.5f, hit) ? at.z - hit.place.z : 0.0f;
  };
  const auto style = online::ssx3::MakeOnlineStyle();
  for (const double delay : {0.02, 0.1}) {
    auto rider = style->NewRider(ground, kNoRoute, nullptr, {5, 165, 0}, {1, 0, 0});
    RemoteRider seen;
    struct Sent {
      double arrives, clock;
      std::vector<u8> data;
    };
    std::vector<Sent> sent;
    std::mt19937 random(5);
    double next = 0.0;
    bool wasInAir = false;
    size_t taken = 0;
    float deepest = 0.0f, furthest = 0.0f, jerk = 0.0f;
    int windsUp = 0, longestUp = 0, falls = 0, longestDown = 0, jumps = 0;
    Vec3 before;
    for (int i = 0; i < 900; ++i) {
      const double now = i / 60.0;
      rider->Step(Hold{.jump = i % 240 >= 60 && i % 240 < 110});
      const RiderState& real = rider->State();
      if (now >= next || real.inAir != wasInAir) {
        next = now + (real.inAir != wasInAir ? 0.015 : 0.05) - 0.001;  // as Party::SendRider does
        jumps += real.inAir && !wasInAir;
        wasInAir = real.inAir;
        Sent s{now + delay + static_cast<double>(random() % 20) / 1000.0, now, {}};
        WriteRider(real, s.data);
        if (random() % 20 != 0) sent.push_back(std::move(s));
      }
      for (; taken < sent.size() && sent[taken].arrives <= now; ++taken) {
        RiderState s;
        CHECK(ReadRider(sent[taken].data, s));
        seen.Add(sent[taken].clock, now, std::move(s));
      }
      const RiderState* s = seen.At(now, &ground);
      if (!s || i < 60) continue;
      const float height = above(s->board.offset), own = above(real.board.offset);
      deepest = std::min(deepest, height - std::min(own, 0.0f));
      furthest = std::max(furthest, Length(s->board.offset - real.board.offset));
      if (i > 60) jerk = std::max(jerk, Length(s->board.offset - before - real.velocity * (1.0f / 60.0f)));
      before = s->board.offset;
      // Stands as on the snow while in the air, or as in the air while on the snow.
      windsUp = !s->inAir && height > 0.1f ? windsUp + 1 : 0, falls = s->inAir && height < 0.02f ? falls + 1 : 0;
      longestUp = std::max(longestUp, windsUp), longestDown = std::max(longestDown, falls);
    }
    // It was 1.1 m deep, 1.6 m off and jumping by 0.3 m before the jumps and landings themselves were sent.
    CHECK(jumps >= 4);
    CHECK(deepest > -0.05f);
    CHECK(furthest < 1.2f);
    CHECK(jerk < 0.25f);
    CHECK(longestUp <= 3 && longestDown <= 9);  // as long as word of a landing takes
  }
}

// Another game's course may put a rider who flies somewhere else altogether, or push them (SSX Tricky's wind tunnels do both).
SSX_TEST(Ssx3RidersFlyOnFromWhereTheyArePut) {
  const Ground ground(Slope(40, 11, 0.3f));
  const auto style = online::ssx3::MakeOnlineStyle();
  const auto height = [&](std::optional<LifeGift> gift) {
    const RiderSetup one{nullptr, {5, 165, 0}, {1, 0, 0}};
    const auto riders = style->NewRiders(ground, kNoRoute, "tricky/course/megaple", {&one, 1}, {});
    int flown = 0;
    for (int i = 0; i < 400 && flown < 30; ++i) {
      riders->Step(std::array<RideInput, 1>{Hold{.jump = i >= 60 && i < 100}});
      flown = riders->State(0).inAir ? flown + 1 : 0;
      if (flown == 10 && gift) riders->Take(*gift);
    }
    CHECK_EQ(flown, 30);
    return riders->State(0).board.offset.z;
  };
  const float plain = height(std::nullopt);
  const float shifted = height(LifeGift{.kind = LifeGift::Kind::Shift, .by = {0, 0, 100}}) - plain;
  CHECK(shifted > 90.0f && shifted < 110.0f);
  CHECK(height(LifeGift{.kind = LifeGift::Kind::Push, .by = {0, 0, 20}}) - plain > 4.0f);
}

// The snow's light is what a rider gets while they are on it; in the air it goes over to full light, and inside it fades in and out.
SSX_TEST(Ssx3ShadeFollowsTheSnow) {
  std::vector<GroundPatch> patches = Slope(40, 11, 0.0f);
  for (GroundPatch& p : patches) p.sun.fill(0);
  const Ground ground(patches);
  online::ssx3::RiderShade shade;
  online::ssx3::RiderShade::Now now{.at = {50, 55, 0}};
  shade.Step(ground, now);
  const float dark = shade.sun;
  CHECK(dark < 0.1f);
  now.inAir = now.inTunnel = true;
  for (int i = 0; i < 300; ++i) shade.Step(ground, now);
  CHECK(shade.sun > 0.9f && shade.inside > 0.9f);
  now.inAir = now.inTunnel = false;
  for (int i = 0; i < 60; ++i) shade.Step(ground, now);
  CHECK(std::abs(shade.sun - dark) < 0.02f && shade.inside < 0.05f);
}

SSX_TEST(Ssx3RidersFeelTheWind) {
  const auto aside = [](float speed) {
    Ground ground(Slope(40, 11, 0.3f));
    ground.SetWind({.values = {CourseWind{.speed = speed, .direction = 1.5707963f}}, .width = 1, .height = 1, .cells = {0}});  // towards y
    const auto style = online::ssx3::MakeOnlineStyle();
    auto rider = style->NewRider(ground, kNoRoute, nullptr, {5, 165, 0}, {1, 0, 0});
    for (int i = 0; i < 240; ++i) rider->Step(Hold{.jump = i >= 60 && i < 100});
    return rider->State().board.offset.y - 165.0f;
  };
  CHECK(std::abs(aside(0.0f)) < 0.5f);
  CHECK(std::abs(aside(2.0f)) < 0.5f);  // the game leaves out what is below 10 km/h
  CHECK(aside(12.0f) > 1.0f);
}

// What the tricks are worth is the game's own code; here that it reaches the race display.
// The game's numbers for what there is on the race display (eHUDFXID).
enum : int { kTrickName = 0, kTrickPoints = 1, kBoostToCome = 5, kBoostNow = 6, kTotalPoints = 7, kEffects = 52 };

SSX_TEST(Ssx3TricksHaveNamesAndPoints) {
  using online::ssx3::Effect;
  const Ground ground(Slope(40, 11, 0.3f));
  const auto style = online::ssx3::MakeOnlineStyle();
  auto rider = style->NewRider(ground, kNoRoute, nullptr, {5, 165, 0}, {1, 0, 0});
  bool named = false, counting = false;
  int total = 0;
  for (int i = 0; i < 700; ++i) {
    rider->Step(Hold{.jump = i >= 60 && i < 130, .trickX = i >= 120 && i < 160 ? 1.0f : 0.0f});
    for (const Effect& e : Show(rider->State()).effects) {
      counting |= e.id == kTrickPoints && e.number > 0;
      named |= e.id == kTrickName && e.text.find('0') != std::string::npos;  // 180, 360 and so on
      if (e.id == kTotalPoints) total = e.number;
      CHECK(std::isfinite(e.Part()));
    }
  }
  CHECK(named && counting && total > 0);
}

// The race display is the game's own code; here that it is told what it has to be, and that it stays within bounds.
SSX_TEST(Ssx3RacesShowTheirOwnHud) {
  const TestInstall install(TestWorld(SmallWorld()));
  const auto style = online::ssx3::MakeOnlineStyle(install.dir.string());
  std::string error;
  CHECK(!style->LoadHud(&error) && !error.empty());  // not all of its files are there
  install.Write("DATA/UI/OV.LUI", TestLayout(99));
  install.Write("DATA/UI/OV_1.SSH", TestSheet());
  install.Write("DATA/FONTS/HUDFONT.SFN", TestFont());
  install.Write("DATA/FONTS/FEFONT.SFN", TestFont());
  CHECK(!style->LoadHud(&error));
  install.Write("SLUS_207.72", TestPlaces());
  const auto hud = style->LoadHud(&error);
  CHECK(hud != nullptr);
  if (!hud) return;
  CHECK_EQ(hud->Pictures().size(), 3u);  // two fonts and the sheet
  CHECK_EQ(hud->Pictures()[2].rgba[3], 255);

  const auto draw = [&](const HudView& view) {
    std::vector<HudQuad> quads;
    hud->Draw(view, quads);
    for (const HudQuad& q : quads) {
      CHECK(q.picture < 3 && q.size.x >= 0.0f && q.size.y >= 0.0f && std::isfinite(q.at.x) && std::isfinite(q.at.y));
      CHECK(q.colour.a >= 0.0f && q.colour.a <= 1.0f && q.colour.r >= 0.0f && q.colour.r <= 1.0f);
    }
    return quads;
  };
  const auto shown = [&](const HudView& view) {  // as if it had just become so
    hud->Begin();
    hud->Step(view);
    return draw(view);
  };
  CHECK(draw({}).empty());  // nothing was said yet
  const auto boosted = [](float boost, float coming) {
    auto show = std::make_shared<online::ssx3::RideShow>();
    show->effects = {{.slot = kBoostToCome, .id = kBoostToCome, .lasts = 1.0f, .age = coming}, {.slot = kBoostNow, .id = kBoostNow, .lasts = 1.0f, .age = boost}};
    return show;
  };
  // The boost meter fills from below.
  const auto topOf = [](const std::vector<HudQuad>& quads, i32 layer) {
    float top = 480.0f;
    for (const HudQuad& q : quads) {
      if (q.layer == layer && q.at.x > 500.0f && q.at.x < 600.0f && q.picture == 2) top = std::min(top, q.at.y);
    }
    return top;
  };
  const HudView racing{.clock = 5.0, .time = 5.0, .distance = 100.0f, .length = 1000.0f, .details = boosted(0.5f, 1.0f)};
  CHECK(Near(topOf(shown(racing), 14), 400.0f - 120.0f, 0.01f));
  CHECK(Near(topOf(shown(racing), 12), 400.0f - 240.0f, 0.01f));
  // On a wide screen what is at the right stays at the right.
  HudView wide = racing;
  wide.width = 853.0f;
  const auto right = [](const std::vector<HudQuad>& quads) {
    float most = 0.0f;
    for (const HudQuad& q : quads) most = std::max(most, q.at.x + q.size.x);
    return most;
  };
  CHECK(Near(right(shown(wide)) - right(shown(racing)), 213.0f, 0.01f));
  // The countdown only while it lasts, then that they may go.
  hud->Begin();
  for (int i = -270; i < 120; ++i) {
    HudView v = racing;
    v.phase = i < 0 ? RidePhase::Waiting : RidePhase::Riding;
    v.clock = i / 60.0, v.time = std::max(v.clock, 0.0);
    hud->Step(v);
    const auto quads = draw(v);
    const auto middle = std::count_if(quads.begin(), quads.end(), [](const HudQuad& q) { return q.layer == 15 && q.picture == 2; });
    if (std::abs(i % 60) > 2 && std::abs(i % 60) < 58) CHECK_EQ(middle, i > -180 && i < 60 ? 1 : 0);
  }
  // A song is said for eight seconds when it begins, and not again.
  HudView playing = racing;
  playing.song = std::make_shared<const SongPlaying>(SongPlaying{std::string(300, 'A') + " AA A", "\xC3\xA9", "A", 1});
  hud->Begin();
  const auto box = [&] {
    const auto quads = draw(playing);
    return std::count_if(quads.begin(), quads.end(), [](const HudQuad& q) { return q.layer == 20; });
  };
  for (int i = 0; i < 900; ++i) {
    hud->Step(playing);
    if (i == 2 || i == 240) CHECK_EQ(box(), 3);
    if (i == 600 || i == 899) CHECK_EQ(box(), 0);
  }
  // Whoever is watched has the display, with a list of everybody in place of the course tracker.
  HudView watching = racing;
  watching.phase = RidePhase::Finished, watching.watching = watching.party = true;
  watching.standings = {{.name = "Me", .me = true, .time = 60.0}, {.name = std::string(80, 'A'), .left = 120.0f, .watched = true}, {.name = "\xC3\xA9", .left = NAN}, {.name = "C", .here = false}, {.name = "D", .out = true}};
  hud->Begin();
  for (int i = 0; i < 60; ++i) hud->Step(watching);
  const auto listed = draw(watching);
  CHECK(Near(topOf(listed, 14), 400.0f - 120.0f, 0.01f));
  CHECK_EQ(std::count_if(listed.begin(), listed.end(), [](const HudQuad& q) { return q.layer == 27 && q.at.x < 320.0f; }), 3);  // its panel
  CHECK_EQ(std::count_if(listed.begin(), listed.end(), [](const HudQuad& q) { return q.layer == 28; }), 1);                       // and the one watched
  CHECK(std::all_of(listed.begin(), listed.end(), [](const HudQuad& q) { return q.layer < 27 || q.at.x + q.size.x < 340.0f; }));
  watching.standings.resize(40);
  shown(watching);
  // Nothing strange however odd the numbers.
  shown({.phase = RidePhase::Finished, .time = 3600.5, .best = 3600.5, .bestNow = true, .lines = {"A \xC2\xB7 B", "\xC2"}});
  shown({.clock = 1e30, .time = 1e30, .distance = -5.0f, .length = 1e30f, .speed = 1e30f, .details = boosted(7.0f, -3.0f), .lines = {""}});
  shown({.clock = -1e30, .time = -1.0, .details = boosted(NAN, INFINITY)});
  // Whatever there is to say of a trick, at any moment of it.
  for (int id = -1; id <= kEffects; ++id) {
    for (const float at : {0.0f, 0.1f, 0.5f, 0.99f, 1.0f}) {
      auto show = boosted(0.5f, 1.0f);
      for (const int number : {1, 2, 12}) {
        show->effects.push_back({.slot = 40 + number, .id = id, .lasts = 1.0f, .age = at, .number = number * 100, .data = number, .more = number % 5,
                                 .text = std::string(static_cast<size_t>(number) * 9, 'A') + " A " + std::string(60, 'A')});
      }
      HudView v = racing;
      v.details = show;
      CHECK(!shown(v).empty());
    }
  }

  install.Write("DATA/UI/OV.LUI", TestLayout(5));
  CHECK(!style->LoadHud(&error));
  // Damaged files are refused or look wrong, no more.
  const std::vector<u8> layout = TestLayout(99), sheet = TestSheet(), font = TestFont(), places = TestPlaces();
  for (size_t i = 0; i < 80; ++i) {
    const auto damaged = [&](std::vector<u8> bytes) {
      bytes[(i * 7) % bytes.size()] ^= static_cast<u8>(0x5D + i);
      if (i % 5 == 0) bytes.resize(bytes.size() * i / 80);
      return bytes;
    };
    install.Write("DATA/UI/OV.LUI", i % 4 == 0 ? damaged(layout) : layout);
    install.Write("DATA/UI/OV_1.SSH", i % 4 == 1 ? damaged(sheet) : sheet);
    install.Write("DATA/FONTS/HUDFONT.SFN", i % 4 == 2 ? damaged(font) : font);
    install.Write("SLUS_207.72", i % 4 == 3 ? damaged(places) : places);
    if (const auto odd = style->LoadHud(&error)) {
      std::vector<HudQuad> quads;
      odd->Step(racing);
      odd->Draw(racing, quads);
    }
  }
}

SSX_TEST(Ssx3ChallengesPutTheirGatesAway) {
  // A challenge whose program hides the object while nobody is on it.
  Blob s;
  s.bytes = TestScripts();
  s.U32(0x38, 2);
  s.U32(0x3C, 0x100);
  s.U32(0x100, 0xC0);
  s.U32(0x104, 0x110);
  const u32 code[] = {37, Id(0), 33 | 29 << 16 | 1u << 24, 42};
  for (size_t i = 0; i < 4; ++i) s.U32(0x120 + i * 4, code[i]);
  s.U32(0x114, 16 + 4 * 4);
  s.U32(0x20, 1);
  s.U32(0x24, 0x160);
  s.U32(0x160 + 76, 1 << 8);
  s.Grow(0x160 + 84);
  auto world = SmallWorld();
  world[0].second.back().data = s.bytes;
  const TestInstall install(TestWorld(world));
  Course course;
  CHECK(online::ssx3::MakeOnlineContent(install.dir.string())->LoadCourse("ssx3/course/ARA1", course, nullptr));
  CHECK_EQ(course.world.parts.size(), 1u);  // only the ground
}

SSX_TEST(Ssx3RidersPassTheWorldsThings) {
  // Two boxes in the way that only say when they are met: one's program takes it away, the other's does nothing.
  constexpr u32 kTells = 2;
  Blob s(0x5C);
  s.U16(0, 0x1000);
  s.U32(0x1C, 0xB0);   // what their programs are: the first has one for being hit
  s.U32(0x38, 1);
  s.U32(0x3C, 0xE0);
  s.U32(0x40, 0x70);
  s.U32(0x44, 2);
  s.U32(0x48, 0x60);
  s.U32(0x4C, 2);
  s.U32(0x50, 0x68);
  s.U16(0x62, 1);
  s.U32(0x6C, 0x20);
  const size_t records = s.bytes.size();
  CHECK_EQ(records, 0x70u);
  for (const size_t at : {size_t{0x70}, size_t{0x90}}) {
    s.U32(at, 2);  // met by its box
    s.U32(at + 4, 0x00210000);
    s.U32(at + 8, at == 0x70 ? 0u : 0xFFFFFFFF);
    s.F32(at + 16, 100);
    s.U16(at + 24, kTells);
    s.U16(at + 26, 0xFFFF);
  }
  for (size_t i = 0; i < 12; ++i) s.U32(0xB0 + i * 4, i == 2 ? 0u : 0xFFFFFFFF);
  s.U32(0xE0, 0xF0);
  s.U32(0xF4, 16 + 2 * 4);
  s.U32(0x100, 33 | 29 << 16);  // hides itself
  s.U32(0x104, 42);
  s.Grow(0x108 + 16);

  auto world = SmallWorld();
  for (TestResource& r : world[0].second) {
    Blob b;
    b.bytes = r.data;
    if (r.type == 16) b.bytes = s.bytes;
    if (r.type == 2) b.V3(0x40, -200, -200, -200), b.V3(0x4C, 200, 200, 200);
    if (r.type == 3) b.V3(0x40, 4000, 16500, -1200);
    r.data = b.bytes;
  }
  const TestInstall install(TestWorld(world));
  Course course;
  CHECK(online::ssx3::MakeOnlineContent(install.dir.string())->LoadCourse("ssx3/course/ARA1", course, nullptr));
  // They are the game's world's, which runs their programs and draws them (course_world.h): the course lists none.
  CHECK(course.things.empty());

  Ground ground(Slope(40, 11, 0.3f), course.solidShapes, course.solids);
  ground.SetDetails(course.details);
  const auto style = online::ssx3::MakeOnlineStyle();
  // Riding through both is no trouble, and nothing is handed to the engine to move.
  for (const float y : {165.0f, 185.0f}) {
    const RiderSetup setup{nullptr, {5, y, 0}, {1, 0, 0}};
    const auto riders = style->NewRiders(ground, kNoRoute, {}, {&setup, 1}, {});
    for (int i = 0; i < 400; ++i) {
      const RideInput input = Hold{.y = 1.0f};
      riders->Step({&input, 1});
      CHECK(riders->Things().things.empty());
    }
    CHECK(riders->State(0).board.offset.x > 35.0f);
  }
  // Damaged programs do no more than nothing.
  for (size_t at = 0xF0; at < 0x108; ++at) {
    Blob bad;
    bad.bytes = s.bytes;
    bad.U8(at, 0xFF);
    for (TestResource& r : world[0].second) {
      if (r.type == 16) r.data = bad.bytes;
    }
    const TestInstall damaged(TestWorld(world));
    Course odd;
    CHECK(online::ssx3::MakeOnlineContent(damaged.dir.string())->LoadCourse("ssx3/course/ARA1", odd, nullptr));
    Ground under(Slope(4, 11, 0.3f), odd.solidShapes, odd.solids);
    under.SetDetails(odd.details);
    const RiderSetup setup{nullptr, {35, 165, -9}, {1, 0, 0}};
    const auto riders = style->NewRiders(under, kNoRoute, {}, {&setup, 1}, {});
    const RideInput input = Hold{.y = 1.0f};
    for (int i = 0; i < 60; ++i) riders->Step({&input, 1});
  }
}

// A course can have the camera be another for a while. (Its see-saw is the game's world's, which runs and draws it.)
SSX_TEST(Ssx3CameraZones) {
  Blob s;
  s.bytes = TestScripts();
  s.U32(0xD0, 33 | 6 << 16);  // it tips
  s.U32(0xD4, 42);
  const auto zones = [](u32 when, u32 count) {
    Blob z;
    const auto u = [&](u32 v) { z.U32(z.bytes.size(), v); };
    const auto f = [&](float v) { z.F32(z.bytes.size(), v); };
    u(7), u(0), u(count), u(1);
    u(0), u(when), u(0);                                     // an ellipse
    f(6000), f(16500), f(-1800), f(4000), f(4000), f(4000);  // where, how large
    f(0), f(0), f(0);
    u(0), f(1.0f), u(68);  // in it another camera, then the usual one
    u(0), f(1.0f), u(42);
    return z.bytes;
  };
  const auto style = online::ssx3::MakeOnlineStyle();
  const auto ride = [&](std::vector<u8> file, size_t* things) {
    auto world = SmallWorld();
    for (TestResource& r : world[0].second) {
      if (r.type == 16) r.data = s.bytes;
    }
    world[0].second.push_back({17, Id(0), file});
    const TestInstall install(TestWorld(world));
    Course course;
    CHECK(online::ssx3::MakeOnlineContent(install.dir.string())->LoadCourse("ssx3/course/ARA1", course, nullptr));
    *things = course.things.size();
    Ground ground(Slope(40, 11, 0.3f), course.solidShapes, {});
    ground.SetDetails(course.details);
    const RiderSetup setup{nullptr, {5, 165, 0}, {1, 0, 0}};
    const auto riders = style->NewRiders(ground, kNoRoute, {}, {&setup, 1}, {});
    std::vector<Vec3> seen;
    for (int i = 0; i < 1200; ++i) {
      const RideInput input = Hold{.y = 1.0f};
      riders->Step({&input, 1});
      seen.push_back(riders->State(0).camera.position);
    }
    return seen;
  };
  size_t things = 0;
  const auto plain = ride({}, &things);
  CHECK_EQ(things, 0u);  // the see-saw is the game's world's, which runs and draws it
  const auto apart = [&](const std::vector<Vec3>& other, size_t from, size_t to) {
    float most = 0.0f;
    for (size_t i = from; i < to; ++i) most = std::max(most, Length(other[i] - plain[i]));
    return most;
  };
  const auto zoned = ride(zones(2, 1), &things);
  CHECK(apart(zoned, 0, 60) < 0.001f);      // not there yet
  CHECK(apart(zoned, 60, 900) > 0.3f);      // in it
  CHECK(apart(zoned, 1100, 1200) < 0.05f);  // past it
  CHECK(apart(ride(zones(1, 1), &things), 0, 1200) < 0.001f);  // for replays only
  // Damaged files do no harm.
  const std::vector<u8> good = zones(2, 1);
  for (size_t at = 0; at < good.size(); at += 3) {
    std::vector<u8> bad = good;
    bad[at] ^= 0xFF;
    if (at % 2 == 0) bad.resize(at);
    (void)ride(bad, &things);
  }
  (void)ride(zones(2, 0xFFFFFFFF), &things);
}

SSX_TEST(Ssx3PickupsStayOutOfRaces) {
  // A second program of the section's own, which lists the one standing model as something to be found.
  Blob s;
  s.bytes = TestScripts();
  const u32 list = static_cast<u32>(s.bytes.size()), chunk = list + 8;
  s.U32(0x38, 2);
  s.U32(0x3C, list);
  s.U32(list, 0xC0);
  s.U32(list + 4, chunk);
  const u32 code[] = {37 | 1 << 8, Id(0), 33 | 38 << 16 | 1u << 24, 42};
  for (size_t i = 0; i < 4; ++i) s.U32(chunk + 16 + i * 4, code[i]);
  s.U32(chunk + 4, 16 + 4 * 4);
  s.Grow(chunk + 32 + 16);
  auto world = SmallWorld();
  world[0].second.back().data = s.bytes;
  const TestInstall install(TestWorld(world));
  Course course;
  CHECK(online::ssx3::MakeOnlineContent(install.dir.string())->LoadCourse("ssx3/course/ARA1", course, nullptr));
  CHECK_EQ(course.world.parts.size(), 1u);  // only the ground
}

SSX_TEST(Ssx3CourseRefusesWhatItCannotRead) {
  Course course;
  std::string error;
  const auto refuses = [&](const std::vector<u8>& world, const char* id) {
    const TestInstall install(world);
    error.clear();
    return !online::ssx3::MakeOnlineContent(install.dir.string())->LoadCourse(id, course, &error) && !error.empty();
  };
  const std::vector<u8> good = TestWorld(SmallWorld());
  CHECK(refuses(good, "ssx3/course/NOPE"));
  CHECK(refuses(good, "other/course/ARA1"));
  CHECK(refuses(good, ""));
  CHECK(refuses(good, "ssx3/course/BRA2"));  // no sky for its peak
  {
    const TestInstall install(good);
    error.clear();
    CHECK(!online::ssx3::MakeOnlineContent(install.dir.string())->LoadSky("ssx3/course/ARA1", course, &error) && !error.empty());  // that has nothing to see
  }
  CHECK(refuses({}, "ssx3/course/ARA1"));
  std::vector<u8> cut = good;
  cut.resize(cut.size() / 2);
  CHECK(refuses(cut, "ssx3/course/ARA1"));
  // Damage anywhere may spoil the picture, or be refused, but never crashes or gives a course that can't be drawn.
  auto world = SmallWorld();
  for (size_t r = 0; r < world[0].second.size(); ++r) {
    for (size_t at = 0; at < world[0].second[r].data.size(); at += 7) {
      auto damaged = world;
      damaged[0].second[r].data[at] ^= 0xFF;
      const TestInstall install(TestWorld(damaged));
      if (online::ssx3::MakeOnlineContent(install.dir.string())->LoadCourse("ssx3/course/ARA1", course, &error)) CHECK(ValidCourse(course));
    }
  }
}

}  // namespace

// --- Riders ---

SSX_TEST(RoutesAreFollowed) {
  // One way that ends where the next two begin: straight on, and off to the side.
  std::vector<RouteLine> ways(3);
  ways[0] = {.points = {{0, 0, 0}, {50, 0, 0}, {100, 0, 0}}, .left = 200};
  ways[1] = {.points = {{100, 0, 0}, {250, 0, 0}}, .left = 100};
  ways[2] = {.points = {{100, 0, 0}, {100, 100, 0}}, .left = 120};
  for (RouteLine& way : ways) MeasureLine(way);
  CHECK(Near(LengthOf(ways[0]), 100) && PlaceAlong(ways[0], 60) == (Vec3{60, 0, 0}) && PlaceAlong(ways[0], 999) == (Vec3{100, 0, 0}));
  const NearestOnLine near = FindNearest(ways[0], {70, 3, 40});
  CHECK(Near(near.along, 70) && Near(near.aside, 3) && near.part == 1);

  RouteFollower on(ways);
  on.Start({10, 1, 0}, {1, 0, 0});
  CHECK(on.Line() == &ways[0] && Near(on.Left(), 190) && Near(on.Heading().x, 1));
  for (float x = 11; x <= 99; x += 1) on.Step({x, 1, 0}, {60, 0, 0}, false);
  CHECK(on.Line() == &ways[1] && Near(on.Left(), 100));
  for (float y = 1; y <= 20; y += 1) on.Step({101, y, 0}, {0, 60, 0}, static_cast<int>(y) % 10 == 0);  // the other way after all
  CHECK(on.Line() == &ways[2]);

  Race race(kNoRoute, 1.0 / 60.0);
  race.Start({}, {1, 0, 0}, 0.0);
  race.Step({}, {});
  CHECK(race.Phase() == RidePhase::Riding);  // and never ends

  const CourseRoute route{.ways = ways};
  Race real(route, 0.5);
  real.Start({0, 0, 0}, {1, 0, 0}, 1.0);
  CHECK(real.Phase() == RidePhase::Waiting && Near(static_cast<float>(real.Countdown()), 1));
  real.Step({0, 0, 0}, {});
  real.Step({0, 0, 0}, {});
  CHECK(real.Phase() == RidePhase::Riding && real.Time() == 0.0);
  float x = 0;
  while (x < 190) real.Step({x += 10, 0, 0}, {20, 0, 0});
  CHECK(real.Phase() == RidePhase::Riding && Near(real.Left(), 10) && Near(real.Done(), 0.95f));
  real.Step({150, 0, 0}, {-20, 0, 0});  // going back doesn't count
  CHECK(Near(real.Left(), 10));
  real.Step({230, 0, 0}, {20, 0, 0});  // 10 m to go and 40 m in half a second
  CHECK(real.Phase() == RidePhase::Finished && Near(static_cast<float>(real.Time()), 10.125f) && real.Left() == 0.0f);
  real.Step({240, 0, 0}, {20, 0, 0});
  CHECK(Near(static_cast<float>(real.Time()), 10.125f));

  CourseRoute bad = route;
  bad.ways[0].points.resize(1);
  CHECK(!ValidRoute(bad));
  bad = route;
  bad.ways[0].along[1] = 500;
  CHECK(!ValidRoute(bad));
}

SSX_TEST(LapsAreRiddenRound) {
  // Twice more round a circle of 400 m; the lap line is 300 m before the finish, which is where the round begins.
  CourseRoute route;
  RouteLine& round = route.ways.emplace_back();
  for (int i = 0; i <= 100; ++i) round.points.push_back({63.7f * std::cos(static_cast<float>(i) * 0.0628318f), 63.7f * std::sin(static_cast<float>(i) * 0.0628318f), 0});
  MeasureLine(round);
  for (float& along : round.along) along *= 400.0f / round.along.back();
  round.left = 400;
  route.laps = {.rounds = 2, .line = 300, .length = 400};
  CHECK(ValidRoute(route));
  Race race(route, 0.1);
  race.Start(PlaceAlong(round, 50), HeadingAlong(round, 50), 0.0);
  CHECK(std::abs(race.Whole() - 1150) < 0.1f);
  float gone = 50;
  i32 most = 0, changes = 0, last = LapsAfter(route.laps, race.Left());
  CHECK(last == 3);
  while (race.Phase() == RidePhase::Riding && gone < 3000) {
    const Vec3 heading = HeadingAlong(round, std::fmod(gone, 400.0f));
    race.Step(PlaceAlong(round, std::fmod(gone += 2, 400.0f)), heading * 20.0f);
    CHECK(race.Phase() == RidePhase::Finished || std::abs(race.Left() - (1200 - gone)) < 3.0f);
    const i32 laps = LapsAfter(route.laps, race.Left());
    most = std::max(most, laps), changes += laps != last, last = laps;
  }
  CHECK(race.Phase() == RidePhase::Finished && std::abs(gone - 1200) < 5.0f);
  CHECK(most == 3 && changes == 3 && last == 0);
  // Back and forth over the line is no lap.
  Race still(route, 0.1);
  still.Start(PlaceAlong(round, 90), HeadingAlong(round, 90), 0.0);
  for (int i = 0; i < 40; ++i) still.Step(PlaceAlong(round, i % 2 ? 105.0f : 95.0f), HeadingAlong(round, 100) * 20.0f);
  CHECK(still.Left() > 1000);
  // Nor is drifting back over it, slowly, and staying there.
  Race drifts(route, 0.1);
  drifts.Start(PlaceAlong(round, 90), HeadingAlong(round, 90), 0.0);
  for (int i = 0; i < 40; ++i) drifts.Step(PlaceAlong(round, 90.0f + 0.3f * static_cast<float>(i)), HeadingAlong(round, 95) * 3.0f);
  for (int i = 0; i < 40; ++i) drifts.Step(PlaceAlong(round, 101.7f - 0.1f * static_cast<float>(i)), HeadingAlong(round, 100) * -1.0f);
  CHECK(drifts.Left() > 1090);
  // Nor is crossing over on another way that is nearer for a moment.
  CourseRoute two = route;
  RouteLine& other = two.ways.emplace_back();
  other.points = {{1000, 0, 0}, {1000, 100, 0}}, other.left = 250;
  MeasureLine(other);
  Race wanders(two, 0.1);
  wanders.Start(PlaceAlong(round, 50), HeadingAlong(round, 50), 0.0);
  const float before = wanders.Left();
  for (int i = 0; i < 90; ++i) wanders.Step({1000, static_cast<float>(i), 0}, {0, 10, 0});
  for (int i = 0; i < 90; ++i) wanders.Step(PlaceAlong(round, 60), HeadingAlong(round, 60) * 5.0f);
  CHECK(wanders.Left() > before - 60);
  for (int i = 60; i < 110; ++i) wanders.Step(PlaceAlong(round, static_cast<float>(i)), HeadingAlong(round, static_cast<float>(i)) * 10.0f);
  CHECK(std::abs(wanders.Left() - 1091) < 3.0f);  // and the lap counts when they do cross it
  route.laps.length = std::nanf("");
  CHECK(!ValidRoute(route));
}

SSX_TEST(FiguresFollowTheirBones) {
  Figure figure;
  figure.intoBones = {{}, {.offset = {0, 0, -1}}};  // the second is a metre up
  figure.vertices = {{.position = {0, 0, 1}, .normal = {0, 0, 1}, .bones = {1, 0, 0}},
                     {.position = {1, 0, 0}, .normal = {0, 0, 1}, .bones = {0, 1, 0}, .shares = {0.5f, 0.5f, 0}},
                     {.position = {0, 1, 0}, .normal = {1, 0, 0}}};
  figure.indices = {0, 1, 2};
  figure.parts = {{.seeThrough = true, .indexCount = 3}};
  CHECK(ValidFigure(figure, nullptr));

  const Placement bones[] = {{.offset = {10, 0, 0}}, {.offset = {20, 0, 5}}};
  LightAround light;
  light.terms = {};
  light.terms[0] = {0.25f, 0.25f, 0.25f};
  light.terms[9] = {0.5f, 0, 0};  // from above
  CourseVertex posed[3];
  PoseFigure(figure, bones, {}, light, 1.0f, {0, 0, 100}, posed);
  CHECK(Near(posed[0].position.x, 20) && Near(posed[0].position.z, 5));
  CHECK(Near(posed[1].position.x, 16) && Near(posed[1].position.z, 2));
  CHECK_EQ(int(posed[0].colour[0]), 191);
  CHECK_EQ(int(posed[0].colour[1]), 64);
  CHECK_EQ(int(posed[2].colour[0]), 64);
  CHECK_EQ(int(posed[0].normal[3]), 0);  // faces the eye
  CHECK(posed[2].normal[3] > 100);       // edge on

  // Half of a shape that lifts the first vertex by two metres.
  figure.shapes = {{{{0, {0, 0, 2}}}}};
  const float half[] = {0.5f};
  PoseFigure(figure, bones, half, light, 1.0f, {0, 0, 100}, posed);
  CHECK(Near(posed[0].position.z, 6) && Near(posed[1].position.z, 2));

  std::string error;
  Figure bad = figure;
  bad.shapes[0].shifts[0].vertex = 3;
  CHECK(!ValidFigure(bad, nullptr));
  bad = figure;
  bad.vertices[0].bones[2] = 2;
  CHECK(!ValidFigure(bad, &error) && !error.empty());
  bad = figure;
  bad.indices[0] = 3;
  CHECK(!ValidFigure(bad, nullptr));
  bad = figure;
  bad.parts[0].texture = 0;
  CHECK(!ValidFigure(bad, nullptr));

  rhi::DeviceDesc desc;
  desc.backend = rhi::Backend::Null;
  const auto device = rhi::CreateDevice(desc);
  CourseRenderer renderer(*device);
  CHECK(renderer.Init());
  CHECK(renderer.SetCourse(SmallCourse()));
  CHECK_EQ(renderer.AddFigure(bad), -1);
  CHECK_EQ(renderer.AddFigure(figure), 0);

  // On its own, with something burning on it: pictures that aren't there are left out.
  FigurePicture picture(*device);
  CHECK(picture.Init());
  Image flame{.width = 2, .height = 2};
  flame.rgba.assign(16, 200);
  CHECK(picture.SetFigure(figure, std::vector<Image>{flame, {}}));
  picture.Resize({640, 480}, {320, 0, 320, 480});
  auto spray = std::make_shared<RiderSpray>();
  for (const i32 which : {0, 0, 1, 7, -1}) {
    spray->puffs.push_back({.picture = which, .radius = 0.5f, .blend = SpriteBlend::Add});
    spray->puffs.push_back({.picture = which, .radius = 0.5f, .blend = SpriteBlend::Alpha});
  }
  Standing::State state;
  state.bones.assign(figure.intoBones.size(), {});
  state.shapes.assign(figure.shapes.size(), 0.0f);
  state.spray = spray;
  rhi::CommandList* cl = device->BeginFrame();
  CHECK(cl != nullptr);
  if (cl) {
    picture.Draw(*cl, state);
    device->EndFrame();
  }
  CHECK(picture.SetFigure(figure));  // and without any
}

namespace {

// Files in an archive of the kind the game keeps them in.
std::vector<u8> TestArchive(const std::vector<std::pair<std::string, std::vector<u8>>>& files) {
  size_t offset = 16;
  for (const auto& [name, data] : files) offset += 8 + name.size() + 1;
  Blob big;
  big.Add({'B', 'I', 'G', 'F'});
  big.U32BE(8, static_cast<u32>(files.size()));
  big.U32BE(12, static_cast<u32>(offset));
  for (const auto& [name, data] : files) {
    const size_t at = big.bytes.size();
    big.U32BE(at, static_cast<u32>(offset));
    big.U32BE(at + 4, static_cast<u32>(data.size()));
    big.Add({name.begin(), name.end()});
    big.U8(big.bytes.size(), 0);
    offset += data.size();
  }
  for (const auto& [name, data] : files) big.Add(data);
  big.U32(4, static_cast<u32>(big.bytes.size()));
  return big.bytes;
}

// The world's index, with one section and a tree of one node, and a stream of `count` blocks of which the last has the tag ENDS.
std::vector<u8> TestWorld(u32 count) {
  Blob index, stream;
  index.U32(8, 1), index.U32(12, 1), index.U32(16, 0);
  const size_t node = (0x50 + 0x58 + 15) & ~size_t{15};
  for (const size_t at : {size_t{0x50}, size_t{0x54}, size_t{0x58}}) index.U32(node + at, 0xFFFFFFFF);
  index.U32(node + 0x5C, 0);
  for (u32 i = 0; i < count; ++i) {
    stream.Add(i + 1 < count ? std::vector<u8>{'M', 'O', 'R', 'E'} : std::vector<u8>{'E', 'N', 'D', 'S'});
    stream.U32(stream.bytes.size(), 16);
    stream.U32(stream.bytes.size(), i), stream.U32(stream.bytes.size(), 0);
  }
  return TestArchive({{"data/worlds/bam.sdb", index.bytes}, {"data/worlds/bam.ssb", stream.bytes}, {"data/worlds/other.bin", {1, 2, 3}}});
}

}  // namespace

// What a race rides into is read beside it: nothing waits unless it says so, and nothing comes in another order.
SSX_TEST(TheWorldIsReadAhead) {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ssx_test_world_stream";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir / "DATA" / "WORLDS");
  const std::string big = (dir / "DATA" / "WORLDS" / "BAM.BIG").string();
  constexpr u32 kBlocks = 100, kEnds = 0x53444E45;  // more than are read ahead at once
  const std::vector<u8> bytes = TestWorld(kBlocks);
  CHECK(platform::WriteFile(big, {reinterpret_cast<const char*>(bytes.data()), bytes.size()}));
  {
    ssx3::WorldStream world;
    std::string why;
    CHECK(world.Open(big, &why));
    const auto number = [](const u8* block) { return block[8] | u32{block[9]} << 8; };
    CHECK(world.Ended() && !world.Next() && world.Queue("|data/worlds/none.ssb", 0, kEnds) == 0);
    world.Hurry(true);
    CHECK(world.Queue("|data/worlds/bam.ssb", 0, kEnds) == 1);
    for (u32 i = 0; i < kBlocks; ++i) {
      CHECK(!world.Ended());
      const u8* block = world.Next();
      CHECK(block && number(block) == i);
    }
    CHECK(world.Ended() && !world.Next());
    // Another begun before the first is done: only its own blocks come.
    for (u32 from = 0; from < 40; ++from) {
      CHECK(world.Queue("|data/worlds/bam.ssb", from * 16, kEnds) == 1);
      const u8* block = world.Next();
      CHECK(block && number(block) == from);
    }
    world.Cancel();
    CHECK(world.Ended() && !world.Next());
    // Without hurry, it comes when it has been read.
    world.Hurry(false);
    CHECK(world.Queue("|data/worlds/bam.ssb", 0, kEnds) == 1);
    u32 seen = 0;
    for (int tries = 0; tries < 5000 && !world.Ended(); ++tries) {
      if (const u8* block = world.Next()) CHECK(number(block) == seen++);
      else std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK_EQ(seen, kBlocks);
    // A stream that breaks off ends there.
    world.Hurry(true);
    CHECK(world.Queue("|data/worlds/bam.ssb", kBlocks * 16 - 4, kEnds) == 1 && !world.Next() && world.Ended());
    const int later = world.LoadLater("|data/worlds/other.bin");
    CHECK(later != 0 && world.Ready(later) && world.LoadLater("|data/worlds/none.bin") == 0);
    CHECK(world.Queue("|data/worlds/bam.ssb", 0, kEnds) == 1);  // left while it reads
  }
  // With all of the stream in memory it is the same, and what is given is what counts, not the file; but another world's
  // (it has another length) isn't taken.
  const std::vector<u8> stream(bytes.end() - 3 - kBlocks * 16, bytes.end() - 3);  // before other.bin's
  for (const bool own : {true, false}) {
    auto held = std::make_shared<std::vector<u8>>(stream);
    (*held)[8] = 0xAB;
    if (!own) held->pop_back();
    ssx3::WorldStream world;
    std::string why;
    world.Hold(held);
    CHECK(world.Open(big, &why));
    world.Hurry(true);
    CHECK(world.Queue("|data/worlds/bam.ssb", 0, kEnds) == 1);
    for (u32 i = 0; i < kBlocks; ++i) {
      const u8* block = world.Next();
      CHECK(block && (block[8] | u32{block[9]} << 8) == (own && i == 0 ? 0xABu : i));
    }
    CHECK(world.Ended() && !world.Next());
    CHECK(world.Queue("|data/worlds/bam.ssb", kBlocks * 16 - 4, kEnds) == 1 && !world.Next() && world.Ended());
  }
  std::filesystem::remove_all(dir);
}

SSX_TEST(AHeldWorldReadsTheSame) {
  std::vector<std::pair<std::string, std::vector<TestResource>>> sections = SmallWorld();
  const TestInstall install(TestWorld(sections));
  const std::string big = (install.dir / "DATA/WORLDS/BAM.BIG").string();
  ssx3::WorldFile file, held;
  std::string error;
  CHECK(file.Open(big, &error) && held.Open(big, &error));
  CHECK(!file.Held() && held.Hold() && held.Held());
  for (const std::string& name : file.SectionNames()) {
    std::vector<ssx3::WorldResource> a, b;
    CHECK(file.ReadSection(name, a, &error) && held.ReadSection(name, b, &error));
    CHECK(!a.empty());
    CHECK_EQ(a.size(), b.size());
    for (size_t i = 0; i < a.size(); ++i) CHECK(a[i].type == b[i].type && a[i].id == b[i].id && a[i].data == b[i].data);
  }
  // One that breaks off is refused as well, never read past its end.
  std::vector<u8> cut = TestWorld(sections);
  cut.resize(cut.size() - 40);
  const TestInstall broken(cut);
  ssx3::WorldFile odd;
  if (odd.Open((broken.dir / "DATA/WORLDS/BAM.BIG").string(), &error)) {
    odd.Hold();
    bool all = true;
    for (const std::string& name : odd.SectionNames()) {
      std::vector<ssx3::WorldResource> found;
      all = odd.ReadSection(name, found, &error) && all;
    }
    CHECK(!all);
  }
}

namespace {

void TestText(Blob& b, size_t at, const std::string& text) {
  for (size_t i = 0; i <= text.size(); ++i) b.U8(at + i, i < text.size() ? static_cast<u8>(text[i]) : 0u);
}

// A model of one triangle on its first bone, and the others that hang from it.
struct TestBone {
  const char* name;
  u32 parent;
  Vec3 from;
};
std::vector<u8> TestRiderModel(u32 part, const std::vector<TestBone>& hangs) {
  Blob d;
  TestText(d, 0, "suit");
  const size_t count = hangs.size(), bones = 0x20, groups = bones + count * 0x50, tracks = groups + 0x20, keys = groups + 0x30, refs = groups + 0x40, ids = groups + 0x50,
               weights = groups + 0x60, parts = groups + 0x70, packets = groups + 0x80;
  for (size_t i = 0; i < count; ++i) {
    const size_t at = bones + i * 0x50;
    TestText(d, at, hangs[i].name);
    d.U16(at + 16, i == 0 ? 0xFFFF : part);
    d.U16(at + 18, i == 0 ? 0xFFFF : hangs[i].parent);
    d.U16(at + 22, static_cast<u32>(i));  // mirrored it is the same
    d.U16(at + 20, i == 0 ? 3 : 0);  // an animation moves and turns the first
    for (u32 k = 0; k < 4; ++k) d.U8(at + 24 + k, k);
    d.V3(at + 32, hangs[i].from.x, hangs[i].from.y, hangs[i].from.z);
    d.F32(at + 60, 1);
    d.V3(at + 64, 1, 1, 1);
  }
  d.U32(groups, 1);
  d.U32(groups + 12, 1);
  d.U32(groups + 16, static_cast<u32>(tracks));
  d.U32(tracks, static_cast<u32>(keys));
  d.U32(tracks + 4, 1);
  d.U32(keys, static_cast<u32>(packets));
  d.U32(refs, 1);
  d.U32(refs + 4, static_cast<u32>(ids));
  d.U32(weights, 1);
  d.U32(weights + 4, static_cast<u32>(parts));
  d.U16(parts, 100);
  d.U8(parts + 3, part);
  // One transfer: the header, then texture places, normals and positions, then go.
  Blob p(16);
  const auto unpack = [&](u32 command, u32 address, u32 number) { p.U32(p.bytes.size(), command << 24 | number << 16 | address); };
  unpack(0x6C, 0, 3);
  const size_t head = p.bytes.size();
  p.Grow(head + 48);
  p.U32(head + 16, 1);
  p.U32(head + 28, 3);
  p.U32(head + 32, 3);
  unpack(0x6D, 1, 3);
  for (int i = 0; i < 3; ++i) {
    const size_t at = p.bytes.size();
    p.U16(at, i == 1 ? 4096 : 0);
    p.U16(at + 4, 0x11);
    p.Grow(at + 8);
  }
  unpack(0x69, 2, 3);
  for (int i = 0; i < 3; ++i) {
    const size_t at = p.bytes.size();
    p.U16(at + 4, 32767);
  }
  p.Align(4);
  unpack(0x68, 3, 3);
  for (int i = 0; i < 3; ++i) p.V3(p.bytes.size(), i == 1 ? 50.0f : 0.0f, i == 2 ? 50.0f : 0.0f, 0);
  p.U32(p.bytes.size(), 0x14u << 24);
  p.Align(16);
  p.U32(0, 7u << 28 | static_cast<u32>(p.bytes.size() / 16 - 1));
  d.Grow(packets);
  d.Add(p.bytes);

  Blob m(12 + 0x60);
  m.U16(4, 1);
  m.U16(6, 12);
  m.U32(8, 12 + 0x60);
  TestText(m, 12, "piece_H");
  const size_t h = 12;
  m.U32(h + 0x14, static_cast<u32>(d.bytes.size()));
  m.U32(h + 0x18, static_cast<u32>(bones));
  m.U32(h + 0x20, static_cast<u32>(groups));
  m.U32(h + 0x30, static_cast<u32>(refs));
  m.U32(h + 0x34, static_cast<u32>(weights));
  for (const size_t at : {0x44, 0x46, 0x48}) m.U16(h + at, 1);
  m.U16(h + 0x4A, static_cast<u32>(count));
  m.U8(h + 0x52, part);
  m.Add(d.bytes);
  return m.bytes;
}

// One animation, "RNORM_FWD_CYC": the hips 80 cm up, the board where the rider is, both upright.
std::vector<u8> TestClips() {
  Blob b(16);
  const size_t chunks = 16 + 20, channels = chunks + 2 * 8;
  b.U16(2, 1);
  b.U32(4, static_cast<u32>(chunks));
  b.U32(12, static_cast<u32>(channels));
  b.U32(16, 97705971);  // the name's hash
  b.U16(16 + 8, 2);
  b.U16(16 + 10, 1);
  b.U16(16 + 12, 31);
  b.U16(16 + 14, 31);
  b.Grow(channels);
  for (u32 part = 0; part < 2; ++part) {
    const size_t at = b.bytes.size() - channels;
    b.U32(chunks + part * 8, static_cast<u32>(at));
    b.U8(chunks + part * 8 + 4, part);
    b.U16(chunks + part * 8 + 6, 31);
    b.Add({6, 0, 0, 0});
    if (part != 0) continue;
    b.U8(b.bytes.size() - 2, 0x10);  // the third channel is a constant
    b.Add({0x00, 0xA0, 0x42});       // 80.0
  }
  return b.bytes;
}

void WriteTestFile(const std::filesystem::path& path, const std::vector<u8>& data) {
  std::filesystem::create_directories(path.parent_path());
  CHECK(platform::WriteFile(path.string(), std::string_view(reinterpret_cast<const char*>(data.data()), data.size())));
}

struct TestRider {
  std::vector<u8> outfits, models, clips;

  // `closeUps`: with heads and hands too, both those for riding (parts 4 and 7) and the finer ones (5, 6 and 8).
  explicit TestRider(u32 who = 4, bool closeUps = false) {  // Zoe
    const std::vector<u32> more = closeUps ? std::vector<u32>{4, 5, 6, 7, 8} : std::vector<u32>{};
    const u32 count = 3 + static_cast<u32>(more.size());
    Blob t;
    t.U32(4, count);
    const size_t pieces = 8;
    Blob names;
    const auto name = [&](const std::string& text) {
      const size_t at = names.bytes.size();
      TestText(names, at, text);
      return static_cast<u32>(at + 1);
    };
    for (u32 i = 0; i < count; ++i) {  // the third costs something, so nobody has it yet
      const size_t at = pieces + i * 56;
      t.U8(at, who);
      t.U8(at + 3, 255);
      t.U16(at + 4, i + 1);
      t.U16(at + 6, 0xFFFF);
      t.U16(at + 14, i != 2 ? 0xFFFF : 500);
      t.U32(at + 24, name("piece_H"));
      t.U32(at + 40, name("data/char/mdlps2.big|" + (i > 2 ? "part" + std::to_string(more[i - 3]) : std::string(i == 1 ? "board" : "body")) + ".mpf"));
      t.Grow(at + 56);
    }
    t.Grow(t.bytes.size() + 12 + 4);  // no rules
    t.Add(names.bytes);
    outfits = t.bytes;
    // The bones that riding needs.
    const std::vector<TestBone> body{{"hips", 0, {}}, {"lowerspine", 0, {0, 0, 5}}, {"middlespine", 1, {0, 0, 10}}, {"head", 2, {0, 0, 30}},
                                     {"bicepleft", 2, {0, 20, 15}}, {"forearmleft", 4, {0, 10, -15}}, {"handleft", 5, {0, 5, -15}},
                                     {"bicepright", 2, {0, -20, 15}}, {"forearmright", 7, {0, -10, -15}}, {"handright", 8, {0, -5, -15}},
                                     {"thighleft", 0, {0, 15, 0}}, {"shinleft", 10, {40, 0, 0}}, {"footleft", 11, {40, 0, 0}},
                                     {"thighright", 0, {0, -15, 0}}, {"shinright", 13, {40, 0, 0}}, {"footright", 14, {40, 0, 0}}};
    std::vector<std::pair<std::string, std::vector<u8>>> parts{{"body.mpf", TestRiderModel(0, body)}, {"board.mpf", TestRiderModel(1, {{"board_rootg", 0, {}}, {"board_childg", 0, {0, 0, 10}}})}};
    for (const u32 id : more) parts.emplace_back("part" + std::to_string(id) + ".mpf", TestRiderModel(id, {{"extra", 0, {}}}));
    models = TestArchive(parts);
    clips = TestArchive({{"data/char/basic.afl", TestClips()}, {"data/char/fe.afl", TestClips()}});
  }
  void Write(const std::filesystem::path& install) const {
    WriteTestFile(install / "DATA/CHAR/BOLTPS2.DAT", outfits);
    WriteTestFile(install / "DATA/CHAR/MDLPS2.BIG", models);
    WriteTestFile(install / "DATA/CHAR/ANM.BIG", clips);
    WriteTestFile(install / "SLUS_207.72", TestProgram());
  }
};

}  // namespace

namespace {

// An outfit table with made-up pieces: two hats, of which one is always worn, and a hood that takes hats off.
struct TestClothes {
  struct Made {
    u32 id, parent, weight, flags;
    const char* name;
    u32 cost = 100;
  };
  static std::vector<u8> Table() {
    const std::vector<Made> made{{1, 0xFFFF, 0, 0x20, "Heads"}, {10, 1, 500, 0x15, "Cap", 0xFFFF}, {11, 1, 700, 0x15, "Helmet"},
                                 {12, 0xFFFF, 300, 0x14, "Hood"}, {13, 0xFFFF, 3000, 0x14, "Wardrobe"},
                                 {3, 0xFFFF, 0, 0x20, "Boards"}, {30, 0xFFFF, 0, 0x20, "Special"}, {31, 0xFFFF, 0, 0x20, "Rare"}, {32, 0xFFFF, 0, 0x20, "Round"}};
    Blob t, names;
    t.U32(4, static_cast<u32>(made.size()));
    const auto name = [&](const std::string& text) {
      const size_t at = names.bytes.size();
      TestText(names, at, text);
      return static_cast<u32>(at + 1);
    };
    for (size_t i = 0; i < made.size(); ++i) {
      const size_t at = 8 + i * 56;
      const Made& m = made[i];
      t.U8(at + 3, 255);
      t.U8(at + 0x11, m.id == 12 ? 5 : 255);  // the hood smokes, on the board (place 25)
      t.U8(at + 0x12, m.id == 12 ? 25 : 255);
      t.U8(at + 0x13, 255);
      t.U16(at + 4, m.id);
      t.U16(at + 6, m.parent);
      t.U16(at + 8, m.id == 10 || m.id == 11 ? 1 : m.id == 30 ? 3 : m.id == 31 ? 30 : m.id == 32 ? 32 : 0xFFFF);  // the round list is in itself
      t.U16(at + 12, m.weight);
      t.U16(at + 14, m.cost);
      t.U32(at + 20, name(m.name));
      t.U32(at + 40, name("a.big|" + std::string(m.name)));
      t.U32(at + 52, m.flags);
      t.Grow(at + 56);
    }
    // With the helmet on, the hood comes off.
    const size_t rules = t.bytes.size();
    t.U32(rules, 1);
    t.U8(rules + 4 + 1, 1);
    t.U16(rules + 4 + 2, 11);
    t.U16(rules + 4 + 6, 0xFFFF);
    t.U16(rules + 4 + 10, 12);
    t.Grow(rules + 4 + 12);
    t.U32(t.bytes.size(), 0);
    const size_t usual = t.bytes.size();  // under the heads the cap is worn when nothing else is
    t.U32(usual, 1);
    t.U16(usual + 4 + 4, 1);
    t.U16(usual + 4 + 6, 10);
    t.U32(t.bytes.size(), 0);
    t.Add(names.bytes);
    return t.bytes;
  }
};

}  // namespace

SSX_TEST(Ssx3ClothesFollowTheGamesRules) {
  using online::ssx3::Clothes;
  const std::vector<u8> table = TestClothes::Table();
  Clothes c(table, 0);
  const auto worn = [&](i32 id) { return c.Find(id) && c.Find(id)->worn; };
  CHECK(c.HasChoice() && worn(10) && !worn(11) && !worn(12));
  CHECK(c.ListsIn(3) == (std::vector<i32>{30, 31}) && c.ListsIn(32).empty() && c.ListsIn(1).empty());
  CHECK(c.Text().empty());
  CHECK(c.Files().effects.empty());
  CHECK(c.Wear(12, true) && worn(12));
  const std::vector<online::ssx3::OutfitFiles::Effect> smoke{{5, {25, -1}, 12}};
  CHECK(c.Files().effects == smoke);
  CHECK_EQ(c.Text(), "+12");
  CHECK(c.Wear(11, true) && worn(11) && !worn(10) && !worn(12));  // one hat at a time, and no hood with it
  CHECK_EQ(c.Text(), "-10+11");
  Clothes same(table, 0);
  CHECK(same.Read("-10+11+999") && same.Text() == "-10+11");  // what isn't known is left out
  CHECK(c.Wear(11, false) && worn(10));  // never without
  CHECK(c.Wear(10, false) && worn(10));
  CHECK(!c.Wear(999, true));
  CHECK(same.Read("+13-10+11") && same.Text() == "-10+11+13");  // as much at once as they like, whatever it weighs on a PS2
  CHECK(same.Read("-10+11"));
  CHECK(!same.Read("12") && !same.Read("+") && !same.Read("+12 ") && !same.Read("<script>"));
  CHECK_EQ(c.Files().models.size(), 1u);
  CHECK(!Clothes(table, 12).HasChoice());

  u32 random = 7;
  for (int round = 0; round < 200; ++round) {  // a damaged one may look wrong, and no more than that
    std::vector<u8> bad = table;
    for (int i = 0; i < 6; ++i) {
      random = random * 1664525 + 1013904223;
      bad[(random >> 8) % bad.size()] = static_cast<u8>(random >> 3);
    }
    if (round % 5 == 0) bad.resize(bad.size() / 2);
    Clothes odd(bad, 0);
    for (const i32 id : {10, 11, 12, 13}) odd.Wear(id, true);
    Clothes(bad, 0).Read(odd.Text());
    (void)odd.Files();
  }
}

SSX_TEST(Ssx3RidersStandWithTheirFinerHeads) {
  const TestInstall install(TestWorld(SmallWorld()));
  TestRider(4, true).Write(install.dir);
  const auto content = online::ssx3::MakeOnlineContent(install.dir.string());
  std::string error;
  Character riding, standing;
  CHECK(content->LoadCharacter("ssx3/rider/zoe", "", riding, &error));
  CHECK_EQ(riding.figure.indices.size(), 4u * 3);  // the body, the board, the head and the hands
  const auto stands = LoadStanding(*content, "ssx3/rider/zoe", "", standing, &error);
  CHECK(stands != nullptr);
  if (!stands) return;
  CHECK_EQ(standing.figure.indices.size(), 5u * 3);  // and eyes
  stands->Step({}, 1.0f / 60.0f);
  CHECK_EQ(stands->Now().bones.size(), standing.figure.intoBones.size());
  // Who has none stands as they ride.
  TestRider().Write(install.dir);
  CHECK(LoadStanding(*content, "ssx3/rider/zoe", "", standing, &error) != nullptr);
  CHECK_EQ(standing.figure.indices.size(), 2u * 3);
}

SSX_TEST(Ssx3RidersAreReadAndRide) {
  const TestInstall install(TestWorld(SmallWorld()));
  TestRider files;
  files.Write(install.dir);
  const auto content = online::ssx3::MakeOnlineContent(install.dir.string());
  std::string error;
  Character zoe;
  CHECK(content->LoadCharacter("", "", zoe, &error));  // who picks nobody gets her
  CHECK_EQ(zoe.id, "ssx3/rider/zoe");
  CHECK_EQ(zoe.figure.intoBones.size(), 18u);
  CHECK_EQ(zoe.figure.indices.size(), 6u);
  CHECK(zoe.figure.vertices.size() == 6 && Near(zoe.figure.vertices[1].position.x, 0.5f) && Near(zoe.figure.vertices[1].uv.x, 1.0f));
  CHECK(zoe.moves != nullptr);
  if (!zoe.moves) return;

  // The hips ride 80 cm above the board.
  Course course;
  CHECK(content->LoadCourse("ssx3/course/ARA1", course, &error));
  const Ground ground(course.ground, {}, {}, {}, {});
  const auto rider = online::ssx3::MakeOnlineStyle()->NewRider(ground, kNoRoute, zoe.moves, {5, 5, 0}, {1, 0, 0});
  const RiderState& state = rider->State();
  CHECK_EQ(state.bones.size(), 18u);
  const Ground hill(Slope(40, 11, 0.3f));
  const auto straight = online::ssx3::MakeOnlineStyle()->NewRider(hill, kNoRoute, zoe.moves, {5, 165, 0}, {1, 0, 0});
  for (int i = 0; i < 300; ++i) straight->Step(Hold{});
  const std::vector<Placement>& bones = straight->State().bones;
  if (bones.size() == 18) CHECK(Near(Length(bones[0].offset - bones[16].offset), 0.8f, 0.05f));
  for (int i = 0; i < 900; ++i) rider->Step(Hold{.x = i % 200 < 100 ? 1.0f : -1.0f, .y = i % 300 < 150 ? 1.0f : -1.0f, .jump = i % 90 < 40});
  for (const Placement& bone : rider->State().bones) CHECK(std::isfinite(bone.offset.x) && std::isfinite(bone.y.y));

  CHECK(!content->LoadCharacter("ssx3/rider/nobody", "", zoe, &error) && !error.empty());
  CHECK(!content->LoadCharacter("tricky/rider/zoe", "", zoe, &error));

  // A modified disc can have files by themselves instead of in an archive, and say so in its table.
  TestRider loose = files;
  for (const char* name : {"body.mpf", "board.mpf"}) {
    const std::string before = std::string("data/char/mdlps2.big|") + name, after = std::string("data/char/mdlps2/") + name;
    const auto at = std::search(loose.outfits.begin(), loose.outfits.end(), before.begin(), before.end());
    CHECK(at != loose.outfits.end());
    if (at == loose.outfits.end()) return;
    std::fill(std::copy(after.begin(), after.end(), at), at + static_cast<std::ptrdiff_t>(before.size()), u8{0});
  }
  loose.Write(install.dir);
  CHECK(!content->LoadCharacter("ssx3/rider/zoe", "", zoe, &error));
  std::vector<games::common::BigMember> members;
  CHECK(games::common::ReadBigArchive(files.models, members));
  for (const games::common::BigMember& m : members) {
    const auto data = games::common::BigMemberData(files.models, m);
    WriteTestFile(install.dir / "DATA/CHAR/MDLPS2" / (m.path == "body.mpf" ? "BODY.MPF" : "BOARD.MPF"), {data.begin(), data.end()});
  }
  CHECK(content->LoadCharacter("ssx3/rider/zoe", "", zoe, &error));

  // Damaged files are refused or look wrong, and no more than that.
  u32 random = 1;
  for (int round = 0; round < 60; ++round) {
    TestRider bad = files;
    std::vector<u8>& one = round % 3 == 0 ? bad.outfits : round % 3 == 1 ? bad.models : bad.clips;
    for (int i = 0; i < 4; ++i) {
      random = random * 1664525 + 1013904223;
      one[(random >> 8) % one.size()] = static_cast<u8>(random >> 3);
    }
    if (round % 4 == 0) one.resize(one.size() * 2 / 3);
    bad.Write(install.dir);
    Character character;
    if (!content->LoadCharacter("ssx3/rider/zoe", "", character, nullptr)) continue;
    CHECK(ValidFigure(character.figure, nullptr));
    const auto odd = online::ssx3::MakeOnlineStyle()->NewRider(ground, kNoRoute, character.moves, {5, 5, 0}, {1, 0, 0});
    for (int i = 0; i < 30; ++i) odd->Step(Hold{.x = 1.0f});
  }
}

// DATA/SCRIPTS/SCDAT.BIG with one scene of the gondola: Zoe's, at a place of the cabin and turned.
std::vector<u8> TestScenes(u32 clip = 0, const std::string& who = "zoe") {
  Blob names, script(40);
  TestText(names, 0, "other\\scene");
  TestText(names, names.bytes.size(), "transport\\gond_inair_" + who);
  script.U16(0, 40);  // the actor
  script.U8(2, 9);
  script.U8(3, 5);
  for (u32 channel = 0; channel < 9; ++channel) {
    const size_t at = script.bytes.size();
    const u32 size = channel == 0 ? 32 : channel < 3 ? 4 : 24;
    script.U16(at + 2, size);
    script.Grow(at + 4 + size);
    if (channel == 0) script.U16(at + 4, 1), script.U32(at + 4 + 12, clip);
    if (channel >= 3) script.F32(at + 4 + 20, channel == 3 ? 81.0f : channel == 4 ? 50.0f : channel == 5 ? -606.0f : channel == 8 ? 90.0f : 0.0f);
  }
  const std::vector<u8> scene = TestArchive({{"scr00000001.isb", script.bytes}, {"anm00000001.afl", TestClips()}});
  return TestArchive({{"data/scripts/scmasterdbg.dat", names.bytes}, {"data/scripts/00000001.big", scene}});
}

// An install can have a folder with its files in place of an archive, no longer packed: everything read is the same.
SSX_TEST(Ssx3ReadsFoldersInPlaceOfArchives) {
  const TestInstall install(TestWorld(SmallWorld()));
  TestRider files;
  files.clips = TestArchive({{"data/char/basic.afl", games::common::RefPackCompress(TestClips())}, {"data/char/fe.afl", games::common::RefPackCompress(TestClips())}});
  files.Write(install.dir);
  WriteTestFile(install.dir / "DATA/SCRIPTS/SCDAT.BIG", TestScenes());

  struct Read {
    Course course;
    Character zoe;
    std::vector<online::Vec3> bones;
    size_t ways = 0;
  };
  const auto read = [&] {
    Read out;
    const auto content = online::ssx3::MakeOnlineContent(install.dir.string());
    std::string error;
    CHECK(content->LoadCourse("ssx3/course/ARA1", out.course, &error));
    CHECK(content->LoadCharacter("ssx3/rider/zoe", "", out.zoe, &error));
    if (auto standing = content->Stand(out.zoe, &error)) {
      out.ways = standing->Ways().size();
      standing->Step({.waits = true, .way = 0}, 0.1f);
      for (const Placement& bone : standing->Now().bones) out.bones.push_back(bone.offset);
    }
    return out;
  };
  const Read archives = read();
  CHECK(archives.ways == 2 && !archives.bones.empty() && archives.zoe.moves != nullptr);
  CHECK(!archives.course.ground.empty());

  for (const std::string name : {"DATA/WORLDS/BAM", "DATA/CHAR/MDLPS2", "DATA/CHAR/ANM", "DATA/SCRIPTS/SCDAT"}) {
    std::vector<u8> big;
    std::vector<games::common::BigMember> members;
    CHECK(platform::ReadFile((install.dir / (name + ".BIG")).string(), big) && games::common::ReadBigArchive(big, members));
    for (const games::common::BigMember& m : members) {
      const auto stored = games::common::BigMemberData(big, m);
      std::vector<u8> bytes(stored.begin(), stored.end()), unpacked;
      if (games::common::IsRefPack(bytes) && games::common::RefPackDecompress(bytes, unpacked)) bytes = unpacked;
      std::string path = m.path;
      std::replace(path.begin(), path.end(), '\\', '/');
      WriteTestFile(install.dir / name / path, bytes);
    }
    std::filesystem::remove(install.dir / (name + ".BIG"));
  }
  const Read folders = read();
  CHECK(folders.course.ground.size() == archives.course.ground.size() && folders.course.textures.size() == archives.course.textures.size());
  CHECK(folders.zoe.figure.vertices.size() == archives.zoe.figure.vertices.size() && folders.zoe.moves != nullptr);
  CHECK_EQ(folders.ways, archives.ways);
  CHECK_EQ(folders.bones.size(), archives.bones.size());
  for (size_t i = 0; i < std::min(folders.bones.size(), archives.bones.size()); ++i) CHECK(online::Length(folders.bones[i] - archives.bones[i]) == 0.0f);

  // Without either there is nothing to read, and an error that says so.
  std::filesystem::remove_all(install.dir / "DATA/WORLDS/BAM");
  Course course;
  std::string error;
  CHECK(!online::ssx3::MakeOnlineContent(install.dir.string())->LoadCourse("ssx3/course/ARA1", course, &error) && !error.empty());
}

// The gondola's ride: the height and roll of the scene's camera and its sounds, checked.
SSX_TEST(Ssx3GondolaRideIsTheScenes) {
  const auto channel = [](Blob& script, std::vector<std::array<float, 5>> keys) {  // first frame and curve
    const size_t at = script.bytes.size();
    script.Grow(at + 8 + keys.size() * 20);
    script.U16(at + 2, static_cast<u32>(4 + keys.size() * 20)), script.U16(at + 4, static_cast<u32>(keys.size()));
    for (size_t k = 0; k < keys.size(); ++k) {
      const size_t key = at + 8 + k * 20;
      script.U16(key, 20), script.U16(key + 2, static_cast<u32>(keys[k][0]));
      for (size_t i = 0; i < 4; ++i) script.F32(key + 4 + i * 4, keys[k][i + 1]);
    }
  };
  const auto scenes = [&](u32 length) {
    Blob names, script(0x2C + 0x2C);
    TestText(names, 0, "other\\scene");
    TestText(names, names.bytes.size(), "transport\\gond_inair_moby");
    script.U16(0x2C, 0x2C), script.U8(0x2C + 2, 10), script.U8(0x2C + 3, 0), script.U32(0x2C + 4, length);
    for (int c = 0; c < 10; ++c) {
      if (c == 2) channel(script, {{0, 0, 0, 1, -500}, {10, 0, 0, 0, -500}});  // up by 1 cm a frame, for ten
      else if (c == 6) channel(script, {{0, 0, 0, 0, 90}});
      else channel(script, {{0, 0, 0, 0, 0}});
    }
    const std::vector<u8> scene = TestArchive({{"scr00000001.isb", script.bytes}});
    return TestArchive({{"data/scripts/scmasterdbg.dat", names.bytes}, {"data/scripts/00000001.big", scene}});
  };
  const TestInstall install(TestWorld(SmallWorld()));
  CHECK(online::ssx3::GondolaRide(install.dir.string()).moments.empty());
  WriteTestFile(install.dir / "DATA/SCRIPTS/SCDAT.BIG", scenes(120));
  const online::WaitingRoom::Ride ride = online::ssx3::GondolaRide(install.dir.string());
  CHECK(Near(ride.seconds, 2.0f) && ride.moments.size() == 120 && ride.sounds.empty());
  if (ride.moments.size() != 120) return;
  CHECK(ride.moments[0].up == 0.0f && ride.moments[5].up > ride.moments[1].up && ride.moments[1].up > 0.0f && ride.moments[50].up == 0.0f);
  CHECK(ride.moments[7].roll > 0.0f && ride.moments[7].roll < 1.5707963f);  // calmer than the scene's
  WriteTestFile(install.dir / "DATA/SCRIPTS/SCDAT.BIG", scenes(4000000000u));
  CHECK(online::ssx3::GondolaRide(install.dir.string()).moments.empty());
  u32 random = 1;
  for (int round = 0; round < 60; ++round) {
    std::vector<u8> bad = scenes(120);
    for (int i = 0; i < 4; ++i) {
      random = random * 1664525 + 1013904223;
      bad[(random >> 8) % bad.size()] = static_cast<u8>(random >> 3);
    }
    WriteTestFile(install.dir / "DATA/SCRIPTS/SCDAT.BIG", bad);
    const online::WaitingRoom::Ride damaged = online::ssx3::GondolaRide(install.dir.string());
    for (const auto& m : damaged.moments) CHECK(std::isfinite(m.up) && std::isfinite(m.roll));
  }

  // A camera that rolls leans to its right.
  online::CameraView view{.yaw = 0.0f};
  view.roll = 0.1f;
  CHECK(view.Right().z < 0.0f && std::abs(online::Dot(view.Right(), view.Forward())) < 1e-5f);
}

// Riders wait in the gondola as the game's own scenes have them there, at either end of it. Without those they stand.
SSX_TEST(Ssx3RidersWaitInTheGondola) {
  const TestInstall install(TestWorld(SmallWorld()));
  TestRider files;
  files.clips = TestArchive({{"data/char/basic.afl", TestClips()}, {"data/char/fe.afl", TestClips()}});
  files.Write(install.dir);
  const auto content = online::ssx3::MakeOnlineContent(install.dir.string());
  std::string error;
  online::WaitingRoom room;
  CHECK(!content->LoadWaitingRoom("ssx3/course/ARA1", room, &error) && !error.empty());  // this world has no gondola
  Character zoe;
  CHECK(content->LoadCharacter("ssx3/rider/zoe", "", zoe, &error));

  auto standing = content->Stand(zoe, &error);
  CHECK(standing != nullptr);
  if (!standing) return;
  CHECK(standing->Ways().empty());
  standing->Step({.waits = true}, 0.1f);
  CHECK(std::abs(standing->Now().bones[0].offset.x) < 0.3f && std::abs(standing->Now().bones[0].offset.y) < 0.3f);

  WriteTestFile(install.dir / "DATA/SCRIPTS/SCDAT.BIG", TestScenes());
  standing = content->Stand(zoe, &error);
  CHECK(standing && standing->Ways().size() == 2);
  if (!standing || standing->Ways().size() != 2) return;
  std::array<online::Vec3, 2> hips;
  for (int way = 0; way < 2; ++way) {
    standing->Step({.waits = true, .way = way}, 0.1f);
    hips[static_cast<size_t>(way)] = standing->Now().bones[0].offset;
    const auto& takes = standing->Ways()[static_cast<size_t>(way)];
    const online::Vec3 at = hips[static_cast<size_t>(way)];
    CHECK(at.x > takes.low.x && at.x < takes.high.x && at.y > takes.low.y && at.y < takes.high.y);
  }
  CHECK(hips[0].x > 0.3f && hips[0].y > 0.4f);  // 40 cm and 50 cm from the middle, or a little more in our larger cabin
  CHECK(Near(hips[1].x, -hips[0].x) && Near(hips[1].y, -hips[0].y) && Near(hips[1].z, hips[0].z));

  // Zoe has a use for her board, others are seen without; and a scene around the outside takes nobody's room.
  const auto away = [](const online::Standing& on) {
    const auto bones = on.Now().bones;
    return std::any_of(bones.begin(), bones.end(), [](const auto& b) { return online::Length(b.offset) > 50.0f; });
  };
  standing->Step({.waits = true, .way = 0}, 0.1f);
  CHECK(!away(*standing));
  Character psymon;
  TestRider others(8);
  others.clips = files.clips;
  others.Write(install.dir);
  CHECK(content->LoadCharacter("ssx3/rider/psymon", "", psymon, &error));
  WriteTestFile(install.dir / "DATA/SCRIPTS/SCDAT.BIG", TestScenes(0, "psymon"));
  standing = content->Stand(psymon, &error);
  CHECK(standing && standing->Ways().size() == 2 && standing->Ways()[0].outside);
  if (standing && !standing->Ways().empty()) {
    for (int i = 0; i < 20; ++i) standing->Step({.waits = true, .way = 0}, 0.3f);
    CHECK(std::isfinite(standing->Now().bones[0].offset.x) && away(*standing));
  }
  files.Write(install.dir);

  // Damaged scenes are left out, and no more than that.
  WriteTestFile(install.dir / "DATA/SCRIPTS/SCDAT.BIG", TestScenes(7));
  standing = content->Stand(zoe, &error);
  CHECK(standing && standing->Ways().empty());
  u32 random = 1;
  for (int round = 0; round < 40; ++round) {
    std::vector<u8> bad = TestScenes();
    for (int i = 0; i < 4; ++i) {
      random = random * 1664525 + 1013904223;
      bad[(random >> 8) % bad.size()] = static_cast<u8>(random >> 3);
    }
    if (round % 4 == 0) bad.resize(bad.size() * 2 / 3);
    WriteTestFile(install.dir / "DATA/SCRIPTS/SCDAT.BIG", bad);
    standing = content->Stand(zoe, nullptr);
    CHECK(standing != nullptr);
    if (standing) standing->Step({.waits = true, .way = standing->Ways().empty() ? -1 : 0}, 0.1f);
  }
}

// The best runs: ten of each course and kind, in order, and a damaged file loses only the lines it can't read.
SSX_TEST(OnlineKeepsBestRuns) {
  using ssx::online::BestRun;
  using ssx::online::EventKind;
  using ssx::online::Records;
  Records records;
  CHECK(records.Add({"g/course/a", "g/rider/x", EventKind::Race, 62.5, 0, "g", 1000}) == 0u);
  CHECK(records.Add({"g/course/a", "g/rider/y", EventKind::Race, 61.0, 0, "g", 2000}) == 0u);
  CHECK(records.Add({"g/course/b", "g/rider/y", EventKind::Race, 90.0, 0, "g"}) == 0u);
  CHECK(records.Add({"g/course/a", "g/rider/y", EventKind::Slopestyle, 80.0, 4000, "g"}) == 0u);
  CHECK(records.Add({"g/course/a", "g/rider/x", EventKind::Slopestyle, 85.0, 9000, "g"}) == 0u);
  CHECK(records.Add({"g/course/a", "g/rider/x", EventKind::Race, 70.0, 0, "g"}) == 2u);
  CHECK(records.Add({"g/course/a", "g/rider/x", EventKind::Race, 95.0, 0, "h"}) == 0u);  // another game's way of riding
  for (int i = 0; i < 12; ++i) records.Add({"g/course/a", "g/rider/z", EventKind::Race, 65.0 + i * 0.1, 0, "g"});
  const auto race = records.Best("g/course/a", EventKind::Race, "g");
  CHECK(race.size() == Records::kKept && race[0].time == 61.0 && race[0].when == 2000 && race[1].time == 62.5 && race.back().time < 70.0);
  CHECK(records.Best("g/course/a", EventKind::Race, "h").size() == 1);
  CHECK(!records.Add({"g/course/a", "g/rider/x", EventKind::Race, 80.0, 0, "g"}));
  CHECK(records.Best("g/course/a", EventKind::Slopestyle, "g")[0].points == 9000);
  CHECK(!records.Add({"bad id", "g/rider/x", EventKind::Race, 1.0, 0, "g"}) && !records.Add({"g/course/a", "g/rider/x", EventKind::Race, -1.0, 0, "g"}));
  CHECK(!records.Add({"g/course/a", "g/rider/x", EventKind::Race, 1.0, 0, ""}));

  Records again;
  again.Read(records.Write() + "nonsense\ng/course/c Race g/rider/x notanumber 0\ng/course/c downhill g/rider/x 100 0\ng/course/c Race g/rider/x 100 0 g\n"
                               "g/course/c Race g/rider/x 100 0 g yesterday\n\xff\xfe\n");
  CHECK(again.All() == records.All());

  // Files from before runs said which game was played.
  Records older("h");
  older.Read("g/course/a Race g/rider/x 61000 0\ng/course/a Race h/rider/x 62000 0\nh/course/a Race g/rider/x 63000 0\n");
  CHECK(older.All().size() == 3 && older.Best("g/course/a", EventKind::Race, "g").size() == 1);
  CHECK(older.Best("g/course/a", EventKind::Race, "h").size() == 1 && older.Best("h/course/a", EventKind::Race, "h").size() == 1);
}
