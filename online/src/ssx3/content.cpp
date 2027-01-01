// SSX 3's courses for SSX Online: the world file's resources turned into an online::Course.
//
// Ported from SSX-Library by GlitcherOG (GPL-3.0, third_party/SSX-Library), in
// SSX-Library/FileHandlers/LevelFiles/SSX3PS2/SSB3Data/:
//   WorldPatch.cs, WorldMaterial.cs, WorldMDR.cs, WorldInstance.cs, WorldSSH.cs, WorldAIP.cs (record layouts)
// and from the SSX 3 decomp and its port, which say how the game draws them:
//   render/beziercache.cpp (patches), world/ps2chunkresolve.cpp (a model's chains), world/wscriptcache.cpp (which objects
//   can be seen), world/chunkresolve.h, object/instancenode.h, worldpainter/quadtree.cpp, worldpainterquery.cpp and wpingamedata.h (painted areas),
//   main/sectionman.cpp (which sections a course is), path/pathsys.cpp (starts), games/ssx3/port/game/graphics_model.cpp
//   (packets and material flags),
//   graphics_3d.cpp (what the glow and tint settings do), visualfx/lensfx.cpp, sunfx.cpp, fog.cpp, snowfall.cpp,
//   object/effectmodifier.cpp and render/particle.cpp (halos, sun, clouds, snow, particles), object/splinemodifier.cpp,
//   keyframeanim.cpp, flagnode.cpp and uvscrollmodifier.cpp (what moves).
#include "ssx/core/same_math.h"
#include "../more_boards.h"
#include "../outfit_paint.h"
#include "ssx/online/ssx3/content.h"

#include "at_once.h"
#include "bytes.h"
#include "effect_textures.h"
#include "loading.h"
#include "riders.h"
#include "scripts.h"
#include "solids.h"
#include "stage.h"
#include "things.h"
#include "outside.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/shown_pictures.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/online/ssx3/world_file.h"
#include "ssx/online/course_build.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <unordered_map>

namespace ssx::online::ssx3 {
namespace {

using online::Course;
using online::CourseBlend;
using online::CourseMaterial;
using online::CourseMesh;
using online::CourseMotion;
using online::CourseVertex;
using online::kLightOne;
using online::MaterialIndex;
using online::PartCentre;
using online::Placement;
using online::Vec3;
using online::WidenAlpha;

constexpr float kMetres = 0.01f;  // the game's unit is a centimetre
constexpr float kTicksPerSecond = 60.0f;
constexpr float kMostGlitter = 4.0f;   // glints in the snow: the most a course asks for, which ours are a part of
constexpr float kHalfScreen = 224.0f;  // half the height of its picture, which its flat sizes are measured on
constexpr std::string_view kCoursePrefix = "ssx3/course/", kRiderPrefix = "ssx3/rider/", kBoardPrefix = "ssx3/board/", kMountain = "MOUNTAIN";
constexpr int kWholeMountain = 4;  // after the three peaks, in LoadPeak
constexpr std::string_view kUsualRider = "zoe";

// A matrix as the game keeps it: a point is a row vector, so the last row moves it. The offset comes out in metres.
Placement ReadPlacement(const Bytes& d, size_t at) { return {d.V3(at), d.V3(at + 16), d.V3(at + 32), d.V3(at + 48) * kMetres}; }

// The kinds of ground are the game's own list (eSurfaceType), which the online engine's follows.
online::GroundKind KindOf(u32 surface, online::GroundKind otherwise) {
  return surface < static_cast<u32>(online::GroundKind::Count) ? static_cast<online::GroundKind>(surface) : otherwise;
}

// The flags' texture clamping, the same for patches and materials.
void SetClamp(u32 flags, CourseMaterial& m) {
  m.clampU = (flags & 0x80000) != 0;
  m.clampV = (flags & 0x100000) != 0;
}

// --- Textures ---

// A texture's or light map's record: a 128-byte header, the pixels, then for indexed ones a second header and the
// palette. Alpha comes out as the console has it, 128 for 1.0.
games::common::RawShape StoredTexture(const std::vector<u8>& data) {
  constexpr size_t kHeader = 0x80;
  const Bytes d(data);
  games::common::RawShape shape;
  shape.format = d.U8(0);
  shape.width = d.U16(4);
  shape.height = d.U16(6);
  shape.swizzled = true;
  shape.pixels = d.From(kHeader);
  if (shape.format == 1 || shape.format == 2) {
    shape.palette = d.From(size_t{d.U24(1)} + kHeader);
    shape.paletteSwizzled = shape.format == 2;
  }
  return shape;
}
bool DecodeTexture(const std::vector<u8>& data, Image& out, std::string* error) {
  if (!games::common::DecodeRawShape(StoredTexture(data), out, error)) return false;
  games::common::ShowDetail(out, true);
  return true;
}

// Textures by the number the records use, added to the course once.
struct TextureList {
  std::unordered_map<u32, i32> index;

  // Those of `type` among the resources go to the end of `images`, in their order.
  void Add(const std::vector<WorldResource>& resources, WorldResourceType type, std::vector<Image>& images) {
    struct Found {
      u32 number;
      const std::vector<u8>* data;
      Image image;
      bool good = false;
      std::string why;
    };
    std::vector<Found> found;
    for (const WorldResource& r : resources) {
      if (r.type != type) continue;
      const u32 number = r.id >> 8;  // without the section: textures are numbered over the whole mountain
      if (index.try_emplace(number, -1).second) found.push_back({number, &r.data, {}, false, {}});  // the pieces a course is streamed in repeat those they share
    }
    AtOnce(found.size(), [&](size_t i) {
      Found& f = found[i];
      f.good = DecodeTexture(*f.data, f.image, &f.why);
      if (f.good && type != WorldResourceType::LightMap) WidenAlpha(f.image);  // a light map keeps the console's scale, which is also the engine's
    });
    for (Found& f : found) {
      if (!f.good) {
        log::Warn("SSX 3: texture {} is left out: {}", f.number, f.why);
        continue;
      }
      index[f.number] = static_cast<i32>(images.size());
      images.push_back(std::move(f.image));
    }
  }
  i32 Find(i32 number) const {
    const auto found = number < 0 ? index.end() : index.find(static_cast<u32>(number));
    return found == index.end() ? -1 : found->second;
  }
};

// --- The surface ---

// How much light a spot of a light map lets through, 0 to 1 as riders take it: from a tenth lit to not quite half is all the
// way from shade to sun (cRenderStateMan::calculatePatchColour and calculateIrradianceBlend, for snow of the usual colour).
float SunThrough(const Image& map, Vec2 at) {
  constexpr float kSnow = 0.45f, kShade = 0.1f, kSun = 0.45f, kCurve = 0.6f;
  const auto pixel = [](float v, u32 size) { return std::min(static_cast<u32>(std::clamp(v, 0.0f, 1.0f) * static_cast<float>(size)), size - 1); };
  const u8* p = &map.rgba[(size_t{pixel(at.y, map.height)} * map.width + pixel(at.x, map.width)) * 4];
  const float taken = (static_cast<float>(p[0]) * 0.299f + static_cast<float>(p[1]) * 0.587f + static_cast<float>(p[2]) * 0.114f) / 255.0f;
  const float lit = std::max(1.0f - taken / kSnow, 0.0f) * static_cast<float>(p[3]) / static_cast<float>(kLightOne);
  return std::pow(std::clamp((lit - kShade) / (kSun - kShade), 0.0f, 1.0f), kCurve);
}

// The usual colour of a texture: the middle of spots spread over it.
Vec3 UsualColour(const Image& image) {
  constexpr u32 kSpots = 8;
  Vec3 sum;
  for (u32 y = 0; y < kSpots; ++y) {
    for (u32 x = 0; x < kSpots; ++x) {
      const u8* p = &image.rgba[(size_t{(2 * y + 1) * image.height / (2 * kSpots)} * image.width + (2 * x + 1) * image.width / (2 * kSpots)) * 4];
      sum = sum + Vec3{static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
    }
  }
  return sum * (1.0f / (255.0f * kSpots * kSpots));
}

// The colour of ground in its light (cRenderStateMan::calculatePatchColour), twice as bright, as what is thrown up from it has it.
std::array<u8, 3> LitColour(Vec3 base, const Image& map, Vec2 at) {
  constexpr Vec3 kScale{0.55f, 0.535f, 0.55f};
  const auto pixel = [](float v, u32 size) { return std::min(static_cast<u32>(std::clamp(v, 0.0f, 1.0f) * static_cast<float>(size)), size - 1); };
  const u8* p = &map.rgba[(size_t{pixel(at.y, map.height)} * map.width + pixel(at.x, map.width)) * 4];
  const float scale = static_cast<float>(p[3]) / static_cast<float>(kLightOne) * 2.0f * 255.0f;
  const auto lit = [&](float own, u8 taken, float part) { return static_cast<u8>(std::clamp((own - static_cast<float>(taken) / 255.0f) * part * scale, 0.0f, 255.0f)); };
  return {lit(base.x, p[0], kScale.x), lit(base.y, p[1], kScale.y), lit(base.z, p[2], kScale.z)};
}

void AddPatch(const std::vector<u8>& data, const TextureList& textures, const TextureList& lightMaps, i32 glint, Course& course) {
  const Bytes d(data);
  if (d.Size() < 0x1A8) return;
  CourseMaterial material;
  material.texture = textures.Find(d.I16(0x1A0));
  material.lightMap = lightMaps.Find(d.I16(0x1A2));
  const u32 flags = d.U32(0xC);
  SetClamp(flags, material);
  if ((flags & 0x600000) != 0) {
    const i32 own = textures.Find(d.I16(0x1A4));
    material.reflection = own >= 0 ? own : glint;
    material.reflects = material.reflection >= 0 ? online::CourseReflection::Ground : online::CourseReflection::None;
    material.reflectsByAlpha = (flags & 0x400000) != 0;
  }

  const Vec2 lightStart(d.F32(0x10), d.F32(0x14)), lightSize(d.F32(0x18), d.F32(0x1C));
  std::array<Vec2, 4> uv;
  for (size_t i = 0; i < 4; ++i) uv[i] = Vec2(d.F32(0x20 + i * 8), d.F32(0x24 + i * 8));
  std::array<Vec3, 16> rows;  // the control points already multiplied by the cubic basis
  for (size_t i = 0; i < 16; ++i) rows[i] = d.V3(0x40 + i * 16);

  // What riders ride on: the same curve, where the game lets them (TerrainCallback::intersectpatch).
  const u32 surface = static_cast<u16>(d.I16(0x8)), use = static_cast<u16>(d.I16(0xA));
  if ((use & 1) != 0) {
    online::GroundPatch ground{.resets = (use & 2) != 0, .landing = (use & 8) != 0, .boosts = (use & 0x10) != 0, .lip = (use & 0x20) != 0};
    for (size_t i = 0; i < 16; ++i) ground.c[i] = rows[i] * kMetres;
    ground.kind = KindOf(surface, online::GroundKind::PackedSnow);
    if (material.lightMap >= 0) {
      const Image& map = course.lightMaps[static_cast<size_t>(material.lightMap)];
      const bool textured = material.texture >= 0 && !course.textures[static_cast<size_t>(material.texture)].Empty();
      const Vec3 base = textured ? UsualColour(course.textures[static_cast<size_t>(material.texture)]) : Vec3{1, 1, 1};
      for (size_t i = 0; i < ground.sun.size() && !map.Empty(); ++i) {
        const float u = (static_cast<float>(i % 4) + 0.5f) / 4.0f, v = (static_cast<float>(i / 4) + 0.5f) / 4.0f;
        const Vec2 at(lightStart.x + lightSize.x * u, lightStart.y + lightSize.y * v);
        ground.sun[i] = static_cast<u8>(SunThrough(map, at) * 255.0f);
        ground.colour[i] = LitColour(base, map, at);
      }
    }
    course.ground.push_back(ground);
  }

  std::array<Vec3, 16> curve;
  for (size_t i = 0; i < 16; ++i) curve[i] = rows[i] * kMetres;
  const CourseMesh& mesh = course.world;
  const u32 first = static_cast<u32>(mesh.vertices.size());
  online::AddPatchMesh(course.world, curve, uv, lightStart, lightSize, MaterialIndex(course, material));

  // Grains that glint, 12 cm above the snow (the game's cPS2BezierMan::DrawSparkles and the microprogram behind it). The
  // game's own random numbers start from the patch, so that they stay where they are; so do these.
  if ((flags & 0x800000) == 0) return;
  Vec3 low = mesh.vertices[first].position, high = low;
  for (size_t v = first; v < mesh.vertices.size(); ++v) {
    const Vec3 p = mesh.vertices[v].position;
    low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
    high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
  }
  const Vec3 size = high - low;
  const float wanted = Dot(size, size) * (8.0f / 300.0f) * kMostGlitter;
  if (!(wanted > 0.0f)) return;
  online::CourseGlints group{(low + high) * 0.5f, Length(size) * 0.5f, static_cast<u32>(course.glints.size()),
                             static_cast<u32>(std::min(wanted, 4096.0f))};
  u32 state = first * 2654435761u + 1;
  const auto random = [&state] {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return static_cast<float>(state & 0xFFFFFF) / 16777216.0f;
  };
  for (u32 k = 0; k < group.count; ++k) {
    const float u = random(), v = random();
    std::array<Vec3, 4> partial;
    for (size_t q = 0; q < 4; ++q) partial[q] = rows[4 * q] * (u * u * u) + rows[4 * q + 1] * (u * u) + rows[4 * q + 2] * u + rows[4 * q + 3];
    const Vec3 place = (partial[0] * (v * v * v) + partial[1] * (v * v) + partial[2] * v + partial[3]) * kMetres + Vec3{0, 0, 0.12f};
    course.glints.push_back({place, {random() - 0.5f, random() - 0.5f, random() - 0.5f}});
  }
  course.glintGroups.push_back(group);
}

// --- Models ---

struct Batch {
  struct Point {
    Vec3 position;  // -1 to 1, in the model's scale
    Vec2 uv;
    Vec3 normal{0, 0, 1};
    u32 colour = 0x8000 | 16 | 16 << 5 | 16 << 10;  // 5-5-5-1, 16 for 1.0
  };
  std::vector<Point> points;
  std::vector<u32> strips;  // lengths
};

// The packets a model is drawn with, as far as they carry its shape: the console's vector unit unpacks them into its
// memory, and each batch is a header, the strips' lengths, texture coordinates and positions, then (from the standing
// model's own data) a colour for each vertex.
class PacketReader {
public:
  std::vector<Batch> batches;

  // Normals that are sent apart from their batch.
  void ReadNormals(const Bytes& d, size_t at, size_t size, size_t batch) {
    if (batch >= batches.size()) return;
    normalsFor_ = &batches[batch];
    Read(d, at, size);
    normalsFor_ = nullptr;
  }

  void Read(const Bytes& d, size_t at, size_t size) {
    const size_t end = at + size;
    while (at + 4 <= end && d.Has(at, 4)) {
      const u32 code = d.U32(at);
      at += 4;
      const u32 command = (code >> 24) & 0x7F;
      const u32 count = ((code >> 16) & 0xFF) != 0 ? (code >> 16) & 0xFF : 256;
      if (command >= 0x60) {  // unpack: `parts` components of 32, 16 or 8 bits, or one packed 16-bit colour
        const u32 parts = ((command >> 2) & 3) + 1, width = command & 3;
        const size_t each = width == 3 ? 2 : parts * (size_t{4} >> width);
        const size_t bytes = (each * count + 3) & ~size_t{3};
        if (at + bytes > end || !d.Has(at, bytes)) return;
        Unpack(d, at, parts, width, count);
        at += bytes;
      } else if (command == 0x30 || command == 0x31) {
        at += 16;
      } else if (command == 0x20) {
        at += 4;
      } else if (command == 0x50 || command == 0x51) {
        at += size_t{(code & 0xFFFF) != 0 ? code & 0xFFFF : 0x10000} * 16;
      } else if (command == 0x4A) {
        at += size_t{count} * 8;
      }
    }
  }

private:
  void Unpack(const Bytes& d, size_t at, u32 parts, u32 width, u32 count) {
    const auto vectors = [&](std::vector<Batch::Point>& points, Vec3 Batch::Point::* to) {
      for (size_t i = 0; i < std::min<size_t>(count, points.size()); ++i) {
        const auto part = [&](size_t k) { return static_cast<float>(d.I16(at + i * 6 + k * 2)) / 32767.0f; };
        points[i].*to = {part(0), part(1), part(2)};
      }
    };
    if (normalsFor_) {
      if (parts == 3 && width == 1) vectors(normalsFor_->points, &Batch::Point::normal);
      return;
    }
    if (parts == 4 && width == 0) {  // the header
      batches.emplace_back();
      const u32 points = d.U32(at + 24);
      batches.back().points.resize(points <= 256 ? points : 0);
      hasPositions_ = false;
      return;
    }
    if (batches.empty()) return;
    Batch& b = batches.back();
    const size_t n = std::min<size_t>(count, b.points.size());
    if (parts == 2 && width == 2) {
      for (size_t i = 0; i < count; ++i) b.strips.push_back(d.U8(at + i * 2));
    } else if (parts == 2 && width == 1) {
      for (size_t i = 0; i < n; ++i) {
        b.points[i].uv = Vec2(static_cast<float>(d.I16(at + i * 4)) / 4096.0f, static_cast<float>(d.I16(at + i * 4 + 2)) / 4096.0f);
      }
    } else if (parts == 3 && width == 1) {
      vectors(b.points, hasPositions_ ? &Batch::Point::normal : &Batch::Point::position);
      hasPositions_ = true;
    } else if (parts == 4 && width == 3) {
      for (size_t i = 0; i < n; ++i) b.points[i].colour = d.U16(at + i * 2);
    }
  }
  bool hasPositions_ = false;
  Batch* normalsFor_ = nullptr;
};

// The packets one standing model draws a material with. The chain is a list of references: the first of each pair is
// in the model (its shape), the second in the standing model's own data (its baked light). A pair marked by its top
// bit is for a reflection, and is followed by normals.
std::vector<Batch> ReadChain(const Bytes& model, size_t modelPackets, const Bytes& instance, size_t instancePackets, size_t context) {
  PacketReader reader;
  size_t at = instancePackets + context;
  const auto tagKind = [&](size_t tagAt) { return (instance.U32(tagAt) >> 28) & 7; };
  const auto read = [&](const Bytes& from, size_t packets) {
    const size_t size = size_t{instance.U16(at)} * 16;
    const size_t address = packets + (instance.U32(at + 4) & 0x7FFFFFFF);
    reader.Read(instance, at + 8, 8);
    if (from.Has(address, size)) reader.Read(from, address, size);
    at += 16;
  };
  constexpr u32 kReference = 3;
  while (instance.Has(at, 32) && tagKind(at) == kReference) {
    const bool reflects = (instance.U32(at + 4) & 0x80000000) != 0;
    read(model, modelPackets);
    read(instance, instancePackets);
    if (!reflects) continue;
    const auto normals = [&](size_t batch) {
      const size_t size = size_t{instance.U16(at)} * 16, address = modelPackets + (instance.U32(at + 4) & 0x7FFFFFFF);
      if (model.Has(address, size)) reader.ReadNormals(model, address, size, batch);
      at += 16;
    };
    if (tagKind(at + 16) != kReference) {  // only its normals are left
      normals(reader.batches.size() - 1);
      break;
    }
    const size_t first = reader.batches.size() - 1;
    read(model, modelPackets);  // the pair's other half, then both halves' normals
    read(instance, instancePackets);
    normals(first);
    normals(reader.batches.size() - 1);
  }
  return std::move(reader.batches);
}

struct MaterialRecord {
  i32 texture = -1;
  i32 reflection = -1;
  u32 flags = 0;
};

// What a material's flags ask for, as the game's renderer reads them (RenderModel).
CourseMaterial ModelMaterial(const MaterialRecord& record, bool blended, bool glows, bool shiny, const TextureList& textures) {
  constexpr float kOneAlpha = 128.0f;
  CourseMaterial m;
  m.texture = textures.Find(record.texture);
  SetClamp(record.flags, m);
  const u32 kind = record.flags & 0x660000;
  if (glows) {
    m.blend = CourseBlend::Add;
    m.alphaCutoff = 0x14 / kOneAlpha;
  } else if (blended || (kind != 0 && kind != 0x200000 && kind != 0x600000 && kind != 0x20000)) {
    m.blend = CourseBlend::Alpha;
    m.hides = true;
    m.alphaCutoff = 0x14 / kOneAlpha;
  } else if (kind == 0x20000) {
    m.blend = CourseBlend::Cutout;
    m.alphaCutoff = 0x5C / kOneAlpha;
  } else if (kind == 0x200000) {
    m.alphaCutoff = 0x14 / kOneAlpha;
  }
  if (shiny && (kind == 0x200000 || kind == 0x600000)) {
    m.reflection = textures.Find(record.reflection);
    m.reflects = m.reflection >= 0 ? online::CourseReflection::Around : online::CourseReflection::None;
    m.reflectsByAlpha = kind == 0x600000;
  }
  return m;
}

struct Records {
  std::unordered_map<u32, MaterialRecord> materials;
  std::unordered_map<u32, const std::vector<u8>*> models;
  std::unordered_map<u32, i32> paths;  // in Course::paths
  std::unordered_map<u32, const std::vector<u8>*> solids;  // the shapes to bump into
  SceneScripts scripts;
  i32 crowd = -1;  // the flipbook of people who cheer, in Course::flipbooks
};

constexpr u32 kMaxMeshes = 256;
constexpr float kRadians = 3.14159265f / 180.0f;
constexpr float kFrame = 1.0f / 30.0f;     // the unit of scripts' animation times
constexpr float kKmh = 1.0f / 3.6f;

// Where a piece of a model belongs: in a motion's space, or the course's.
struct Spot {
  i32 motion = -1;
  Placement place;
};

// An animation's curves: a place and three angles, each a constant or cubic pieces.
bool ReadCurves(const Bytes& d, size_t at, float size, CourseMotion& out) {
  if (!d.Has(at, 0x24)) return false;
  const u32 mask = d.U32(at + 0x18), count = d.U32(at + 0x1C);
  const size_t channels = d.U32(at + 0x20);
  u32 next = 0;
  for (u32 k = 0; k < 6; ++k) {
    // Angles are kept in degrees and the other way round.
    const float unit = k < 3 ? size * kMetres : -kRadians;
    online::CourseCurve& curve = out.curves[k];
    curve.constant = d.F32(at + size_t{k} * 4) * unit;
    if ((mask >> k & 1) == 0 || next >= count) continue;
    const size_t channel = d.U32(channels + size_t{next++} * 4);
    const u32 pieces = d.U32(channel);
    const size_t first = d.U32(channel + 4);
    if (!d.Has(first, size_t{pieces} * 0x18)) continue;
    for (u32 i = 0; i < pieces; ++i) {
      const size_t p = first + size_t{i} * 0x18;
      curve.pieces.push_back({{d.F32(p) * unit, d.F32(p + 4) * unit, d.F32(p + 8) * unit, d.F32(p + 12) * unit}, d.F32(p + 16), d.F32(p + 20)});
    }
  }
  return true;
}

// A number from 0 to 1 that is an object's own, where the game would take a random one.
float OwnPart(u32 object) { return static_cast<float>((object * 2654435761u) >> 16) / 65535.0f; }

i32 AddMotion(Course& course, CourseMotion motion) {
  course.motions.push_back(std::move(motion));
  return static_cast<i32>(course.motions.size() - 1);
}

// --- What hangs in the air ---

// The game's effect pictures by their numbers, as scripts name them (its effect texture table).
constexpr const char* kEffectNames[] = {"part", "ftr0", "ftr1", "ftr2", "fog0", "spry", "impt", "nois", "sfal", "ftr3", "ftr4", "spla",
                                        "ftr5", "star", "tmb1", "tmb2", "tmb3", "tmb4", "tmb5", "tmb6", "tmb7", "tmb8", "sprk", "exlm",
                                        "ospk", "brth", "spx0", "spx1", "spx2", "spx3", "spx4", "spx5", "spx6", "mnav", "ftr7", "ftr8",
                                        "ftr9", "blha", "bsha", "gcha", "orha", "rdha", "whha"};
static_assert(std::size(kEffectNames) == kEffects);

i32 EffectNumber(i32 number, EffectTextures& effects, Course& course) {
  return number >= 0 && static_cast<size_t>(number) < std::size(kEffectNames) ? effects.Find(kEffectNames[number], course) : -1;
}

// The light around a lamp.
void AddLampHalo(const std::vector<u8>& data, EffectTextures& effects, Course& course) {
  const Bytes d(data);
  const u32 kind = d.U32(0xC) & 0x70;
  online::CourseHalo halo;
  halo.radius = (kind == 0x10 ? 180.0f : kind == 0x20 ? 100.0f : kind == 0x40 ? 350.0f : 0.0f) * kMetres;
  if (!(halo.radius > 0.0f) || !d.Has(0, 0x28)) return;
  halo.texture = effects.Find(kind == 0x20 ? "mhal" : "shal", course);
  halo.colour = online::Normalised(d.V3(0x10));
  halo.place = d.V3(0x1C) * kMetres;
  halo.strength = 2.0f;  // the game draws each twice
  halo.glare = true;
  if (halo.texture >= 0) course.halos.push_back(halo);
}

// A lamp that lights riders (world/chunkresolve.cpp, cIrradiance::AddLight). Lights of the whole course are in its lighting
// sets, and those with the flag left out here only light what stands around (cOverlapList::gettyped).
void AddLamp(const std::vector<u8>& data, Course& course) {
  constexpr u32 kSpot = 1, kPoint = 2, kNotRiders = 0x100;
  constexpr float kFurthest = 50.0f, kFades = 0.75f;  // m; only lamps that would reach further fade
  const Bytes d(data);
  if (!d.Has(0, 0x68) || (d.U32(0xC) & kNotRiders) != 0) return;
  const u32 type = d.U32(0x10);
  if (type != kSpot && type != kPoint) return;
  online::CourseLamp lamp;
  lamp.place = d.V3(0x38) * kMetres;
  lamp.colour = d.V3(0x20);
  lamp.strength = d.F32(0x14);
  lamp.reach = std::min(d.F32(0x1C) * kMetres, kFurthest);
  lamp.fadesFrom = lamp.reach < kFurthest ? lamp.reach : kFurthest * kFades;
  lamp.falloff = std::min(d.U8(0x64), u8{3});
  if (type == kSpot) {
    lamp.direction = online::Normalised(d.V3(0x2C));
    lamp.inner = d.F32(0x5C);
    lamp.outer = d.F32(0x60);
    lamp.narrowing = std::min(d.U8(0x65), u8{64});
  }
  if (lamp.reach > 0.0f && lamp.strength > 0.0f) course.lamps.push_back(lamp);
}

// A cloud: balls of fog in the shape of a model, standing somewhere.
void AddCloud(const std::vector<u8>& data, const std::unordered_map<u32, const std::vector<u8>*>& models, EffectTextures& effects, Course& course) {
  const Bytes d(data);
  const auto found = models.find(d.U32(0x64));
  if (found == models.end()) return;
  const Bytes model(*found->second);
  const Placement stands = ReadPlacement(d, 0x10);
  const size_t mesh = model.U32(size_t{model.U32(0x8)} + 4);
  if (model.U32(0x4) == 0 || mesh == 0 || !model.Has(mesh, 0x24)) return;
  const u32 count = model.U32(mesh + 0x1C);
  const size_t balls = mesh + model.U32(mesh + 0x20);
  if (!model.Has(balls, size_t{count} * 0x1C)) return;
  for (u32 i = 0; i < count; ++i) {
    const size_t at = balls + size_t{i} * 0x1C;
    online::CoursePuff puff;
    puff.texture = effects.Find("fog0", course);
    puff.place = stands.Point(model.V3(at) * kMetres);
    puff.colour = model.V3(at + 12);
    puff.radius = model.F32(at + 24) * kMetres;
    if (puff.texture >= 0 && puff.radius > 0.0f) course.puffs.push_back(puff);
  }
}

// What a script's particle call describes (tParticleData), from something standing at `stands`.
void AddParticles(const ScriptCall& call, const Placement& stands, EffectTextures& effects, Course& course) {
  if (call.F(2, -1.0f) >= 0.0f) return;  // a single burst: over by the time anyone sees it
  online::CourseEmitter e = EmitterFrom(call, stands, [&](i32 number) { return EffectNumber(number, effects, course); });
  if (!e.textures.empty()) course.emitters.push_back(std::move(e));
}

// The flares the sun makes in the game's lens: which quarter of their picture, where on the line to the sun, how large
// (the game's 300 pixels for 1) and what colour.
void AddFlares(EffectTextures& effects, Course& course) {
  struct Flare {
    u32 quarter;
    float along, size, strength;
    Vec3 colour;
  };
  constexpr Flare kFlares[] = {
      {1, 1.3f, 0.04f, 0.499868f, {1, 1, 0}},
      {3, 0.59541333f, 0.03453768f, 0.129517f, {1, 1, 0}},
      {0, 0.5f, 0.2f, 0.224269f, {0.940231f, 0.542506f, 0.000403f}},
      {2, 0.2f, 0.025077051f, 0.465208f, {0.321705f, 0.994344f, 0}},
      {0, 0.0f, 0.04f, 0.177926f, {1, 1, 0}},
      {0, -0.51415157f, 0.069980957f, 0.441174f, {0.413886f, 0.321126f, 0.439824f}},
      {1, -0.40145567f, 0.03011895f, 0.500997f, {0.248496f, 1, 1}},
      {3, -0.61608493f, 0.04f, 0.276873f, {0.639562f, 0.134239f, 0}},
      {1, -1.0f, 0.020689219f, 0.893644f, {0.526347f, 0.505145f, 0.86873f}},
  };
  const i32 texture = effects.Find("lens", course);
  if (texture < 0) return;
  for (const Flare& f : kFlares) {
    const Vec2 from(f.quarter % 2 == 1 ? 0.5f : 0.0f, f.quarter >= 2 ? 0.5f : 0.0f);
    course.flares.push_back({.texture = texture, .uvFrom = from, .uvTo = from + Vec2{0.5f, 0.5f}, .along = f.along,
                             .size = f.size * 300.0f / kHalfScreen, .colour = f.colour, .strength = f.strength});
  }
}

// Adds standing models to a course, with what their scripts make of them.
class InstanceReader {
public:
  // `things` is what riders can do something to, or null for none.
  InstanceReader(const Records& records, const TextureList& textures, EffectTextures& effects, Course& course)
      : records_(records), textures_(textures), effects_(effects), course_(course) {}

  // `place` is whether it stands somewhere (a sky goes with the camera).
  void Add(u32 id, const std::vector<u8>& data, bool place, CourseMesh& mesh) {
    const Bytes d(data);
    if (d.Size() < 0xA0) return;
    const auto found = records_.models.find(d.U32(0x80));
    if (found == records_.models.end()) return;
    const Bytes model(*found->second);
    const Placement stands = place ? ReadPlacement(d, 0x10) : Placement{};
    const std::vector<ScriptCall>& calls = place ? records_.scripts.For(id) : kNoCalls;

    if (const ScriptCall* flag = Last(calls, ScriptFunction::MakeFlag)) AddCloth(*flag, d, model, stands);
    for (const ScriptCall& call : calls) {
      if ((call.function == ScriptFunction::MakeParticle || call.function == ScriptFunction::AddParticle)) AddParticles(call, stands, effects_, course_);
      if (call.function != ScriptFunction::MultiParticleInst || call.I(2) != 0) continue;
      // One shared by many: the way it faces stays that of the course.
      const auto shared = records_.scripts.SharedParticles().find(call.I(0));
      if (shared != records_.scripts.SharedParticles().end()) AddParticles(shared->second, {.offset = stands.offset}, effects_, course_);
    }
    const bool shown = !place || records_.scripts.Shown(id), solid = place && records_.scripts.Solid(id);
    if (!shown && !solid) return;
    const auto add = [&](const Spot& root) { AddModel(id, d, model, root, calls, shown ? &mesh : nullptr, solid); };

    known_ = place ? static_cast<i32>(id) : -1;
    if (const ScriptCall* along = Last(calls, ScriptFunction::AddMultiSpline)) {
      known_ = -1;  // there are many of it
      const i32 count = std::clamp(along->I(11, 2), 1, 256);
      for (i32 i = 0; i < count; ++i) {
        const Spot root = OnPath(*along, 2, 3, 4, static_cast<float>(i) / static_cast<float>(count), stands);
        add(root);
      }
      const auto path = records_.paths.find(static_cast<u32>(along->I(1, -1)));
      if (shown && along->I(10, 1) != 0 && path != records_.paths.end()) {
        online::CourseCable cable{.path = path->second, .material = MaterialIndex(course_, {})};
        for (size_t c = 0; c < 3; ++c) cable.colour[c] = static_cast<u8>(std::clamp(along->F(static_cast<u32>(7 + c)), 0.0f, 1.0f) * kLightOne);
        cable.colour[3] = kLightOne;
        course_.cables.push_back(cable);
      }
      return;
    }
    Spot root{-1, stands};
    if (const ScriptCall* along = Last(calls, ScriptFunction::AddSpline)) {
      if (along->I(8, 1) != 0) root = OnPath(*along, 3, 4, 5, 0.0f, stands);
    } else if (const auto carried = carried_.find(id); carried != carried_.end()) {
      root = carried->second;
    }
    add(root);
  }

  // The objects that go along with another one, which has to be added first.
  bool Carried(u32 id) const { return carried_.contains(id); }
  void NoteCarried(u32 parent) {
    for (const ScriptCall& call : records_.scripts.For(parent)) {
      if (call.function == ScriptFunction::AddChild) carried_.try_emplace(static_cast<u32>(call.I(1, -1)), Spot{});
    }
  }

private:
  static inline const std::vector<ScriptCall> kNoCalls;

  static const ScriptCall* Last(const std::vector<ScriptCall>& calls, ScriptFunction f) {
    for (size_t i = calls.size(); i-- > 0;) {
      if (calls[i].function == f) return &calls[i];
    }
    return nullptr;
  }

  // On its way along a path, `ahead` of it (0 to 1) further on. The arguments' numbers are those of the two functions.
  Spot OnPath(const ScriptCall& call, u32 turning, u32 speed, u32 heading, float ahead, const Placement& stands) {
    const auto path = records_.paths.find(static_cast<u32>(call.I(1, -1)));
    if (path == records_.paths.end()) return {-1, stands};
    CourseMotion m;
    m.path = path->second;
    const i32 kind = call.I(turning, 3);
    m.tilts = kind == 1 || kind == 3;
    m.turns = kind == 2 || kind == 3;
    m.speed = call.F(speed, 20.0f) * kKmh;
    m.heading = call.F(heading) * kRadians;
    m.distance = call.F(heading + 1) * kMetres + course_.paths[static_cast<size_t>(m.path)].length * ahead;
    return {AddMotion(course_, std::move(m)), {}};
  }

  // The meshes of an object's model that are in the way, for which it has simpler shapes: triangles, balls, or just the
  // box around them.
  struct Solids {
    Bytes record{{}};
    u32 way = 0;  // it is tested
    std::vector<u32> shapes;  // in Course::solidShapes
    size_t next = 0;
  };

  Solids SolidsOf(u32 id) {
    Solids s;
    s.record = Bytes(records_.scripts.CollisionRecord(id));
    s.way = s.record.U32(0);
    const u32 model = s.record.U32(12);
    const auto found = records_.solids.find(model);
    if ((s.way != 1 && s.way != 3) || found == records_.solids.end()) return s;
    auto [known, fresh] = shapes_.try_emplace(model);
    if (fresh) {
      for (online::SolidShape& shape : ReadSolidShapes(Bytes(*found->second))) {
        known->second.push_back(static_cast<u32>(course_.solidShapes.size()));
        course_.solidShapes.push_back(std::move(shape));
      }
    }
    s.shapes = known->second;
    return s;
  }

  // intersect::instanceIntersect: what its mesh `number`, whose record is at `meshAt` of the model, is as a solid thing.
  void AddSolid(Solids& s, u32 number, const Bytes& model, size_t meshAt, float size, const Spot& spot, i32 thing = -1) {
    constexpr u32 kBox = 2, kStops = 1, kTells = 2, kRideable = 0xFFFF;
    const size_t setting = 16 + size_t{number} * 12;
    const float mass = s.record.F32(setting), bounce = s.record.F32(setting + 4);
    const u32 flags = s.record.U16(setting + 8), surface = s.record.U16(setting + 10);
    const bool ridden = surface != kRideable;
    if (!(size > 0.0f)) return;  // the game mirrors a few, and nothing can hit those
    u32 shape = 0;
    const Vec3 low = model.V3(meshAt) * kMetres, high = model.V3(meshAt + 12) * kMetres;
    if (s.way != kBox) {
      if (s.next >= s.shapes.size()) return;
      shape = s.shapes[s.next++];
    }
    // The others only tell their scripts that someone was there, or break.
    if (thing < 0 && !ridden && ((flags & kStops) == 0 || mass == 0.0f)) return;
    if (thing >= 0 && !ridden && (flags & (kStops | kTells)) == 0) return;
    if (s.way == kBox) {
      shape = static_cast<u32>(course_.solidShapes.size());
      course_.solidShapes.emplace_back();
    }
    online::SolidShape& to = course_.solidShapes[shape];
    to.low = low;
    to.high = high;
    to.bothSides = (model.U32(meshAt + 0x18) & 1) != 0;
    online::CourseSolid solid{.shape = shape, .place = spot.place, .size = size, .motion = spot.motion, .ridden = ridden, .bounce = std::clamp(bounce, 0.0f, 1.0f)};
    solid.loose = known_ >= 0, solid.piece = number, solid.known = known_;
    solid.kind = KindOf(surface, online::GroundKind::PackedSnow);
    if (thing >= 0) {
      solid.loose = true;
      solid.thing = thing;
      if (!ridden && ((flags & kStops) == 0 || mass == 0.0f)) return;  // for a style that knows nothing of its scripts
    }
    course_.solids.push_back(solid);
  }

  // Adds what is seen of it to `seen`, if that is given. `thing` is which of Course::things it is, if it is one.
  void AddModel(u32 id, const Bytes& d, const Bytes& model, const Spot& root, const std::vector<ScriptCall>& calls, CourseMesh* seen, bool solid, i32 thing = -1) {
    const float size = d.F32(0x84);
    const size_t instancePackets = d.U32(0x98);
    const u32 meshCount = model.U32(0x4);
    const size_t hierarchy = model.U32(0x8), materialBlock = model.U32(0xC), modelPackets = model.U32(0x24);
    const bool glows = (model.U32(0x10) & 8) != 0, shiny = (model.U32(0x10) & 2) != 0;
    const float animationTime = model.F32(0x14);
    const Vec3 scale = model.V3(0x18);
    if (meshCount > kMaxMeshes || !model.Has(hierarchy, size_t{meshCount} * 16)) return;
    const ScriptCall* animates = thing < 0 ? Last(calls, ScriptFunction::MakeAnimObject) : nullptr;
    std::optional<online::CourseScroll> scroll;
    if (const ScriptCall* slides = Last(calls, ScriptFunction::AddUVScroll)) scroll = Scroll(*slides);

    std::vector<Spot> bones(meshCount);
    Solids solids = solid ? SolidsOf(id) : Solids{};
    for (u32 i = 0; i < meshCount; ++i) {
      const size_t node = hierarchy + size_t{i} * 16;
      const u32 parent = model.U32(node), curvesAt = model.U32(node + 8), matrixAt = model.U32(node + 12);
      const Spot& on = parent < i ? bones[parent] : root;
      CourseMotion motion;
      if (animates && curvesAt != 0 && curvesAt != 0xFFFFFFFF && ReadCurves(model, curvesAt, size, motion)) {
        motion.parent = on.motion;
        motion.base = on.place;
        Play(*animates, animationTime, id, motion);
        bones[i] = {AddMotion(course_, std::move(motion)), {}};
      } else {
        Placement own;
        if (matrixAt != 0xFFFFFFFF && matrixAt != 0 && model.Has(matrixAt, 64)) own = ReadPlacement(model, matrixAt);
        own.offset = own.offset * size;
        bones[i] = {on.motion, Combine(own, on.place)};
      }

      if (thing >= 0) course_.things[static_cast<size_t>(thing)].pieces.push_back(bones[i].place);
      const size_t meshAt = model.U32(node + 4);
      if (meshAt == 0 || !model.Has(meshAt, 0x24)) continue;
      if (solid) AddSolid(solids, i, model, meshAt, size, bones[i], thing);
      if (!seen) continue;
      CourseMesh& mesh = *seen;
      const u32 contexts = model.U32(meshAt + 0x1C);
      const size_t list = model.U32(meshAt + 0x20);
      if (!model.Has(list, size_t{contexts} * 4)) continue;
      for (u32 c = 0; c < contexts; ++c) {
        const size_t context = model.U32(list + size_t{c} * 4);
        if (!model.Has(context, 8)) continue;
        const u32 materialNumber = model.U16(context);
        if (materialNumber >= model.U32(materialBlock)) continue;
        const auto record = records_.materials.find(model.U32(materialBlock + 4 + size_t{materialNumber} * 4));
        if (record == records_.materials.end()) continue;

        const size_t firstVertex = mesh.vertices.size();
        const u32 firstIndex = static_cast<u32>(mesh.indices.size());
        AddTriangles(ReadChain(model, modelPackets, d, instancePackets, model.U32(context + 4)), scale * (size * kMetres), thing < 0 ? bones[i].place : Placement{}, mesh);
        const u32 count = static_cast<u32>(mesh.indices.size()) - firstIndex;
        if (count == 0) continue;
        CourseMaterial material = ModelMaterial(record->second, (model.U16(context + 2) & 8) != 0, glows, shiny, textures_);
        if (scroll) material.scroll = *scroll;
        if (Cheers(calls, i, c)) {
          material.blend = CourseBlend::Cutout;
          material.alphaCutoff = 0x5C / 128.0f;
          material.flipbook = records_.crowd;
          if (i == 0 && c == 0 && bones[i].motion < 0) AddFlashes(mesh, firstVertex);
        }
        // What is seen through is sorted by where its piece is.
        const Vec3 centre = material.hides ? (thing < 0 ? bones[i].place.offset : Vec3{}) : PartCentre(mesh, firstVertex);
        mesh.parts.push_back({MaterialIndex(course_, material), firstIndex, count, centre, bones[i].motion, thing, i});
      }
    }

    if (thing >= 0) return;  // what hangs on it comes from its scripts
    for (const ScriptCall& call : calls) {
      if (seen && call.function == ScriptFunction::AddHalo) AddObjectHalo(call, root, bones);
      if (call.function != ScriptFunction::AddChild) continue;
      const u32 at = static_cast<u32>(std::max(call.I(2), 0));
      if (at >= bones.size()) continue;
      Spot spot = bones[at];
      spot.place.offset = spot.place.Point(Vec3{call.F(3), call.F(4), call.F(5)} * kMetres);
      carried_[static_cast<u32>(call.I(1, -1))] = spot;
    }
  }

  static void AddTriangles(const std::vector<Batch>& batches, Vec3 scale, const Placement& place, CourseMesh& mesh) {
    for (const Batch& batch : batches) {
      const u32 base = static_cast<u32>(mesh.vertices.size());
      for (const Batch::Point& p : batch.points) {
        CourseVertex v;
        v.position = place.Point({p.position.x * scale.x, p.position.y * scale.y, p.position.z * scale.z});
        v.uv = p.uv;
        SetNormal(v, place.Direction(p.normal));
        BakedColour(p.colour, v.colour);
        mesh.vertices.push_back(v);
      }
      u32 at = 0;
      for (const u32 length : batch.strips) {
        if (at + length > batch.points.size()) break;
        for (u32 k = 2; k < length; ++k) {
          for (const u32 corner : {at + k - 2, at + k - 1, at + k}) mesh.indices.push_back(base + corner);
        }
        at += length;
      }
    }
  }

  static void BakedColour(u32 packed, u8 (&out)[4]) {
    for (u32 k = 0; k < 3; ++k) out[k] = static_cast<u8>(((packed >> (5 * k)) & 0x1F) << 3);
    out[3] = (packed & 0x8000) != 0 ? kLightOne : u8{0};
  }

  static void Play(const ScriptCall& call, float length, u32 object, CourseMotion& m) {
    m.keyed = true;
    const i32 kind = call.I(1, 1);
    m.repeat = kind == 0 ? CourseMotion::Repeat::Once : kind == 2 ? CourseMotion::Repeat::BackAndForth : CourseMotion::Repeat::Loop;
    const float from = call.F(3, -1.0f), to = call.F(4, -1.0f), begin = call.F(7, -1.0f);
    m.from = from >= 0.0f ? from * kFrame : 0.0f;
    m.to = std::max(m.from, to >= 0.0f ? to * kFrame : length);
    m.rate = call.F(5, 30.0f) * kFrame * (call.I(2) == 1 ? -1.0f : 1.0f);
    if (call.I(8) != 0) m.begin = OwnPart(object) * (m.to - m.from);
    else if (begin >= 0.0f) m.begin = begin * kFrame - m.from;
    else if (m.rate < 0.0f) m.begin = m.to - m.from;
  }

  static online::CourseScroll Scroll(const ScriptCall& call) {
    online::CourseScroll s;
    const i32 kind = call.I(1, 5);
    s.kind = kind == 2 ? online::CourseScroll::Kind::BackAndForth : kind == 6 ? online::CourseScroll::Kind::Eased : online::CourseScroll::Kind::Steady;
    s.start = {call.F(2), call.F(3)};
    s.speed = Vec2{call.F(4, 1.0f / 60.0f), call.F(5, 1.0f / 60.0f)} * kTicksPerSecond;
    s.on = std::max(call.F(6, 1.0f), 0.0f);
    s.off = std::max(call.F(7), 0.0f);
    return s;
  }

  // A shine a script hangs on an object, or on one of its parts.
  void AddObjectHalo(const ScriptCall& call, const Spot& root, const std::vector<Spot>& bones) {
    const i32 mesh = call.I(2, -1), kind = call.I(1);
    const Spot& on = mesh >= 0 && static_cast<size_t>(mesh) < bones.size() ? bones[static_cast<size_t>(mesh)] : root;
    online::CourseHalo halo;
    halo.texture = EffectNumber(kind + kFirstHaloEffect, effects_, course_);
    halo.place = on.place.offset;
    halo.motion = on.motion;
    halo.radius = call.F(7, 100.0f) * kMetres;
    halo.colour = {call.F(4, 1.0f), call.F(5, 1.0f), call.F(6, 1.0f)};
    halo.strength = std::clamp(call.F(3, 1.0f), 0.0f, 4.0f);
    halo.spin = call.F(8) * kTicksPerSecond * kRadians;
    halo.twin = halo.spin != 0.0f && (kind == 1 || kind == 4);
    if (halo.texture >= 0) course_.halos.push_back(halo);
  }

  // Camera flashes over a crowd's picture, from its first four corners (the game's cCrowdMan2d::setSlot), as often as
  // it has them while nothing happens.
  void AddFlashes(const CourseMesh& mesh, size_t firstVertex) {
    if (mesh.vertices.size() < firstVertex + 4) return;
    const auto corner = [&](size_t i) { return mesh.vertices[firstVertex + i].position; };
    online::CourseFlashes f;
    f.texture = effects_.Find("flsh", course_);
    f.middle = (corner(0) + corner(3)) * 0.5f + Vec3{0, 0, 1.5f};
    f.across = (corner(2) - corner(0)) * 0.45f;
    f.up = (corner(1) - corner(0)) * 0.45f;
    if (f.texture >= 0) course_.flashes.push_back(f);
  }

  // Whether a piece of a model is a crowd, whose people move.
  bool Cheers(const std::vector<ScriptCall>& calls, u32 mesh, u32 context) const {
    return records_.crowd >= 0 && std::any_of(calls.begin(), calls.end(), [&](const ScriptCall& call) {
             return call.function == ScriptFunction::Crowd2d && call.I(1) == 0 && call.I(2) == static_cast<i32>(mesh) &&
                    call.I(3) == static_cast<i32>(context);
           });
  }

  // A flag or banner: its model's first quad, as a cloth in the wind.
  void AddCloth(const ScriptCall& call, const Bytes& d, const Bytes& model, const Placement& stands) {
    const size_t hierarchy = model.U32(0x8), meshAt = model.U32(hierarchy + 4), materialBlock = model.U32(0xC);
    const size_t context = model.U32(model.U32(meshAt + 0x20));
    if (!model.Has(context, 8) || !model.Has(materialBlock, 8)) return;
    const std::vector<Batch> batches = ReadChain(model, model.U32(0x24), d, d.U32(0x98), model.U32(context + 4));
    if (batches.empty() || batches[0].points.size() < 4) return;
    const auto record = records_.materials.find(model.U32(materialBlock + 4));
    if (record == records_.materials.end()) return;

    online::CourseCloth cloth;
    CourseMaterial material = ModelMaterial(record->second, true, false, false, textures_);
    material.alphaCutoff = 0.0f;
    cloth.material = MaterialIndex(course_, material);
    cloth.place = stands;
    const Vec3 scale = model.V3(0x18);
    for (size_t i = 0; i < 4; ++i) {
      const Batch::Point& p = batches[0].points[i];
      cloth.corners[i] = Vec3{p.position.x * scale.x, p.position.y * scale.y, p.position.z * scale.z} * kMetres;
      cloth.uv[i] = p.uv;
      u8 colour[4];
      BakedColour(p.colour, colour);
      cloth.colours[i] = {colour[0], colour[1], colour[2], kLightOne};
    }
    cloth.firstHeld = call.I(1, 1) != 0;
    cloth.lastHeld = call.I(2) != 0;
    cloth.topHeld = call.I(3) != 0;
    for (u32 i = 0; i < 4; ++i) {
      const bool first = i == 0;
      cloth.waves[i] = {call.F(4 + i * 3, 1.0f), call.F(5 + i * 3, first ? 25.0f : 0.0f) * kMetres, call.F(6 + i * 3, 1.0f)};
    }
    cloth.calm = Vec3{call.F(16), call.F(17), call.F(18)} * kMetres;
    cloth.windy = Vec3{call.F(19), call.F(20), call.F(21)} * kMetres;
    cloth.leastWind = std::clamp(call.F(22), 0.0f, 1.0f);
    cloth.scroll = {call.F(23), call.F(24)};
    course_.cloths.push_back(cloth);
  }

  const Records& records_;
  i32 known_ = -1;  // what is added now, for SSX 3's own part in a race by another game's rules (course_life.cpp)
  std::unordered_map<u32, std::vector<u32>> shapes_;  // of the records read so far, in Course::solidShapes
  const TextureList& textures_;
  EffectTextures& effects_;
  Course& course_;
  std::unordered_map<u32, Spot> carried_;
};

// --- Paths ---

// A path things move along, or riders slide on: cubic pieces, each with the cubic that turns a distance into it into
// the number the first one takes.
bool ReadPath(const std::vector<u8>& data, online::CoursePath& out) {
  constexpr size_t kHeader = 0x30, kPiece = 0x90;
  const Bytes d(data);
  const u32 count = d.U32(0x20);
  if (count == 0 || !d.Has(kHeader, size_t{count} * kPiece)) return false;
  for (u32 i = 0; i < count; ++i) {
    const size_t at = kHeader + size_t{i} * kPiece;
    online::CoursePath::Piece piece;
    for (size_t k = 0; k < 4; ++k) {
      piece.c[k] = d.V3(at + 0x10 + k * 16) * kMetres;
      // Per centimetre to per metre: a hundred times for each power of the distance.
      piece.along[k] = d.F32(at + 0x50 + k * 4) * (k == 0 ? 1e6f : k == 1 ? 1e4f : k == 2 ? 1e2f : 1.0f);
    }
    piece.start = d.F32(at + 0x84) * kMetres;
    piece.length = d.F32(at + 0xC) * kMetres;
    if (!(piece.length >= 0.0f) || !(piece.start >= (out.pieces.empty() ? 0.0f : out.pieces.back().start))) return false;
    out.pieces.push_back(piece);
  }
  out.length = out.pieces.back().start + out.pieces.back().length;
  return out.length > 0.0f && std::isfinite(out.length);
}

// --- Painted areas ---

// The world painter's layers: for each kind of setting, areas of the course seen from above, kept in a quadtree over
// 32768 x 32768 cells. A layer is turned into a plain grid, fine enough that an edge is at most a few metres off.
enum class PaintLayer : u32 { Fog = 5, Glow = 6, Tint = 7, Sun = 9, Surface = 10, Lighting = 11, Weather = 12 };

// The console's 8-bit strengths, 128 for 1.0, as the game rounds them.
float Strength(float value, float parts = 1.0f) { return std::floor(value * 127.5f / parts) * parts / 128.0f; }

// A layer's settings (where each starts, or past the end for none) and its grid, for the caller to turn into areas.
struct PaintedLayer {
  std::vector<size_t> settings;
  float originX = 0.0f, originY = 0.0f, cellSize = 1.0f;
  u32 side = 0;
  std::vector<u16> cells;
};

bool ReadLayer(const Bytes& d, PaintLayer kind, size_t settingBytes, PaintedLayer& out) {
  constexpr u32 kVersion = 16, kGrid = 256, kTreeCells = 32768, kStep = kTreeCells / kGrid;
  if (d.U32(0) != kVersion || d.U32(4) <= static_cast<u32>(kind)) return false;
  const u32 layer = d.U32(8 + static_cast<size_t>(kind) * 4);
  if (layer == 0xFFFFFFFF || !d.Has(layer, 12)) return false;
  const size_t tree = size_t{layer} + d.U32(layer), regions = size_t{layer} + d.U32(layer + 8);
  const u32 regionCount = d.U32(layer + 4);
  const float scale = d.F32(tree);  // cells per unit
  if (regionCount == 0 || regionCount > 255 || !d.Has(regions, size_t{regionCount} * 8) || !d.Has(tree, 0x28) || !(scale > 0.0f)) return false;
  for (u32 i = 0; i < regionCount; ++i) {
    const u32 offset = d.U32(regions + size_t{i} * 8 + 4);
    const size_t at = size_t{layer} + offset;
    out.settings.push_back(offset != 0xFFFFFFFF && d.Has(at, settingBytes) ? at : d.Size());
  }
  const size_t nodes = tree + 0x28;
  const u32 root = d.U16(tree + 0x14);
  out.originX = d.F32(tree + 4) * kMetres;
  out.originY = d.F32(tree + 8) * kMetres;
  out.cellSize = static_cast<float>(kStep) / scale * kMetres;
  out.side = kGrid;
  out.cells.resize(size_t{kGrid} * kGrid);
  for (u32 y = 0; y < kGrid; ++y) {
    for (u32 x = 0; x < kGrid; ++x) {
      // One bit of each coordinate a level, from the top; a branch has the lowest bit of its first child set.
      u32 bitsX = x * kStep + kStep / 2, bitsY = y * kStep + kStep / 2;
      size_t node = nodes + size_t{root} * 8;
      for (int depth = 0; depth < 15 && (d.U16(node) & 1) != 0; ++depth) {
        const u32 child = ((bitsX >> 14) & 1) << 1 | ((bitsY >> 14) & 1);
        node = nodes + size_t{d.U16(node + child * 2) >> 1} * 8;
        bitsX <<= 1;
        bitsY <<= 1;
      }
      const u32 region = d.U32(node + 4);
      out.cells[size_t{y} * kGrid + x] = static_cast<u16>(std::min(region, regionCount));
    }
  }
  return true;
}

// `read` makes a setting from where its own values start. Places nobody painted get `unpainted`, at once, as does all of
// a course without the layer.
template <class T, class Read>
void ReadAreas(const std::vector<u8>& data, PaintLayer kind, size_t valueBytes, online::CourseAreas<T>& out, const Read& read, T unpainted = {}) {
  unpainted.blendRate = 1000.0f;
  const Bytes d(data);
  PaintedLayer layer;
  if (!ReadLayer(d, kind, 4 + valueBytes, layer)) {
    out = {.values = {unpainted}, .width = 1, .height = 1, .cells = {0}};
    return;
  }
  for (const size_t at : layer.settings) {
    T value;
    if (d.Has(at, 4 + valueBytes)) {
      value = read(d, at + 4);
      // Below zero, its square is the part of the difference made up each tick; otherwise the change comes at once
      // (cWorldPainterQuery::queryPosition and the settings' blend functions).
      const float part = std::clamp(-d.F32(at), 0.0f, 0.99f);
      value.blendRate = part > 0.0f ? -std::log(1.0f - part * part) * kTicksPerSecond : 1000.0f;
    }
    out.values.push_back(value);
  }
  out.values.push_back(unpainted);
  out.originX = layer.originX;
  out.originY = layer.originY;
  out.cellSize = layer.cellSize;
  out.width = out.height = layer.side;
  out.cells = std::move(layer.cells);
}

online::CourseFog FogSetting(const Bytes& d, size_t at) {
  online::CourseFog fog;
  // The table the game blends by takes a tenth of the density (BuildDepthFogTable).
  fog.density = std::max(0.0f, d.F32(at) * 0.1f);
  fog.nearDistance = std::max(0.1f, d.F32(at + 4) * kMetres);
  fog.farDistance = std::max(fog.nearDistance + 1.0f, d.F32(at + 8) * kMetres);
  fog.colour = d.V3(at + 12);
  return fog;
}

// Cutoff, its scale (which the game ignores), copy, source and frame intensity, the last two copies' strengths.
online::CourseGlow GlowSetting(const Bytes& d, size_t at) {
  online::CourseGlow glow;
  glow.threshold = std::floor(d.F32(at) * 127.5f) / 255.0f;
  glow.blurGain = Strength(d.F32(at + 8), 4.0f);
  glow.gain = Strength(d.F32(at + 12));
  glow.picture = Strength(d.F32(at + 16));
  glow.wide = Strength(d.F32(at + 20));
  glow.widest = Strength(d.F32(at + 24));
  return glow;
}

online::CourseTint TintSetting(const Bytes& d, size_t at) {
  online::CourseTint tint;
  const Vec3 scale = d.V3(at), add = d.V3(at + 12);
  if (scale == Vec3{1.0f, 1.0f, 1.0f} && add == Vec3{}) return tint;  // the game leaves the pass out
  tint.scale = {Strength(scale.x), Strength(scale.y), Strength(scale.z)};
  tint.add = Vec3{Strength(add.x), Strength(add.y), Strength(add.z)} * (128.0f / 255.0f);
  return tint;
}

Vec3 SunDirection(float pitch, float yaw) {
  if (pitch == 0.0f && yaw == 0.0f) {  // the game's own choice
    pitch = 16.0f;
    yaw = 107.0f;
  }
  pitch *= kRadians;
  yaw *= kRadians;
  return {ssx::same::Cos(yaw) * ssx::same::Cos(pitch), ssx::same::Sin(yaw) * ssx::same::Cos(pitch), ssx::same::Sin(pitch)};
}

// The number of its picture is left in `texture`, for the caller to look up.
online::CourseSun SunSetting(const Bytes& d, size_t at) {
  online::CourseSun sun;
  float size = d.F32(at + 32);
  if (size == 1.0f) size = 320.0f;
  sun.direction = SunDirection(d.F32(at), d.F32(at + 4));
  sun.colour = d.V3(at + 8);
  sun.strength = d.F32(at + 20);
  sun.texture = static_cast<i32>(d.U32(at + 24));
  sun.flares = d.F32(at + 28);
  sun.size = size / kHalfScreen;
  return sun;
}

online::CourseSnowfall WeatherSetting(const Bytes& d, size_t at) {
  const auto value = [&](size_t index) { return d.F32(at + index * 4); };
  online::CourseSnowfall snow;
  snow.flakes = std::max(value(0), 0.0f) * 500.0f;
  snow.flakeSize = value(1) * kMetres;
  snow.wind = value(2) * 5.0f;
  snow.windDirection = value(3) * kRadians;
  snow.gusts = std::clamp(value(6), 0.0f, 1.0f);
  snow.fall = value(7) * 2.0f;
  snow.driftFall = value(7);
  snow.drifts = std::max(value(8), 0.0f) * 6.0f;
  snow.driftSize = 6.0f;
  snow.driftWind = value(9) * 2.5f;
  snow.flakeStrength = value(11);
  snow.flakeColour = d.V3(at + 12 * 4);
  snow.driftStrength = value(15);
  snow.driftColour = d.V3(at + 16 * 4);
  return snow;
}

// Wind below 10 km/h doesn't push, and above 50 it pushes no harder (cRider::updateWind).
online::CourseWind WindSetting(const Bytes& d, size_t at) {
  return {.speed = std::clamp(d.F32(at + 16) / 3.6f, 0.0f, 50.0f / 3.6f), .direction = d.F32(at + 12) * kRadians, .degrees = std::clamp(d.F32(at + 20), -100.0f, 100.0f)};
}

online::CourseGlitter GlitterSetting(const Bytes& d, size_t at) { return {.part = std::clamp(d.F32(at) / kMostGlitter, 0.0f, 1.0f)}; }

// The game's lighting sets (render/irradiance.cpp, cIrradianceDataBase): their names, then ten rows of red, green, blue and
// an unused number for each.
class LightSets {
public:
  explicit LightSets(const std::string& filesDir) { platform::ReadFile(platform::JoinPath(filesDir, "DATA/WORLDS/IRR.DAT"), data_); }

  online::LightAround Named(std::string_view name) const {
    std::vector<u8> bytes(name.begin(), name.end());
    return Find(Bytes(bytes), 0);
  }
  // An unknown name gives the first one, as it does there.
  online::LightAround Find(const Bytes& from, size_t nameAt) const {
    online::LightAround light;
    const Bytes d(data_);
    constexpr size_t kName = 8, kSet = 160;
    const size_t count = d.U32(0);
    if (count == 0 || count > d.Size() / kSet || !d.Has(4, count * (kName + kSet))) return light;
    size_t pick = 0;
    for (size_t i = 0; i < count && pick == 0; ++i) {
      bool same = true;
      for (size_t k = 0; k < kName && same; ++k) {
        const u8 a = d.U8(4 + i * kName + k);
        same = a == from.U8(nameAt + k);
        if (a == 0) break;
      }
      if (same) pick = i;
    }
    for (size_t row = 0; row < light.terms.size(); ++row) light.terms[row] = d.V3(4 + count * kName + pick * kSet + row * 16);
    return light;
  }

private:
  std::vector<u8> data_;
};

void ReadPainter(const std::vector<u8>& data, const LightSets& lights, EffectTextures& effects, Course& course) {
  // How riders are lit: the names of the sets for light, shade and tunnels, which
  // scripts say riders are in, then how strong the light and the glow at the edges are (cRenderStateMan::update, cRider::SetRiderLights).
  ReadAreas(data, PaintLayer::Lighting, 40, course.riderLight, [&](const Bytes& d, size_t at) {
    constexpr float kRim = 0.75f;
    return online::CourseRiderLight{.sun = lights.Find(d, at), .shade = lights.Find(d, at + 8), .inside = lights.Find(d, at + 16), .strength = std::clamp(d.F32(at + 32), 0.0f, 4.0f), .rim = std::clamp(d.F32(at + 36), 0.0f, 2.0f) * kRim};
  });
  ReadAreas(data, PaintLayer::Fog, 24, course.fog, &FogSetting);
  ReadAreas(data, PaintLayer::Glow, 28, course.glow, &GlowSetting);
  ReadAreas(data, PaintLayer::Tint, 24, course.tint, &TintSetting);
  online::CourseSun unpainted;
  unpainted.direction = SunDirection(0.0f, 0.0f);
  unpainted.texture = 0;
  unpainted.size = 320.0f / kHalfScreen;
  ReadAreas(data, PaintLayer::Sun, 36, course.sun, &SunSetting, unpainted);
  for (online::CourseSun& sun : course.sun.values) {
    sun.texture = sun.texture == 0 ? effects.Find("sun1", course) : sun.texture == 1 ? effects.Find("sun2", course) : -1;
  }
  if (!course.sun.values.empty()) AddFlares(effects, course);
  ReadAreas(data, PaintLayer::Weather, 76, course.snowfall, &WeatherSetting);
  ReadAreas(data, PaintLayer::Weather, 76, course.wind, &WindSetting);
  if (std::all_of(course.wind.values.begin(), course.wind.values.end(), [](const online::CourseWind& w) { return w.speed * 3.6f < 10.0f; })) course.wind = {};
  course.flake = effects.Find("sfal", course);
  ReadAreas(data, PaintLayer::Surface, 4, course.glitter, &GlitterSetting, {.part = 1.0f / kMostGlitter});
  course.glint = effects.Find("gltr", course);
  SetLook(effects, course);
}

// --- Start ---

// What a line is like for computer riders (decodePathAttributes, SpeedLimitConvert and cComputer::scorePath).
void ReadAttributes(u32 word, online::RouteLine& line) {
  const u32 rule = word >> 4 & 7, limit = word >> 7 & 7;
  const float speed = limit <= 6 ? static_cast<float>(limit) * 20.0f / 3.6f : 0.0f;
  line.easy = (word & 8) != 0, line.medium = (word & 4) != 0, line.hard = (word & 2) != 0, line.shortcut = (word & 1) != 0;
  if (rule == 0) line.fastest = speed;
  if (rule == 3) line.slowest = speed;
  line.worth = static_cast<float>(rule) / 3.0f;
}

// A path file: the lines computer riders take, the course's own, its checkpoints and the places riders set off from
// (path/pathsys.cpp, path/basepath.cpp).
size_t ReadLines(const Bytes& d, size_t at, std::vector<online::RouteLine>& out) {
  constexpr u32 kMost = 4096;
  constexpr u32 kLeft = 0, kAttributes = 100, kResets = 101;                                                 // settings
  constexpr u32 kResetFrom = 100, kResetTo = 102, kJump = 110, kRail = 103, kSpeed = 111, kUserFork = 112, kPress = 113, kFork = 300;  // marks
  const u32 count = std::min(d.U32(at), kMost);
  at += 4;
  for (u32 i = 0; i < count && d.Has(at, 48); ++i) {
    online::RouteLine line;
    const u32 settings = std::min(d.U32(at), kMost);
    at += 4;
    for (u32 k = 0; k < settings && d.Has(at, 8); ++k) {
      const u32 what = d.U32(at), size = d.U32(at + 4);
      if (what == kLeft) line.left = d.F32(at + 8) * kMetres;
      if (what == kAttributes) ReadAttributes(d.U32(at + 8), line);
      if (what == kResets) line.resets = d.U32(at + 8) != 0;
      at += 8 + size_t{size};
    }
    const u32 parts = d.U32(at), marks = d.U32(at + 4);
    if (!d.Has(at, 44) || !d.Has(at + 44, (size_t{parts} + marks) * 16)) return d.Size();
    Vec3 place = d.V3(at + 8) * kMetres;
    at += 44;  // and the box around it
    line.points.push_back(place);
    line.along.push_back(0.0f);
    // The length of a part is the game's measure of it: its direction isn't always of unit length.
    for (u32 k = 0; k < parts; ++k, at += 16) {
      const float length = d.F32(at + 12) * kMetres;
      line.points.push_back(place = place + d.V3(at) * length);
      line.along.push_back(line.along.back() + length);
    }
    for (u32 k = 0; k < marks; ++k, at += 16) {
      using Kind = online::RouteMark::Kind;
      const u32 what = d.U32(at);
      const float from = d.F32(at + 8) * kMetres, to = d.F32(at + 12) * kMetres;
      const i32 more = d.I32(at + 4);
      if (what == kJump) {  // cComputer::checkForJumpEvent
        line.marks.push_back({.kind = Kind::Jump, .from = from, .to = to, .speed = static_cast<float>(more >> 4) / 3.6f, .spins = (more & 2) != 0, .flips = (more & 1) != 0,
                              .ontoRail = (more & 4) != 0, .ontoPipe = (more & 8) != 0});
      } else if (what == kSpeed) line.marks.push_back({.kind = Kind::Speed, .from = from, .to = to, .speed = static_cast<float>(more) / 3.6f});
      else if (what == kPress) line.marks.push_back({.kind = Kind::Press, .from = from, .to = to, .back = more > 0});
      else if (what == kRail) line.marks.push_back({Kind::Rail, from, to});
      else if (what == kResetFrom) line.marks.push_back({Kind::ResetFrom, from, to});
      else if (what == kResetTo) line.marks.push_back({Kind::ResetTo, from, to});
      else if (what == kFork || what == kUserFork) line.marks.push_back({Kind::Fork, from, to});
    }
    if (parts > 0) out.push_back(std::move(line));
  }
  return at;
}

// The start of each practice session goes to `sessions`, by its number less one, for who wants them.
bool ReadRoute(const std::vector<u8>& data, Course& course, std::vector<SceneThings::Session>* sessions = nullptr) {
  const Bytes d(data);
  online::CourseRoute route;
  size_t at = ReadLines(d, 4, route.lines);
  at = ReadLines(d, at, route.ways);
  // Its checkpoints, by how far they are from the finish (cRider::checkTrackPathEvents); a list of six, most of them unused.
  const u32 checkpoints = std::min(d.U32(at), 64u);
  for (u32 i = 0; i < checkpoints && d.Has(at + 4 + size_t{i} * 8, 8); ++i) {
    const float left = d.F32(at + 4 + size_t{i} * 8) * kMetres;
    const i32 seconds = d.I32(at + 8 + size_t{i} * 8);
    if (!(left > 0.0f) || seconds <= 0) continue;
    for (online::RouteLine& way : route.ways) {
      const float along = way.left - left;
      if (along >= 0.0f && along <= online::LengthOf(way)) {
        way.marks.push_back({.kind = online::RouteMark::Kind::Checkpoint, .from = along, .to = along, .seconds = static_cast<float>(std::min(seconds, 3600))});
      }
    }
  }
  // Damaged: a course can still be ridden without it.
  if (online::ValidRoute(route)) course.route = std::move(route);
  else log::Warn("SSX 3: {} has a broken way down", course.id);
  at += 4 + size_t{d.U32(at)} * 8;  // checkpoints
  constexpr size_t kStartBytes = 40;
  constexpr u32 kEventStart = 0, kSessionStart = 1;
  const u32 count = d.U32(at);
  at += 4;
  bool found = false;
  std::map<u32, online::Course::Start> starts;
  for (u32 i = 0; i < count && d.Has(at, kStartBytes); ++i, at += kStartBytes) {
    // One of the event's own, for the first rider if it is listed; the rest are where practice sessions begin.
    const bool event = d.U32(at + 4) == kEventStart, first = d.U32(at) == 0;
    const Vec3 direction = online::Normalised(d.V3(at + 20));
    if (!(online::Length(direction) > 0.0f) || !std::isfinite(online::Length(d.V3(at + 8)))) continue;
    if (constexpr u32 kMostSessions = 8; sessions && d.U32(at + 4) == kSessionStart && d.U32(at) >= 1 && d.U32(at) <= kMostSessions) {
      if (sessions->size() < d.U32(at)) sessions->resize(d.U32(at));
      (*sessions)[d.U32(at) - 1] = {true, d.V3(at + 8) * kMetres, direction};
    }
    if (!event) continue;
    if (constexpr u32 kMostRiders = 64; d.U32(at) < kMostRiders) starts.try_emplace(d.U32(at), d.V3(at + 8) * kMetres, direction);
    if (found && !first) continue;
    course.start = d.V3(at + 8) * kMetres;
    course.startDirection = direction;
    found = true;
  }
  for (const auto& [rider, start] : starts) course.starts.push_back(start);
  return found;
}

// --- The events down a whole peak ---

// The sections a peak event goes through, as the game streams them in (cSectionMan), and which of each one's path files
// its riders follow (cAI::swaploadInjectedPathFile: a hub's file 1 is for peak races and the showoff of all peaks, 2 for
// the other showoffs). Every peak race goes on to the bottom of the mountain, as its goal times in cBELibrary::peakDB say.
struct PeakLeg {
  std::string_view section;
  u32 pathFile;
};

std::vector<PeakLeg> PeakLegs(int peak, bool points) {
  static constexpr PeakLeg kBottom[] = {{"A", 1}, {"A_ARA1", 0}, {"ARA1", 0}, {"ARA1_B", 0}, {"B", 1}, {"B_BRA2", 0}, {"BRA2", 0}};
  static constexpr PeakLeg kPeak2[] = {{"DBC2", 0}, {"DBC2_D", 0}, {"D", 1}, {"D_DRA4", 0}, {"DRA4", 0}, {"DRA4_A", 0}};
  static constexpr PeakLeg kPeak3[] = {{"EBC3", 0}, {"EBC3_E", 0}, {"E", 1}, {"E_ERA5", 0}, {"ERA5", 0}, {"ERA5_C", 0}, {"C", 1}, {"C_CRA3", 0}, {"CRA3", 0}, {"CRA3_D", 0}};
  std::vector<PeakLeg> legs;
  const auto add = [&](std::span<const PeakLeg> some) { legs.insert(legs.end(), some.begin(), some.end()); };
  if (peak == 1 && points) return {{"ABC1", 0}, {"ABC1_A", 0}, {"A", 2}, {"A_ASS1", 0}, {"ASS1", 0}};
  if (peak == 2 && points) return {{"DBC2", 0}, {"DBC2_D", 0}, {"D", 2}, {"D_DSS2", 0}, {"DSS2", 0}};
  // All peaks' showoff follows the race (its file 1).
  if (peak == 1) legs = {{"ABC1", 0}, {"ABC1_A", 0}};
  if (peak == 3) add(kPeak3), add(std::span(kPeak2).subspan(2));  // from peak 3 it comes down into D, not past peak 2's top
  if (peak == 2) add(kPeak2);
  add(kBottom);
  return legs;
}

// In the events down a whole peak the scripts put a fence with arrows around the finish area of ERA5, which sends riders
// past it on its right. The section's lines are those of the race that ends there and go straight through it. Players see
// the way round; computer riders and whoever follows the course's way have to be led.
struct Fence {
  std::string_view section;
  Vec3 from, to;             // the ends of the part that lines go through, seen from above; the height only tells it from what is above and below
  std::vector<Vec3> around;  // a metre over the snow, as the game's own tests have it: who is put back on a line is put there
};

const std::vector<Fence>& PeakFences() {
  static const std::vector<Fence> kFences = {
      {"ERA5",
       {-1826, 390, 2534},
       {-1853, 305, 2534},
       {{-1875, 354, 2545.5}, {-1873.5, 348, 2541.2}, {-1872, 342, 2537.4}, {-1871.5, 335, 2535}, {-1871, 328, 2533.6}, {-1869.5, 321, 2532.8},
        {-1868, 314, 2532.4}, {-1866, 309.3, 2532.5}, {-1864, 304.7, 2532.6}, {-1862, 300, 2532.8}, {-1859.3, 295.7, 2532.6},
        {-1856.7, 291.3, 2532.1}, {-1854, 287, 2531.3}, {-1850.3, 283.3, 2530.6}, {-1846.7, 279.7, 2530.1}, {-1843, 276, 2529.6},
        {-1838.3, 272.3, 2528.7}, {-1833.7, 268.7, 2527.5}, {-1829, 265, 2526.1}, {-1825.3, 260.7, 2524.6}, {-1821.7, 256.3, 2523.2},
        {-1818, 252, 2521.6}}},
      // In front of DSS2's starting gate, on peak 2's showoff; the section has a line of its own past the gate.
      {"DSS2",
       {1280.5, -1444, -297},
       {1300, -1444, -297},
       {{1277.1, -1436.1, -297.7}, {1275.3, -1446.5, -297.9}, {1278.8, -1461.3, -297.9}, {1280.5, -1465.9, -299.3}, {1288.6, -1475.8, -303.4}, {1296.1, -1484.9, -304.2}}},
  };
  return kFences;
}

// The legs' ways one after another from where riders set off, each one that begins near where the last ended (the
// stretches between sections are in their neighbours' files too, not always alike: of those, the one that the next way
// goes on from). How far it is to the finish is counted back from the last section's own.
online::CourseRoute ChainRoute(const std::vector<online::CourseRoute>& legs, Vec3 start) {
  constexpr float kNearest = 40.0f;  // metres between one way's end and the next one's beginning
  struct Way {
    const online::RouteLine* line;
    size_t leg;
  };
  std::vector<Way> pool;
  online::CourseRoute out;
  for (size_t i = 0; i < legs.size(); ++i) {
    for (const online::RouteLine& w : legs[i].ways) pool.push_back({&w, i});
    out.lines.insert(out.lines.end(), legs[i].lines.begin(), legs[i].lines.end());
  }
  std::vector<bool> used(pool.size(), false);
  std::vector<size_t> chain;
  constexpr float kNoNext = 200.0f;  // what it counts against a way that nothing goes on from
  const auto nextGap = [&](size_t from) {
    float gap = kNoNext;
    for (size_t i = 0; i < pool.size(); ++i) {
      if (!used[i] && i != from) gap = std::min(gap, online::Length(pool[i].line->points.front() - pool[from].line->points.back()));
    }
    return gap;
  };
  for (Vec3 at = start;;) {
    size_t best = pool.size();
    float score = 1e30f;
    for (size_t i = 0; i < pool.size(); ++i) {
      const float d = online::Length(pool[i].line->points.front() - at);
      if (used[i] || d >= kNearest) continue;
      if (const float s = d + nextGap(i); s < score) score = s, best = i;
    }
    if (best == pool.size()) break;
    used[best] = true;
    chain.push_back(best);
    at = pool[best].line->points.back();
  }
  for (const size_t i : chain) out.ways.push_back(*pool[i].line);
  if (!chain.empty() && pool[chain.back()].leg + 1 != legs.size()) log::Warn("SSX 3: a peak's way down stops after {} pieces", chain.size());
  for (size_t i = out.ways.size(); i-- > 0;) {
    if (pool[chain[i]].leg == legs.size() - 1 || i + 1 == out.ways.size()) continue;  // the last section's are its own
    const online::RouteLine& next = out.ways[i + 1];
    out.ways[i].left = next.left + online::LengthOf(out.ways[i]) + online::Length(next.points.front() - out.ways[i].points.back());
  }
  return out;
}

// Where somebody can get to from the tops of some sections, for a freeride, the first of them first: the world's sections are named after the two that they
// lie between ("ARA1_B" leads from ARA1 to the station B), so their names are the map. Path file 0 is the one for riding freely.
std::vector<PeakLeg> FreeLegs(const std::vector<std::string>& sections, const std::vector<std::string>& tops) {
  std::vector<PeakLeg> legs;
  const auto add = [&](std::string_view name) {
    const bool there = std::find(sections.begin(), sections.end(), name) != sections.end();
    if (there && std::none_of(legs.begin(), legs.end(), [&](const PeakLeg& l) { return l.section == name; })) legs.push_back({*std::find(sections.begin(), sections.end(), name), 0});
  };
  for (const std::string& top : tops) add(top);
  for (size_t i = 0; i < legs.size(); ++i) {
    const std::string_view from = legs[i].section;
    if (const size_t between = from.find('_'); between != from.npos) {
      add(from.substr(between + 1));
      continue;
    }
    for (const std::string& s : sections) {
      if (s.size() > from.size() && s.starts_with(from) && s[from.size()] == '_') add(s);
    }
  }
  return legs;
}

// All the ways down from there. How far it is to the end goes by the longest of the ways that a piece goes on to, so that it
// only ever gets less, whichever is taken; it is over at the bottom of a section that leads nowhere.
online::CourseRoute FreeRoute(const std::vector<PeakLeg>& legs, const std::vector<online::CourseRoute>& routes) {
  constexpr float kNearest = 40.0f, kUnknown = 1000.0f;  // m between two pieces; and what is left past one that nothing follows
  const auto leads = [&](size_t from, size_t to) {  // directly, or through the stretch between the two
    const std::string_view a = legs[from].section, b = legs[to].section;
    if (from == to || (b.starts_with(a) && b.size() > a.size() && b[a.size()] == '_')) return true;
    if (a.size() > b.size() && a.ends_with(b) && a[a.size() - b.size() - 1] == '_') return true;
    return std::any_of(legs.begin(), legs.end(), [&](const PeakLeg& l) { return l.section == std::string(a) + "_" + std::string(b); });
  };
  std::vector<bool> ends(legs.size());
  for (size_t i = 0; i < legs.size(); ++i) {
    ends[i] = true;
    for (size_t k = 0; k < legs.size(); ++k) ends[i] = ends[i] && (k == i || !leads(i, k));
  }
  online::CourseRoute out;
  std::vector<size_t> leg;
  for (size_t i = 0; i < routes.size(); ++i) {
    out.lines.insert(out.lines.end(), routes[i].lines.begin(), routes[i].lines.end());
    for (const online::RouteLine& w : routes[i].ways) out.ways.push_back(w), leg.push_back(i);
  }
  enum : u8 { kNew, kOn, kDone };
  std::vector<u8> seen(out.ways.size(), kNew);
  const auto measure = [&](const auto& self, size_t i) -> float {
    online::RouteLine& way = out.ways[i];
    if (seen[i] == kDone || ends[leg[i]]) return way.left;
    if (seen[i] == kOn) return 0.0f;
    seen[i] = kOn;
    float most = 0.0f;
    for (size_t k = 0; k < out.ways.size(); ++k) {
      if (k == i || !leads(leg[i], leg[k])) continue;
      const float gap = online::Length(out.ways[k].points.front() - way.points.back());
      if (gap < kNearest) most = std::max(most, self(self, k) + gap);
    }
    way.left = online::LengthOf(way) + (most > 0.0f ? most : kUnknown);
    seen[i] = kDone;
    return way.left;
  };
  for (size_t i = 0; i < out.ways.size(); ++i) measure(measure, i);
  return out;
}

// One grid of painted areas from those of several sections: where one of them painted, what it painted.
template <class T>
void MergeAreas(const std::vector<online::CourseAreas<T>>& parts, online::CourseAreas<T>& out) {
  constexpr float kMostSide = 1024.0f;  // cells along each side; past that they grow, which the log says
  float minX = 1e30f, minY = 1e30f, maxX = -1e30f, maxY = -1e30f, cell = 1e30f;
  for (const auto& p : parts) {
    if (p.width <= 1 || p.height <= 1) continue;
    minX = std::min(minX, p.originX), minY = std::min(minY, p.originY), cell = std::min(cell, p.cellSize);
    maxX = std::max(maxX, p.originX + p.cellSize * static_cast<float>(p.width)), maxY = std::max(maxY, p.originY + p.cellSize * static_cast<float>(p.height));
  }
  if (parts.empty() || !(cell < 1e30f)) {
    if (!parts.empty()) out = parts[0];
    return;
  }
  if (std::max(maxX - minX, maxY - minY) / cell > kMostSide) {
    log::Detail("SSX 3: the painted areas of a whole peak in cells of {:.0f} m, not {:.0f}", std::max(maxX - minX, maxY - minY) / kMostSide, cell);
    cell = std::max(maxX - minX, maxY - minY) / kMostSide;
  }
  out = {};
  std::vector<size_t> first;  // each one's values, their unpainted last: what is in a section but not painted is as it has it
  for (const auto& p : parts) {
    first.push_back(out.values.size());
    out.values.insert(out.values.end(), p.values.begin(), p.values.end());
  }
  out.values.push_back(parts[0].values.empty() ? T{} : parts[0].values.back());
  const u16 unpainted = static_cast<u16>(out.values.size() - 1);  // and outside them all, the first one's
  out.originX = minX, out.originY = minY, out.cellSize = cell;
  out.width = static_cast<u32>(std::ceil((maxX - minX) / cell)), out.height = static_cast<u32>(std::ceil((maxY - minY) / cell));
  out.cells.assign(size_t{out.width} * out.height, unpainted);
  for (u32 y = 0; y < out.height; ++y) {
    for (u32 x = 0; x < out.width; ++x) {
      const float px = minX + (static_cast<float>(x) + 0.5f) * cell, py = minY + (static_cast<float>(y) + 0.5f) * cell;
      u16& to = out.cells[size_t{y} * out.width + x];
      bool within = false;
      for (size_t i = 0; i < parts.size(); ++i) {
        const auto& p = parts[i];
        if (p.width <= 1 || p.height <= 1 || p.values.empty()) continue;
        const float cx = std::floor((px - p.originX) / p.cellSize), cy = std::floor((py - p.originY) / p.cellSize);
        if (cx < 0.0f || cy < 0.0f || cx >= static_cast<float>(p.width) || cy >= static_cast<float>(p.height)) continue;
        const u16 v = p.cells[static_cast<size_t>(cy) * p.width + static_cast<size_t>(cx)];
        if (v + size_t{1} >= p.values.size()) {  // not painted there: another may be
          if (!within) to = static_cast<u16>(first[i] + p.values.size() - 1), within = true;
          continue;
        }
        to = static_cast<u16>(first[i] + v);
        break;
      }
    }
  }
}

// --- A course ---

// A course is its own section and the stretches that lead to and from it, named after both ends ("A_ARA1", "ARA1_B"):
// the sections the game loads for an event (cSectionMan::mLocationMap).
bool BelongsTo(std::string_view section, std::string_view code) {
  return section == code || (section.starts_with(code) && section.substr(code.size()).starts_with('_')) ||
         (section.ends_with(code) && section.substr(0, section.size() - code.size()).ends_with('_'));
}

class OnlineContent final : public online::Content {
public:
  explicit OnlineContent(std::string filesDir) : filesDir_(std::move(filesDir)) {}

  const char* GameId() const override { return "ssx3"; }
  size_t Players() const override { return online::kMostPlayersHere; }  // the world is loaded around each (Stage)

  online::CourseFacts Facts(std::string_view id) const override { return id.starts_with(kCoursePrefix) ? FactsOf(filesDir_, id.substr(kCoursePrefix.size())) : online::CourseFacts{}; }
  bool LoadCourse(std::string_view id, Course& out, std::string* error) const override {
    const std::string_view code = id.starts_with(kCoursePrefix) ? id.substr(kCoursePrefix.size()) : std::string_view{};
    for (int peak = 1; peak <= 3; ++peak) {
      if (code == std::format("PEAK{}", peak)) return LoadPeak(id, peak, std::nullopt, out, error);
    }
    if (code == kMountain) return LoadPeak(id, kWholeMountain, online::EventKind::Freeride, out, error);
    const std::vector<games::ssx3::EventCourse>& courses = games::ssx3::EventCourses();
    const auto known = std::find_if(courses.begin(), courses.end(), [&](const games::ssx3::EventCourse& c) { return !code.empty() && code == c.code; });
    if (known == courses.end()) {
      if (error) *error = std::format("SSX 3 has no course {}", id);
      return false;
    }
    WorldFile world;
    if (!world.Open(platform::JoinPath(filesDir_, "DATA/WORLDS/BAM.BIG"), error)) return false;
    out = {};
    out.id = id;
    out.name = known->name;
    std::vector<WorldResource> resources, sky;
    for (const std::string& section : world.SectionNames()) {
      if (BelongsTo(section, code) && !world.ReadSection(section, resources, error)) return false;
    }
    if (resources.empty()) {
      if (error) *error = std::format("the world has no section for {}", id);
      return false;
    }
    // Each peak has one sky, named by the letter its courses start with.
    if (!world.ReadSection(std::string(code.substr(0, 1)) + "SKY", sky, error)) return false;
    EffectTextures effects(filesDir_);
    const LightSets lights(filesDir_);
    Build(resources, false, effects, LocationOf(code), out);
    Build(sky, true, effects, -1, out);
    if (code.substr(1).starts_with("HP")) {  // cRider::isOnHalfPipeCourse
      for (online::GroundPatch& patch : out.ground) patch.halfpipe = true;
    }

    // The course's own section has the start and the painted areas; the stretches beside it have theirs.
    for (const WorldResource& r : resources) {
      if (r.type == WorldResourceType::Instance || r.type == WorldResourceType::Patch) continue;
      if (r.type == WorldResourceType::WorldPainter && SectionName(world, r.id) == code) ReadPainter(r.data, lights, effects, out);
      // Its first path file; the others are for races down the whole peak.
      if (r.type == WorldResourceType::Paths && SectionName(world, r.id) == code && (r.id >> 8) == 0) ReadRoute(r.data, out);
    }
    out.route.gate = HasGate(ssx3::LocationOf(id));
    if (online::Length(out.startDirection) == 0.0f) {
      log::Warn("SSX 3: {} has no start; looking from its first surface", code);
      if (!out.world.parts.empty()) out.start = out.world.parts[0].centre;
      out.startDirection = {1.0f, 0.0f, 0.0f};
    }
    return online::ValidCourse(out, error);
  }

  bool LoadCharacter(std::string_view id, std::string_view outfit, online::Character& out, std::string* error) const override {
    const std::string_view key = RiderKey(id);
    out = {};
    out.id = std::string(kRiderPrefix) + std::string(key);
    return LoadRider(filesDir_, key, outfit, out, error, nullptr, modOutfits_);
  }
  bool CanPaint() const override { return true; }
  bool LoadPainted(std::string_view id, std::string_view clothes, const std::map<std::string, Image>& paint, online::Character& out, std::vector<online::OutfitTexture>& textures, std::string* error) const override {
    out = {}, textures.clear();
    out.id = std::string(kRiderPrefix) + std::string(RiderKey(id));
    const online::Painting painting{paint, textures};
    return LoadRider(filesDir_, RiderKey(id), clothes, out, error, &painting, modOutfits_);
  }
  std::unique_ptr<online::Wardrobe> OpenClothes(std::string_view id, std::string_view clothes, std::string* error) const override {
    return ssx3::OpenClothes(filesDir_, RiderKey(id), clothes, error);
  }
  void SetModOutfits(std::vector<online::ModOutfit> outfits) override { modOutfits_ = std::move(outfits); }
  u8 PaintWhite() const override { return 128; }  // the most that its riders wear; only what they mirror gets brighter

  std::unique_ptr<online::Wardrobe> OpenWardrobe(std::string_view id, std::string_view outfit, std::string* error) const override {
    return ssx3::OpenWardrobe(filesDir_, RiderKey(id), outfit, error, modOutfits_, BoardGames());
  }
  void SetModBoards(std::vector<online::ModBoard> boards) override { modBoards_ = std::move(boards); }
  std::vector<online::RidersBoards> Boards() const override {
    std::vector<online::RidersBoards> all = EveryonesBoards(filesDir_);
    if (std::optional<online::RidersBoards> mods = online::ModBoardsForOthers(modBoards_, BoardTypes())) all.push_back(std::move(*mods));
    return all;
  }
  std::vector<online::BoardType> BoardTypes() const override {
    std::vector<online::BoardType> types;
    for (const BoardModel& m : kBoardModels) types.push_back({std::string(kBoardPrefix) + m.code, m.name});
    return types;
  }
  bool LoadBoard(std::string_view typeId, const std::map<std::string, Image>& paint, online::Figure& out, std::vector<online::OutfitTexture>& textures, std::string* error) const override {
    out = {}, textures.clear();
    for (const BoardModel& m : kBoardModels) {
      if (typeId.starts_with(kBoardPrefix) && typeId.substr(kBoardPrefix.size()) == m.code) return ssx3::LoadBoard(filesDir_, m, {paint, textures, true}, out, error);
    }
    if (error) *error = std::format("SSX 3 has no boards called {}", typeId);
    return false;
  }
  bool LoadRiderBoard(std::string_view id, online::Figure& out, std::string* error) const override {
    const auto which = online::BoardFor(id);
    if (which) return ssx3::LoadRiderBoard(filesDir_, which->first, which->second + 1, out, error);
    return online::LoadModBoard(*this, modBoards_, id, out, error);
  }

  bool HasDressingRoom() const override { return true; }
  std::unique_ptr<online::DressingRoom> LoadDressingRoom(std::string_view id, std::string* error) const override {
    return LoadEquipScreen(filesDir_, RiderKey(id), modOutfits_, error);
  }

  std::unique_ptr<online::Standing> Stand(const online::Character& character, std::string* error) const override {
    return StandRider(filesDir_, character, LightSets(filesDir_).Named(FrontEndLight(character)), error);
  }

  // The gondola that takes riders up the mountain between two peaks, from the section of the world that the game's scenes
  // of it play in. It hangs in the sky of the course's peak, and its roof and each of its walls are by themselves, to be
  // left out while they are in the way.
  bool LoadWaitingRoom(std::string_view courseId, online::WaitingRoom& out, std::string* error) const override {
    constexpr u32 kGondola = 1;  // of the section's two things; the other is the aircraft to the last peak
    // Of the cabin, from where it hangs. Its long sides face along x.
    constexpr float kMiddle = 0.41f, kFloor = -6.06f, kRoof = 1.82f;
    // Its long walls, its ends and the slanting ones between them, their insides that far from the middle.
    struct Side {
      online::Vec3 out;
      float away;
    };
    constexpr Side kSides[] = {  // and the roof
        {{-1.0f, 0.0f}, 1.2f}, {{1.0f, 0.0f}, 1.2f}, {{0.0f, 1.0f}, 2.33f}, {{0.0f, -1.0f}, 2.33f}, {{0.632f, 0.775f}, 2.16f}, {{0.632f, -0.775f}, 2.16f}, {{-0.632f, 0.775f}, 2.16f}, {{-0.632f, -0.775f}, 2.16f}, {{0.0f, 0.0f, 1.0f}, kRoof}};
    constexpr float kRoofHides = 0.85f;  // m over it from where the camera looks past it at whoever is furthest
    WorldFile world;
    if (!world.Open(platform::JoinPath(filesDir_, "DATA/WORLDS/BAM.BIG"), error)) return false;
    std::vector<WorldResource> resources, sky;
    if (!world.ReadSection("TRANSP", resources, error) || !world.ReadSection(SkyOf(courseId), sky, error)) return false;
    std::optional<online::Vec3> hangs;
    // Its scripts hide it until a scene begins.
    std::erase_if(resources, [&](const WorldResource& r) {
      if (r.type == WorldResourceType::Scripts) return true;
      if (r.type != WorldResourceType::Instance) return false;
      if ((r.id >> 8) != kGondola || r.data.size() < 0x50) return true;
      hangs = ReadPlacement(Bytes(r.data), 0x10).offset;
      return false;
    });
    out = {};
    Course& course = out.course;
    course.id = "ssx3/room/gondola/" + SkyOf(courseId), course.name = "Gondola";
    EffectTextures effects(filesDir_);
    Build(resources, false, effects, -1, course);
    if (!hangs || course.world.parts.empty()) {
      if (error) *error = "the world has no gondola";
      return false;
    }
    Build(sky, true, effects, -1, course);
    const LightSets lights(filesDir_);
    for (const WorldResource& r : resources) {
      if (r.type == WorldResourceType::WorldPainter) ReadPainter(r.data, lights, effects, course);
    }
    course.details = nullptr;  // nothing happens here
    course.ground.clear(), course.solids.clear(), course.solidShapes.clear(), course.rails.clear();

    // What reaches from the floor up along one side, but not the benches in front of it, is that side's wall.
    const auto wallOf = [&](const online::Vec3 (&corners)[3]) -> i32 {
      constexpr float kNearIt = 0.05f;  // m
      const bool onFloor = std::all_of(corners, corners + 3, [](online::Vec3 at) { return at.z < kNearIt; });
      if (onFloor) return -1;
      if (std::all_of(corners, corners + 3, [](online::Vec3 at) { return at.z > kRoof; })) return static_cast<i32>(std::size(kSides)) - 1;
      i32 best = -1;
      float furthest = -kNearIt;
      for (size_t i = 0; i + 1 < std::size(kSides); ++i) {
        float least = 1e9f;
        for (const online::Vec3 at : corners) least = std::min(least, online::Dot(at, kSides[i].out) - kSides[i].away);
        if (least > furthest) furthest = least, best = static_cast<i32>(i);
      }
      return best;
    };
    online::CourseMesh& mesh = course.world;
    const i32 firstWall = static_cast<i32>(course.things.size());
    std::vector<u32> kept;
    std::vector<online::CoursePart> parts;
    for (const online::CoursePart& part : mesh.parts) {
      std::array<std::vector<u32>, std::size(kSides) + 1> split;  // the last is what always stays
      for (u32 i = 0; i + 2 < part.indexCount && size_t{part.firstIndex} + i + 2 < mesh.indices.size(); i += 3) {
        const u32* corner = &mesh.indices[part.firstIndex + i];
        if (std::any_of(corner, corner + 3, [&](u32 v) { return v >= mesh.vertices.size(); })) continue;
        const auto inCabin = [&](u32 v) { return mesh.vertices[v].position - *hangs - online::Vec3{kMiddle, 0.0f, kFloor}; };
        const online::Vec3 corners[] = {inCabin(corner[0]), inCabin(corner[1]), inCabin(corner[2])};
        const i32 wall = part.thing < 0 && part.motion < 0 ? wallOf(corners) : -1;
        std::vector<u32>& to = split[wall < 0 ? std::size(kSides) : static_cast<size_t>(wall)];
        to.insert(to.end(), corner, corner + 3);
      }
      for (size_t i = 0; i < split.size(); ++i) {
        if (split[i].empty()) continue;
        online::CoursePart& to = parts.emplace_back(part);
        to.firstIndex = static_cast<u32>(kept.size()), to.indexCount = static_cast<u32>(split[i].size());
        kept.insert(kept.end(), split[i].begin(), split[i].end());
        if (i == std::size(kSides)) continue;
        to.thing = firstWall + static_cast<i32>(i), to.piece = 0;
        to.centre = {};
        for (const u32 v : split[i]) to.centre = to.centre + mesh.vertices[v].position * (1.0f / static_cast<float>(split[i].size()));
      }
    }
    mesh.indices = std::move(kept);
    mesh.parts = std::move(parts);
    course.things.resize(course.things.size() + std::size(kSides), {.pieces = {online::Placement{}}});

    // Make room: the benches, poles and corners at each end move outward as they are, the walls, floor and roof between them
    // stretch, and the straps that hang there go along with the end they are nearer to.
    constexpr float kEnds = 1.0f;  // where the ends begin, at the edge of a window
    const auto stretched = [&](online::Vec3 at) {
      const float y = at.y - hangs->y;
      return online::Vec3{at.x, at.y + std::clamp(y / kEnds, -1.0f, 1.0f) * kLongerGondola, at.z};
    };
    constexpr float kLowest = 0.05f;  // m over the floor, of what isn't part of it
    std::vector<u8> loose(mesh.vertices.size());
    for (const online::CoursePart& part : mesh.parts) {
      if (part.thing >= firstWall) continue;
      for (u32 i = 0; i < part.indexCount; ++i) {
        const u32 v = mesh.indices[part.firstIndex + i];
        const float over = mesh.vertices[v].position.z - hangs->z - kFloor;
        loose[v] = over > kLowest && over < kRoof;
      }
    }
    for (size_t i = 0; i < mesh.vertices.size(); ++i) {
      online::Vec3& at = mesh.vertices[i].position;
      if (loose[i]) at.y += at.y < hangs->y ? -kLongerGondola : kLongerGondola;
      else at = stretched(at);
    }
    for (online::CoursePart& part : mesh.parts) part.centre = stretched(part.centre);

    // From its middle, on the floor; at first it is looked at from -x and what is right in the picture is towards -y.
    const online::Vec3 middle = *hangs + online::Vec3{kMiddle, 0.0f, kFloor};
    out.origin = middle;
    out.underCourseSky = true;
    out.ride = GondolaRide(filesDir_);
    out.camera = {.position = middle + online::Vec3{-10.9f, -1.6f, 4.2f}, .yaw = 0.38f, .pitch = -0.285f, .fieldOfView = 0.68f};
    out.middle = middle + online::Vec3{0.0f, 0.0f, 0.9f};
    out.lowest = -0.05f, out.highest = 0.8f;  // the sky has no bottom
    for (size_t i = 0; i < std::size(kSides); ++i) {
      const bool roof = kSides[i].out.z > 0.0f;
      out.walls.push_back({firstWall + static_cast<i32>(i), middle + kSides[i].out * (roof ? kRoof + kRoofHides : kSides[i].away + std::abs(kSides[i].out.y) * kLongerGondola), kSides[i].out});
    }
    // Two rows between the benches, the back one seen between those in front.
    constexpr online::Vec3 kPlaces[] = {{-0.9f, 0.1f}, {0.7f, -0.3f}, {-0.8f, -0.7f}, {0.8f, 0.5f}, {-0.8f, 0.9f}, {0.7f, -1.0f}, {0.0f, 0.35f}, {0.0f, -0.6f}};
    for (const online::Vec3 place : kPlaces) {
      const online::Vec3 at = middle + place, way = out.camera.position - at;
      out.places.push_back({at, ssx::same::Atan2(way.y, way.x)});
    }
    course.start = out.places[0].at, course.startDirection = {-1.0f, 0.0f, 0.0f};
    return online::ValidCourse(course, error);
  }

  bool LoadSky(std::string_view courseId, Course& out, std::string* error) const override {
    WorldFile world;
    std::vector<WorldResource> sky;
    if (!world.Open(platform::JoinPath(filesDir_, "DATA/WORLDS/BAM.BIG"), error) || !world.ReadSection(SkyOf(courseId), sky, error)) return false;
    out = {};
    out.id = "ssx3/sky/" + SkyOf(courseId), out.name = "Sky";
    EffectTextures effects(filesDir_);
    Build(sky, true, effects, -1, out);
    if (out.sky.parts.empty()) {
      if (error) *error = std::format("the world has no sky for {}", courseId);
      return false;
    }
    return online::ValidCourse(out, error);
  }

  bool LoadCourseFor(std::string_view id, online::EventKind kind, Course& out, std::string* error) const override {
    const std::string_view code = id.starts_with(kCoursePrefix) ? id.substr(kCoursePrefix.size()) : std::string_view{};
    for (int peak = 1; peak <= 3; ++peak) {
      if (code == std::format("PEAK{}", peak)) return LoadPeak(id, peak, kind, out, error);
    }
    if (code == kMountain) return LoadPeak(id, kWholeMountain, online::EventKind::Freeride, out, error);
    if (kind == online::EventKind::Freeride && std::any_of(games::ssx3::EventCourses().begin(), games::ssx3::EventCourses().end(), [&](const auto& c) { return code == c.code; })) {
      return LoadPeak(id, 0, kind, out, error);
    }
    return LoadCourse(id, out, error);
  }

private:
  // The section with the sky over a course: each peak has one, named by the letter its courses start with. Over a course
  // that isn't known, the first peak's.
  static std::string SkyOf(std::string_view id) {
    const std::string_view code = id.starts_with(kCoursePrefix) ? id.substr(kCoursePrefix.size()) : std::string_view{};
    for (int peak = 1; peak <= 3; ++peak) {
      if (code == std::format("PEAK{}", peak)) return std::string(PeakLegs(peak, false).front().section.substr(0, 1)) + "SKY";
    }
    if (code == kMountain) return "ESKY";
    const std::vector<games::ssx3::EventCourse>& courses = games::ssx3::EventCourses();
    const bool known = !code.empty() && std::any_of(courses.begin(), courses.end(), [&](const games::ssx3::EventCourse& c) { return code == c.code; });
    return (known ? std::string(code.substr(0, 1)) : std::string("A")) + "SKY";
  }

  // For a freeride, the mountain from the top of the peak, or of the course (`peak` 0), down: every section that can be got to.
  // The whole mountain is that from the top of every peak, with each location's session points for its map.
  // A whole peak: the sections its race or its showoff goes through (without `kind`, both), with their ways down.
  bool LoadPeak(std::string_view id, int peak, std::optional<online::EventKind> kind, Course& out, std::string* error) const {
    WorldFile world;
    if (!world.Open(platform::JoinPath(filesDir_, "DATA/WORLDS/BAM.BIG"), error)) return false;
    out = {};
    out.id = id;
    const bool whole = peak == kWholeMountain;
    out.name = whole ? "Big Mountain" : peak == 3 ? "All Peaks" : std::format("Peak {}", peak);
    const bool freely = kind == online::EventKind::Freeride;
    const std::string top = whole ? "EBC3" : peak ? std::format("{}BC{}", "ADE"[peak - 1], peak) : std::string(id.substr(kCoursePrefix.size()));
    for (const games::ssx3::EventCourse& c : games::ssx3::EventCourses()) {
      if (!peak && top == c.code) out.name = c.name;
    }
    const bool racing = kind != online::EventKind::Slopestyle, showing = kind != online::EventKind::Race && kind != online::EventKind::TimeChallenge && !freely;
    const std::vector<PeakLeg> race = freely ? FreeLegs(world.SectionNames(), whole ? std::vector<std::string>{top, "DBC2", "ABC1"} : std::vector{top}) : racing ? PeakLegs(peak, false) : std::vector<PeakLeg>{}, points = showing ? PeakLegs(peak, true) : std::vector<PeakLeg>{};
    std::vector<std::string_view> sections;
    for (const auto* legs : {&race, &points}) {
      for (const PeakLeg& leg : *legs) {
        if (std::find(sections.begin(), sections.end(), leg.section) == sections.end()) sections.push_back(leg.section);
      }
    }
    if (sections.empty()) {
      if (error) *error = std::format("the world has no section {}", top);
      return false;
    }
    std::vector<WorldResource> resources, sky;
    // Held, it can be unpacked by several threads; what they find goes together in the sections' order.
    if (!world.Hold()) log::Warn("SSX Online: the world isn't kept in memory; the race reads it as it goes on");
    std::vector<std::vector<WorldResource>> found(sections.size());
    std::vector<std::string> wrong(sections.size());
    const auto unpack = [&](size_t i) { world.ReadSection(sections[i], found[i], &wrong[i]); };
    if (world.Held()) AtOnce(sections.size(), unpack);
    else for (size_t i = 0; i < sections.size(); ++i) unpack(i);
    for (size_t i = 0; i < sections.size(); ++i) {
      if (!wrong[i].empty()) {
        if (error) *error = wrong[i];
        return false;
      }
      std::move(found[i].begin(), found[i].end(), std::back_inserter(resources));
      found[i] = {};
    }
    if (!world.ReadSection(std::string(sections.front().substr(0, 1)) + "SKY", sky, error)) return false;  // the start's
    EffectTextures effects(filesDir_);
    const LightSets lights(filesDir_);
    Build(resources, false, effects, LocationOf(top), out, world.Held());
    Build(sky, true, effects, -1, out);
    // The game streams a peak's sections in and out as riders go down it (cSectionMan), so that the rest of the mountain
    // isn't there to be seen. Here all of it is, and only what is near is drawn.
    constexpr float kPeakSight = 1500.0f;  // m
    out.look.drawDistance = kPeakSight;

    // Each section's painted areas, then one grid of them all.
    std::vector<online::CourseAreas<online::CourseRiderLight>> riderLight;
    std::vector<online::CourseAreas<online::CourseFog>> fog;
    std::vector<online::CourseAreas<online::CourseGlow>> glow;
    std::vector<online::CourseAreas<online::CourseTint>> tint;
    std::vector<online::CourseAreas<online::CourseSun>> sun;
    std::vector<online::CourseAreas<online::CourseSnowfall>> snowfall;
    std::vector<online::CourseAreas<online::CourseWind>> wind;
    std::vector<online::CourseAreas<online::CourseGlitter>> glitter;
    for (const WorldResource& r : resources) {
      if (r.type != WorldResourceType::WorldPainter) continue;
      out.flares.clear();
      ReadPainter(r.data, lights, effects, out);
      riderLight.push_back(out.riderLight), fog.push_back(out.fog), glow.push_back(out.glow), tint.push_back(out.tint);
      sun.push_back(out.sun), snowfall.push_back(out.snowfall), wind.push_back(out.wind), glitter.push_back(out.glitter);
    }
    AtOnce(8, [&](size_t i) {
      switch (i) {
        case 0: MergeAreas(riderLight, out.riderLight); break;
        case 1: MergeAreas(fog, out.fog); break;
        case 2: MergeAreas(glow, out.glow); break;
        case 3: MergeAreas(tint, out.tint); break;
        case 4: MergeAreas(sun, out.sun); break;
        case 5: MergeAreas(snowfall, out.snowfall); break;
        case 6: MergeAreas(wind, out.wind); break;
        case 7: MergeAreas(glitter, out.glitter); break;
      }
    });

    // Where riders set off is the first section's; then the ways down.
    std::vector<SceneThings::MountainPart> parts;
    const auto routeOf = [&](const std::vector<PeakLeg>& legs) {
      std::vector<online::CourseRoute> found;
      for (const PeakLeg& leg : legs) {
        Course part;
        std::vector<SceneThings::Session> sessions;
        for (const WorldResource& r : resources) {
          if (r.type == WorldResourceType::Paths && SectionName(world, r.id) == leg.section && (r.id >> 8) == leg.pathFile && !r.data.empty()) {
            const bool started = ReadRoute(r.data, part, &sessions);
            if (&leg == &legs.front() && started) out.start = part.start, out.startDirection = part.startDirection, out.starts = part.starts;
          }
        }
        for (const Fence& fence : PeakFences()) {
          if (freely || fence.section != leg.section) continue;
          for (auto* lines : {&part.route.lines, &part.route.ways}) {
            for (online::RouteLine& line : *lines) online::LeadRound(line, fence.from, fence.to, fence.around);
          }
        }
        // What leads from one location to the next is the upper one's, as the game goes over to the next at its end.
        const std::string_view of = leg.section.substr(0, leg.section.find('_'));
        if (const int location = whole ? LocationOf(of) : -1; location >= 0) {
          auto p = std::find_if(parts.begin(), parts.end(), [&](const auto& m) { return m.location == location; });
          if (p == parts.end()) p = parts.insert(parts.end(), {.location = location});
          if (of == leg.section) p->sessions = std::move(sessions);
          for (const online::RouteLine& way : part.route.ways) p->ways.push_back(way.points);
        }
        // Down a whole peak the game gives no time at them (cRider::flagEventPathCheckpoint).
        for (online::RouteLine& way : part.route.ways) std::erase_if(way.marks, [](const online::RouteMark& m) { return m.kind == online::RouteMark::Kind::Checkpoint; });
        found.push_back(std::move(part.route));
      }
      return freely ? FreeRoute(legs, found) : ChainRoute(found, out.start);
    };
    if (!race.empty()) out.route = routeOf(race);
    if (whole) {
      size_t count = 0;
      for (const auto& p : parts) count += p.sessions.size();
      log::Debug("SSX 3: {} locations on the mountain, with {} session points", parts.size(), count);
      if (out.details) std::const_pointer_cast<SceneThings>(std::static_pointer_cast<const SceneThings>(out.details))->SetMountain(std::move(parts));  // which Build has just made
    }
    if (!points.empty()) out.pointsRoute = routeOf(points);
    if (race.empty()) out.route = out.pointsRoute;
    out.route.gate = out.pointsRoute.gate = HasGate(ssx3::LocationOf(id));
    log::Debug("SSX 3: peak {}: {} sections, a race in {} pieces{}", peak, sections.size(), out.route.ways.size(),
               out.pointsRoute.Known() ? std::format(", a showoff in {}", out.pointsRoute.ways.size()) : std::string());
    if (online::Length(out.startDirection) == 0.0f) {
      if (error) *error = std::format("{} has no start", id);
      return false;
    }
    return online::ValidCourse(out, error);
  }

  // Of another game's riders it is their whole id, which nobody here has.
  static std::string_view RiderKey(std::string_view id) {
    return id.empty() ? kUsualRider : id.starts_with(kRiderPrefix) ? id.substr(kRiderPrefix.size()) : id;
  }
  static std::string_view SectionName(const WorldFile& world, u32 id) {
    const size_t section = id & 0xFF;
    return section < world.SectionNames().size() ? std::string_view(world.SectionNames()[section]) : std::string_view{};
  }

  // The location (eBELocationID) the game knows a course by: its place in the game's table, by its file's name.
  static int LocationOf(std::string_view code) {
    for (const game::tBELocationDB& l : game::cBELibrary::locationDB) {
      if (code == l.fileName) return l.locationID;
    }
    return -1;
  }

  // `location` is the course's, for its world to be loaded by the game's code during the race; `stream` the world's bytes,
  // if the race is to have them at hand.
  void Build(const std::vector<WorldResource>& resources, bool sky, EffectTextures& effects, int location, Course& out,
             const std::shared_ptr<const std::vector<u8>>& stream = nullptr) const {
    TextureList textures, lightMaps;
    Records records;
    std::unordered_map<u32, const std::vector<u8>*> clouds;
    textures.Add(resources, WorldResourceType::Shape, out.textures);
    lightMaps.Add(resources, WorldResourceType::LightMap, out.lightMaps);
    auto things = std::make_shared<SceneThings>();
    for (const WorldResource& r : resources) {
      const Bytes d(r.data);
      if (r.type == WorldResourceType::Material) records.materials[r.id] = {d.I16(0), d.I16(2), d.U32(0xC)};
      else if (r.type == WorldResourceType::Model) records.models[r.id] = &r.data;
      else if (r.type == WorldResourceType::ParticleModel) clouds[r.id] = &r.data;
      else if (r.type == WorldResourceType::CollideModel) records.solids[r.id] = &r.data;
      else if (r.type == WorldResourceType::Spline) {
        online::CoursePath path;
        if (!ReadPath(r.data, path)) continue;
        records.paths[r.id] = static_cast<i32>(out.paths.size());
        out.paths.push_back(std::move(path));
      } else if (r.type == WorldResourceType::CameraZones && !sky) {
        things->AddCameraZones(r.data);
      } else if (r.type == WorldResourceType::Sounds && !sky) {
        things->AddSounds(r.data);
      } else if (r.type == WorldResourceType::SoundBank && !sky) {
        things->AddBank(r.id, r.data);
      } else if (r.type == WorldResourceType::Instance && !sky && d.Has(0x10, 0x40)) {
        things->SetStands(r.id, {d.F32(0x40), d.F32(0x44), d.F32(0x48)});  // its transform's offset (tInstanceRecord::m_fmTransform)
      } else if (r.type == WorldResourceType::Scripts && !sky) {
        records.scripts.Run(r.id & 0xFF, r.data);
      }
    }
    if (!sky) {
      for (const WorldResource& r : resources) {  // in the world's order, which is the same for everyone
        const auto path = records.paths.find(r.id);
        // The flags of cOverlapList::splineIntersect and cRailslideMotion::step.
        constexpr u32 kRail = 1, kSlippery = 4;
      constexpr float kRailReach = 0.5f;  // cRider::isRailBoardIntersect's: many are trunks and pipes a metre wide
        const SceneScripts::Spline spline = records.scripts.OfSpline(r.id);
        if (r.type != WorldResourceType::Spline || path == records.paths.end() || (spline.flags & kRail) == 0) continue;
        out.rails.push_back({path->second, KindOf(spline.surface, online::GroundKind::Metal), (spline.flags & kSlippery) != 0, static_cast<i32>(r.id), true, kRailReach});
      }
    }
    if (!sky) {
      records.crowd = ReadCrowd(out);
    }

    const i32 glint = sky ? -1 : effects.Find("spec", out);
    InstanceReader instances(records, textures, effects, out);
    for (const WorldResource& r : resources) {
      if (r.type == WorldResourceType::Patch && !sky) AddPatch(r.data, textures, lightMaps, glint, out);
      if (r.type == WorldResourceType::Instance) instances.NoteCarried(r.id);
      if (r.type == WorldResourceType::Halo) AddLampHalo(r.data, effects, out);
      if (r.type == WorldResourceType::Light && !sky) AddLamp(r.data, out);
      if (r.type == WorldResourceType::ParticleInstance) AddCloud(r.data, clouds, effects, out);
    }
    for (const bool carried : {false, true}) {
      for (const WorldResource& r : resources) {
        if (r.type == WorldResourceType::Instance && instances.Carried(r.id) == carried) instances.Add(r.id, r.data, !sky, sky ? out.sky : out.world);
      }
    }
    if (!sky) {
      things->SetWorld(filesDir_, platform::JoinPath(filesDir_, "DATA/WORLDS/BAM.BIG"), location);
      things->HoldWorld(stream);
      out.details = std::move(things);
    }
  }

  // The pictures of people cheering, which the game shows one after the other wherever a crowd sits.
  i32 ReadCrowd(Course& out) const {
    constexpr float kTicksEach = 3.0f;
    std::vector<u8> bytes;
    std::vector<games::common::ShapeImage> shapes;
    if (!platform::ReadFile(platform::JoinPath(filesDir_, "DATA/TEXTURES/CRWD.SSH"), bytes) || !games::common::ReadShapeFile(bytes, shapes)) return -1;
    online::CourseFlipbook book{.perSecond = kTicksPerSecond / kTicksEach};
    for (games::common::ShapeImage& shape : shapes) {
      if (shape.image.Empty()) continue;
      if (shape.storedAlpha) WidenAlpha(shape.image);
      book.textures.push_back(static_cast<i32>(out.textures.size()));
      out.textures.push_back(std::move(shape.image));
    }
    if (book.textures.empty()) return -1;
    out.flipbooks.push_back(std::move(book));
    return static_cast<i32>(out.flipbooks.size() - 1);
  }

  std::string filesDir_;
  std::vector<online::ModOutfit> modOutfits_;
  std::vector<online::ModBoard> modBoards_;
};

}  // namespace

std::string OnlineCourseId(std::string_view code) { return std::string(kCoursePrefix) + std::string(code); }
std::string OnlinePeakCourseId(int peak) { return std::string(kCoursePrefix) + std::format("PEAK{}", std::clamp(peak, 1, 3)); }
std::string OnlineMountainCourseId() { return std::string(kCoursePrefix) + std::string(kMountain); }
std::string OnlineRiderId(std::string_view key) { return std::string(kRiderPrefix) + std::string(key); }

std::unique_ptr<online::Content> MakeOnlineContent(std::string filesDir) {
  return std::make_unique<OnlineContent>(std::move(filesDir));
}

void StoredWorldTextures(const std::string& filesDir, const std::function<void(u32 number, const games::common::RawShape& shape)>& with) {
  WorldFile world;
  std::string error;
  if (!world.Open(platform::JoinPath(filesDir, "DATA/WORLDS/BAM.BIG"), &error)) return;
  std::set<u32> done;  // sections repeat those they share
  std::vector<WorldResource> resources;
  for (const std::string& section : world.SectionNames()) {
    resources.clear();
    if (!world.ReadSection(section, resources, &error)) log::Warn("SSX 3: {}", error);
    for (const WorldResource& r : resources) {
      if (r.type == WorldResourceType::Shape && done.insert(r.id >> 8).second) with(r.id >> 8, StoredTexture(r.data));
    }
  }
}

void WorldTextures(const std::string& filesDir, const std::function<void(u32 number, Image image)>& with) {
  StoredWorldTextures(filesDir, [&](u32 number, const games::common::RawShape& shape) {
    Image image;
    if (!games::common::DecodeRawShape(shape, image)) return;
    WidenAlpha(image);
    with(number, std::move(image));
  });
}

}  // namespace ssx::online::ssx3
