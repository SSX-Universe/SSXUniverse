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
//   graphics_3d.cpp (what the glow and tint settings do).
#include "ssx/games/ssx3/online/content.h"

#include "bytes.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/games/ssx3/online/world_file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <unordered_map>

namespace ssx::games::ssx3 {
namespace {

using online::Course;
using online::CourseBlend;
using online::CourseMaterial;
using online::CourseMesh;
using online::CourseVertex;
using online::kLightOne;
using online::Vec3;

constexpr float kMetres = 0.01f;  // the game's unit is a centimetre
constexpr float kTicksPerSecond = 60.0f;
constexpr std::string_view kCoursePrefix = "ssx3/course/";

// Rows as the game keeps them: a point is a row vector, so the last row moves it.
struct Matrix {
  Vec3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}, offset;

  Vec3 Point(Vec3 p) const { return x * p.x + y * p.y + z * p.z + offset; }
  Vec3 Direction(Vec3 p) const { return x * p.x + y * p.y + z * p.z; }
};

Matrix ReadMatrix(const Bytes& d, size_t at) { return {d.V3(at), d.V3(at + 16), d.V3(at + 32), d.V3(at + 48)}; }

// First `first`, then `then`.
Matrix Combine(const Matrix& first, const Matrix& then) {
  return {then.Direction(first.x), then.Direction(first.y), then.Direction(first.z), then.Point(first.offset)};
}

// Finds or adds a material, so that equal ones are drawn together.
u32 MaterialIndex(Course& course, const CourseMaterial& material) {
  const auto found = std::find(course.materials.begin(), course.materials.end(), material);
  if (found != course.materials.end()) return static_cast<u32>(found - course.materials.begin());
  course.materials.push_back(material);
  return static_cast<u32>(course.materials.size() - 1);
}

// The flags' texture clamping, the same for patches and materials.
void SetClamp(u32 flags, CourseMaterial& m) {
  m.clampU = (flags & 0x80000) != 0;
  m.clampV = (flags & 0x100000) != 0;
}

Vec3 PartCentre(const CourseMesh& mesh, size_t firstVertex) {
  if (mesh.vertices.size() <= firstVertex) return {};
  Vec3 low = mesh.vertices[firstVertex].position, high = low;
  for (size_t i = firstVertex; i < mesh.vertices.size(); ++i) {
    const Vec3 p = mesh.vertices[i].position;
    low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
    high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
  }
  return (low + high) * 0.5f;
}

// --- Textures ---

// A texture's or light map's record: a 128-byte header, the pixels, then for indexed ones a second header and the
// palette. Alpha comes out as the console has it, 128 for 1.0.
bool DecodeTexture(const std::vector<u8>& data, Image& out, std::string* error) {
  constexpr size_t kHeader = 0x80;
  const Bytes d(data);
  common::RawShape shape;
  shape.format = d.U8(0);
  shape.width = d.U16(4);
  shape.height = d.U16(6);
  shape.swizzled = true;
  shape.pixels = d.From(kHeader);
  if (shape.format == 1 || shape.format == 2) {
    shape.palette = d.From(size_t{d.U24(1)} + kHeader);
    shape.paletteSwizzled = shape.format == 2;
  }
  return common::DecodeRawShape(shape, out, error);
}

// Textures by the number the records use, added to the course once.
struct TextureList {
  std::unordered_map<u32, i32> index;

  void Add(const WorldResource& r, bool lightMap, std::vector<Image>& images) {
    const u32 number = r.id >> 8;  // without the section: textures are numbered over the whole mountain
    if (index.contains(number)) return;  // the pieces a course is streamed in repeat those they share
    Image image;
    std::string why;
    if (!DecodeTexture(r.data, image, &why)) {
      log::Warn("SSX 3: texture {} is left out: {}", number, why);
      return;
    }
    if (!lightMap) {  // a light map keeps the console's scale, which is also the engine's
      for (size_t i = 3; i < image.rgba.size(); i += 4) image.rgba[i] = static_cast<u8>(std::min(255, image.rgba[i] * 2));
    }
    index[number] = static_cast<i32>(images.size());
    images.push_back(std::move(image));
  }
  i32 Find(i32 number) const {
    const auto found = number < 0 ? index.end() : index.find(static_cast<u32>(number));
    return found == index.end() ? -1 : found->second;
  }
};

// --- The surface ---

// A bicubic patch as a grid of triangles, finer than the console's closest level (7 steps a side). Every patch has the
// same number of steps, so neighbours meet without gaps.
constexpr u32 kPatchSteps = 12;

void AddPatch(const std::vector<u8>& data, const TextureList& textures, const TextureList& lightMaps, Course& course) {
  const Bytes d(data);
  if (d.Size() < 0x1A4) return;
  CourseMaterial material;
  material.texture = textures.Find(d.I16(0x1A0));
  material.lightMap = lightMaps.Find(d.I16(0x1A2));
  SetClamp(d.U32(0xC), material);

  const Vec2 lightStart(d.F32(0x10), d.F32(0x14)), lightSize(d.F32(0x18), d.F32(0x1C));
  std::array<Vec2, 4> uv;
  for (size_t i = 0; i < 4; ++i) uv[i] = Vec2(d.F32(0x20 + i * 8), d.F32(0x24 + i * 8));
  std::array<Vec3, 16> rows;  // the control points already multiplied by the cubic basis
  for (size_t i = 0; i < 16; ++i) rows[i] = d.V3(0x40 + i * 16);

  CourseMesh& mesh = course.world;
  const u32 first = static_cast<u32>(mesh.vertices.size());
  const u32 firstIndex = static_cast<u32>(mesh.indices.size());
  for (u32 i = 0; i <= kPatchSteps; ++i) {
    const float u = static_cast<float>(i) / kPatchSteps;
    std::array<Vec3, 4> partial;
    for (size_t k = 0; k < 4; ++k) {
      partial[k] = rows[4 * k] * (u * u * u) + rows[4 * k + 1] * (u * u) + rows[4 * k + 2] * u + rows[4 * k + 3];
    }
    const Vec2 left = uv[0] + (uv[2] - uv[0]) * u, right = uv[1] + (uv[3] - uv[1]) * u;
    for (u32 j = 0; j <= kPatchSteps; ++j) {
      const float v = static_cast<float>(j) / kPatchSteps;
      CourseVertex vertex;
      vertex.position = (partial[0] * (v * v * v) + partial[1] * (v * v) + partial[2] * v + partial[3]) * kMetres;
      vertex.uv = left + (right - left) * v;
      vertex.lightUv = Vec2(lightStart.x + lightSize.x * u, lightStart.y + lightSize.y * v);
      mesh.vertices.push_back(vertex);
    }
  }
  constexpr u32 kRow = kPatchSteps + 1;
  for (u32 i = 0; i < kPatchSteps; ++i) {
    for (u32 j = 0; j < kPatchSteps; ++j) {
      const u32 a = first + i * kRow + j;
      for (const u32 corner : {a, a + 1, a + kRow, a + kRow, a + 1, a + kRow + 1}) mesh.indices.push_back(corner);
    }
  }
  mesh.parts.push_back({MaterialIndex(course, material), firstIndex, static_cast<u32>(mesh.indices.size()) - firstIndex,
                        PartCentre(mesh, first)});
}

// --- Models ---

struct Batch {
  struct Point {
    Vec3 position;  // -1 to 1, in the model's scale
    Vec2 uv;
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
    } else if (parts == 3 && width == 1 && !hasPositions_) {  // a second block would be normals, for reflections
      for (size_t i = 0; i < n; ++i) {
        const auto part = [&](size_t k) { return static_cast<float>(d.I16(at + i * 6 + k * 2)) / 32767.0f; };
        b.points[i].position = {part(0), part(1), part(2)};
      }
      hasPositions_ = true;
    } else if (parts == 4 && width == 3) {
      for (size_t i = 0; i < n; ++i) b.points[i].colour = d.U16(at + i * 2);
    }
  }
  bool hasPositions_ = false;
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
    if (tagKind(at + 16) != kReference) break;  // the normals, then the end
    read(model, modelPackets);                  // the pair's other half, then both halves' normals
    read(instance, instancePackets);
    at += 32;
  }
  return std::move(reader.batches);
}

struct MaterialRecord {
  i32 texture = -1;
  u32 flags = 0;
};

// What a material's flags ask for, as the game's renderer reads them (RenderModel).
CourseMaterial ModelMaterial(const MaterialRecord& record, bool blended, bool glows, const TextureList& textures) {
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
    m.alphaCutoff = 0x14 / kOneAlpha;
  } else if (kind == 0x20000) {
    m.blend = CourseBlend::Cutout;
    m.alphaCutoff = 0x5C / kOneAlpha;
  } else if (kind == 0x200000) {
    m.alphaCutoff = 0x14 / kOneAlpha;
  }
  return m;
}

struct Records {
  std::unordered_map<u32, MaterialRecord> materials;
  std::unordered_map<u32, const std::vector<u8>*> models;
};

constexpr u32 kMaxMeshes = 256;

// A section's script file says how each of its standing models starts out. Many are there for the game alone
// (triggers, collision shapes, planes that send a rider back) or appear only when a script wants them.
class StartStates {
public:
  explicit StartStates(const std::vector<u8>* scripts) : d_(scripts ? std::span<const u8>(*scripts) : std::span<const u8>{}) {}

  bool Visible(u32 instance) const {
    constexpr u32 kFormat = 0x1000;
    if (d_.U16(0) != kFormat || instance >= d_.U32(0x44)) return true;
    const u32 record = d_.U16(size_t{d_.U32(0x48)} + size_t{instance} * 2);
    if (record >= d_.U32(0x4C)) return true;
    const size_t at = size_t{d_.U32(0x40)} + d_.U32(size_t{d_.U32(0x50)} + size_t{record} * 4);
    return !d_.Has(at, 8) || ((d_.U32(at + 4) >> 16) & 1) != 0;
  }

private:
  Bytes d_;
};

// Adds a standing model's triangles. `place` is where it stands (a sky's is left out, as it goes with the camera).
void AddInstance(const std::vector<u8>& instanceData, const Records& records, const TextureList& textures, bool useTransform,
                 Course& course, CourseMesh& mesh) {
  const Bytes d(instanceData);
  if (d.Size() < 0xA0) return;
  const auto found = records.models.find(d.U32(0x80));
  if (found == records.models.end()) return;
  const Bytes model(*found->second);
  const Matrix place = useTransform ? ReadMatrix(d, 0x10) : Matrix{};
  const float size = d.F32(0x84);
  const size_t instancePackets = d.U32(0x98);

  const u32 meshCount = model.U32(0x4);
  const size_t hierarchy = model.U32(0x8), materialBlock = model.U32(0xC), modelPackets = model.U32(0x24);
  const bool glows = (model.U32(0x10) & 8) != 0;
  const Vec3 scale = model.V3(0x18);
  if (meshCount > kMaxMeshes || !model.Has(hierarchy, size_t{meshCount} * 16)) return;
  std::vector<Matrix> bones(meshCount);
  for (u32 i = 0; i < meshCount; ++i) {
    const size_t node = hierarchy + size_t{i} * 16;
    const u32 parent = model.U32(node), matrixAt = model.U32(node + 12);
    if (matrixAt != 0xFFFFFFFF && matrixAt != 0 && model.Has(matrixAt, 64)) bones[i] = ReadMatrix(model, matrixAt);
    bones[i].offset = bones[i].offset * size;
    if (parent < i) bones[i] = Combine(bones[i], bones[parent]);

    const size_t meshAt = model.U32(node + 4);
    if (meshAt == 0 || !model.Has(meshAt, 0x24)) continue;
    const u32 contexts = model.U32(meshAt + 0x1C);
    const size_t list = model.U32(meshAt + 0x20);
    if (!model.Has(list, size_t{contexts} * 4)) continue;
    const Matrix toWorld = Combine(bones[i], place);
    for (u32 c = 0; c < contexts; ++c) {
      const size_t context = model.U32(list + size_t{c} * 4);
      if (!model.Has(context, 8)) continue;
      const u32 materialNumber = model.U16(context);
      if (materialNumber >= model.U32(materialBlock)) continue;
      const auto record = records.materials.find(model.U32(materialBlock + 4 + size_t{materialNumber} * 4));
      if (record == records.materials.end()) continue;
      const bool blended = (model.U16(context + 2) & 8) != 0;

      const size_t firstVertex = mesh.vertices.size();
      const u32 firstIndex = static_cast<u32>(mesh.indices.size());
      for (const Batch& batch : ReadChain(model, modelPackets, d, instancePackets, model.U32(context + 4))) {
        const u32 base = static_cast<u32>(mesh.vertices.size());
        for (const Batch::Point& p : batch.points) {
          CourseVertex v;
          v.position = toWorld.Point({p.position.x * scale.x * size, p.position.y * scale.y * size, p.position.z * scale.z * size}) * kMetres;
          v.uv = p.uv;
          for (u32 k = 0; k < 3; ++k) v.colour[k] = static_cast<u8>(((p.colour >> (5 * k)) & 0x1F) << 3);
          v.colour[3] = (p.colour & 0x8000) != 0 ? kLightOne : u8{0};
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
      const u32 count = static_cast<u32>(mesh.indices.size()) - firstIndex;
      if (count == 0) continue;
      const CourseMaterial material = ModelMaterial(record->second, blended, glows, textures);
      mesh.parts.push_back({MaterialIndex(course, material), firstIndex, count, PartCentre(mesh, firstVertex)});
    }
  }
}

// --- Painted areas ---

// The world painter's layers: for each kind of setting, areas of the course seen from above, kept in a quadtree over
// 32768 x 32768 cells. A layer is turned into a plain grid, fine enough that an edge is at most a few metres off.
enum class PaintLayer : u32 { Fog = 5, Glow = 6, Tint = 7 };

// The console's 8-bit strengths, 128 for 1.0, as the game rounds them.
float Strength(float value, float parts = 1.0f) { return std::floor(value * 127.5f / parts) * parts / 128.0f; }

// A layer's settings (where each starts, or past the end for none) and its grid, for the caller to turn into areas.
struct PaintedLayer {
  std::vector<size_t> settings;
  float originX = 0.0f, originY = 0.0f, cellSize = 1.0f;
  u32 side = 0;
  std::vector<u8> cells;
};

bool ReadLayer(const Bytes& d, PaintLayer kind, size_t settingBytes, PaintedLayer& out) {
  constexpr u32 kVersion = 16, kGrid = 256, kTreeCells = 32768, kStep = kTreeCells / kGrid;
  if (d.U32(0) != kVersion || d.U32(4) <= static_cast<u32>(kind)) return false;
  const u32 layer = d.U32(8 + static_cast<size_t>(kind) * 4);
  if (layer == 0xFFFFFFFF || !d.Has(layer, 12)) return false;
  const size_t tree = size_t{layer} + d.U32(layer), regions = size_t{layer} + d.U32(layer + 8);
  const u32 regionCount = d.U32(layer + 4);
  const float scale = d.F32(tree);  // cells per unit
  if (regionCount == 0 || regionCount > 256 || !d.Has(regions, size_t{regionCount} * 8) || !d.Has(tree, 0x28) || !(scale > 0.0f)) return false;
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
      out.cells[size_t{y} * kGrid + x] = region < regionCount ? static_cast<u8>(region) : u8{0};
    }
  }
  return true;
}

// `read` makes a setting from where its own values start.
template <class T>
void ReadAreas(const std::vector<u8>& data, PaintLayer kind, size_t valueBytes, online::CourseAreas<T>& out, T (*read)(const Bytes&, size_t)) {
  const Bytes d(data);
  PaintedLayer layer;
  if (!ReadLayer(d, kind, 4 + valueBytes, layer)) return;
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

void ReadPainter(const std::vector<u8>& data, Course& course) {
  ReadAreas(data, PaintLayer::Fog, 24, course.fog, &FogSetting);
  ReadAreas(data, PaintLayer::Glow, 28, course.glow, &GlowSetting);
  ReadAreas(data, PaintLayer::Tint, 24, course.tint, &TintSetting);
}

// --- Start ---

// The places riders set off from come last in a path file, after the computer riders' paths, the course's own paths and
// its checkpoints, so those are stepped over.
bool ReadStart(const std::vector<u8>& data, Course& course) {
  const Bytes d(data);
  size_t at = 4;
  const auto skipPaths = [&](size_t header, size_t countsAt) {  // each a header, then its points and events
    const u32 count = d.U32(at);
    at += 4;
    for (u32 i = 0; i < count; ++i) {
      if (!d.Has(at, header)) return false;
      at += header + (size_t{d.U32(at + countsAt)} + d.U32(at + countsAt + 4)) * 16;
    }
    return d.Has(at, 4);
  };
  if (!skipPaths(72, 28) || !skipPaths(60, 16)) return false;
  at += 4 + size_t{d.U32(at)} * 8;  // checkpoints
  constexpr size_t kStartBytes = 40;
  constexpr u32 kEventStart = 0;
  const u32 count = d.U32(at);
  at += 4;
  bool found = false;
  for (u32 i = 0; i < count && d.Has(at, kStartBytes); ++i, at += kStartBytes) {
    // One of the event's own, for the first rider if it is listed; the rest are where practice sessions begin.
    const bool event = d.U32(at + 4) == kEventStart, first = d.U32(at) == 0;
    if (!event || (found && !first)) continue;
    const Vec3 direction = online::Normalised(d.V3(at + 20));
    if (online::Length(direction) == 0.0f) continue;
    course.start = d.V3(at + 8) * kMetres;
    course.startDirection = direction;
    found = true;
  }
  return found;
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

  bool LoadCourse(std::string_view id, Course& out, std::string* error) const override {
    const std::string_view code = id.starts_with(kCoursePrefix) ? id.substr(kCoursePrefix.size()) : std::string_view{};
    const std::vector<EventCourse>& courses = EventCourses();
    const auto known = std::find_if(courses.begin(), courses.end(), [&](const EventCourse& c) { return !code.empty() && code == c.code; });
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
    Build(resources, false, out);
    Build(sky, true, out);

    // The course's own section has the start and the painted areas; the stretches beside it have theirs.
    for (const WorldResource& r : resources) {
      if (r.type == WorldResourceType::Instance || r.type == WorldResourceType::Patch) continue;
      if (r.type == WorldResourceType::WorldPainter && SectionName(world, r.id) == code) ReadPainter(r.data, out);
      // Its first path file; the others are for races down the whole peak.
      if (r.type == WorldResourceType::Paths && SectionName(world, r.id) == code && (r.id >> 8) == 0) ReadStart(r.data, out);
    }
    if (online::Length(out.startDirection) == 0.0f) {
      log::Warn("SSX 3: {} has no start; looking from its first surface", code);
      if (!out.world.parts.empty()) out.start = out.world.parts[0].centre;
      out.startDirection = {1.0f, 0.0f, 0.0f};
    }
    return online::ValidCourse(out, error);
  }

private:
  static std::string_view SectionName(const WorldFile& world, u32 id) {
    const size_t section = id & 0xFF;
    return section < world.SectionNames().size() ? std::string_view(world.SectionNames()[section]) : std::string_view{};
  }

  static void Build(const std::vector<WorldResource>& resources, bool sky, Course& out) {
    TextureList textures, lightMaps;
    Records records;
    std::unordered_map<u32, const std::vector<u8>*> scripts;  // by section
    for (const WorldResource& r : resources) {
      const Bytes d(r.data);
      if (r.type == WorldResourceType::Shape) textures.Add(r, false, out.textures);
      else if (r.type == WorldResourceType::LightMap) lightMaps.Add(r, true, out.lightMaps);
      else if (r.type == WorldResourceType::Material) records.materials[r.id] = {d.I16(0), d.U32(0xC)};
      else if (r.type == WorldResourceType::Model) records.models[r.id] = &r.data;
      else if (r.type == WorldResourceType::Scripts) scripts[r.id & 0xFF] = &r.data;
    }
    for (const WorldResource& r : resources) {
      if (r.type == WorldResourceType::Patch && !sky) AddPatch(r.data, textures, lightMaps, out);
      if (r.type != WorldResourceType::Instance) continue;
      const auto script = scripts.find(r.id & 0xFF);
      const StartStates states(script != scripts.end() ? script->second : nullptr);
      if (sky || states.Visible(r.id >> 8)) AddInstance(r.data, records, textures, !sky, out, sky ? out.sky : out.world);
    }
  }

  std::string filesDir_;
};

}  // namespace

std::string OnlineCourseId(std::string_view code) { return std::string(kCoursePrefix) + std::string(code); }

std::unique_ptr<online::Content> MakeOnlineContent(std::string filesDir) {
  return std::make_unique<OnlineContent>(std::move(filesDir));
}

}  // namespace ssx::games::ssx3
