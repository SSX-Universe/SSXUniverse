// SSX Online: the course type, its renderer on the Null backend (which asserts on RHI misuse), the free camera, and
// SSX 3's content reader on a small world made up here.
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/ssx3/online/content.h"
#include "ssx/online/content.h"
#include "ssx/online/course_renderer.h"
#include "ssx/online/free_camera.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "test_framework.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <string>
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
  CHECK(broken([](Course& c) { c.textures[0].rgba.pop_back(); }));
  CHECK(broken([](Course& c) { c.world.parts[0].material = 3; }));
  CHECK(broken([](Course& c) { c.world.parts[0].firstIndex = 0xFFFFFFFF; }));
  CHECK(broken([](Course& c) { c.world.parts[0].indexCount = 4; }));
  CHECK(broken([](Course& c) { c.sky.indices[2] = 3; }));
  CHECK(broken([](Course& c) { c.fog = {.values = {{}}, .width = 1, .height = 1, .cells = {1}}; }));
  CHECK(broken([](Course& c) { c.glow = {.values = {{}}, .width = 1, .height = 1, .cells = {1}}; }));
  CHECK(broken([](Course& c) { c.tint = {.values = {{}}, .width = 1, .height = 1, .cells = {1}}; }));
  CHECK(broken([](Course& c) { c.fog = {.values = {{}}, .width = 2, .height = 1, .cells = {0}}; }));
  CHECK(broken([](Course& c) { c.fog = {.values = {{.nearDistance = 5, .farDistance = 5}}, .width = 1, .height = 1, .cells = {0}}; }));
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

SSX_TEST(ContentIdsNameTheirGame) {
  CHECK_EQ(ContentGame("ssx3/course/ARA1"), "ssx3");
  CHECK_EQ(ContentGame("ssx3"), "");
  CHECK_EQ(ContentGame(""), "");
  CHECK_EQ(games::ssx3::OnlineCourseId("ARA1"), "ssx3/course/ARA1");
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
    renderer.Prepare(*cl, {}, {0, 0, 320, 180}, 0.016f);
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
  CHECK(renderer.SetCourse(course));  // another in its place
  frame();
  course.materials.clear();
  CHECK(!renderer.SetCourse(course));
  frame();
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
  s.Grow(0xA0);
  return s.bytes;
}

// No paths, one checkpoint and three starts: a practice one, the second rider's and the first rider's.
std::vector<u8> TestPaths() {
  Blob p;
  p.U32(12, 1);
  size_t at = 24;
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
  std::filesystem::path dir = std::filesystem::temp_directory_path() / "ssx_online_test";
  explicit TestInstall(const std::vector<u8>& world) {
    std::filesystem::create_directories(dir / "DATA" / "WORLDS");
    std::FILE* f = nullptr;
#ifdef _MSC_VER
    fopen_s(&f, (dir / "DATA" / "WORLDS" / "BAM.BIG").string().c_str(), "wb");
#else
    f = std::fopen((dir / "DATA" / "WORLDS" / "BAM.BIG").string().c_str(), "wb");
#endif
    CHECK(f != nullptr);
    if (!f) return;
    std::fwrite(world.data(), 1, world.size(), f);
    std::fclose(f);
  }
  ~TestInstall() {
    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
  }
};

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
        {16, Id(0), TestScripts()}}},
      {"ARA1_B", {{9, 8 << 8 | 0xFF, TestTexture(1, 2, 3, 64)}}},
      {"BRA2", {{9, 9 << 8 | 0xFF, TestTexture(1, 2, 3, 64)}}},
      {"ASKY", {{9, 10 << 8 | 0xFF, TestTexture(4, 5, 6, 128)}}},
  };
}

SSX_TEST(Ssx3CourseLoadsFromItsWorld) {
  const TestInstall install(TestWorld(SmallWorld()));
  const auto content = games::ssx3::MakeOnlineContent(install.dir.string());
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
  const CourseVertex& corner = course.world.vertices[course.world.indices[model.firstIndex + 1]];
  CHECK(Near(corner.position.x, 21) && Near(corner.position.y, 0));
  CHECK(corner.colour[0] == 64 && corner.colour[3] == kLightOne);

  CHECK(Near(course.start.x, 3) && Near(course.startDirection.y, -1));
  CHECK(ValidCourse(course, &error));
}

SSX_TEST(Ssx3CourseRefusesWhatItCannotRead) {
  Course course;
  std::string error;
  const auto refuses = [&](const std::vector<u8>& world, const char* id) {
    const TestInstall install(world);
    error.clear();
    return !games::ssx3::MakeOnlineContent(install.dir.string())->LoadCourse(id, course, &error) && !error.empty();
  };
  const std::vector<u8> good = TestWorld(SmallWorld());
  CHECK(refuses(good, "ssx3/course/NOPE"));
  CHECK(refuses(good, "other/course/ARA1"));
  CHECK(refuses(good, ""));
  CHECK(refuses(good, "ssx3/course/BRA2"));  // no sky for its peak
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
      if (games::ssx3::MakeOnlineContent(install.dir.string())->LoadCourse("ssx3/course/ARA1", course, &error)) CHECK(ValidCourse(course));
    }
  }
}

}  // namespace
