#include "course_check.h"

#include "ssx/online/bytes.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <vector>

namespace ssx::online::ssx1 {
namespace {

using online::Bytes;

// Which parts of a file the game's code writes to. Nothing may be written twice, or an offset would become a pointer again.
class Claims {
public:
  explicit Claims(size_t size) : size_(size), taken_(size / 4 + 1) {}
  bool Has(size_t at, size_t size) const { return at <= size_ && size <= size_ - at; }
  bool Take(size_t at, size_t size, size_t align = 4) {
    if (at % align != 0 || size % 4 != 0 || !Has(at, size)) return false;
    for (size_t i = at / 4; i < (at + size) / 4; ++i) {
      if (taken_[i]) return false;
      taken_[i] = true;
    }
    return true;
  }
  // For a table: the number of entries can be anything.
  bool Table(size_t at, u32 count, size_t each, size_t align = 4) { return count <= size_ / each && Take(at, size_t{count} * each, align); }

private:
  size_t size_;
  std::vector<bool> taken_;
};

bool Fail(std::string* why, const char* what) {
  if (why) *why = what;
  return false;
}

bool Real(const Bytes& d, size_t at, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    if (!std::isfinite(d.F32(at + i * 4))) return false;
  }
  return true;
}

// An offset from something else in the file, which can point backwards.
size_t From(size_t base, i32 offset) { return static_cast<size_t>(static_cast<i64>(base) + offset); }

// tMdrModelFile (fixupModel).
bool Model(const Bytes& d, Claims& claims, size_t at, u32 materials) {
  constexpr u32 kMeshes = 64;  // what the game has room for as it draws one (main/gamerender.cpp)
  constexpr u32 kNone = 0xDEADBEEF;
  constexpr size_t kPiece = 0x20;
  const u32 meshes = d.U32(at);
  if (meshes > kMeshes || !claims.Take(at, 0x24) || !claims.Table(at + 0x24, meshes, 4) || !Real(d, at + 0xC, 4)) return false;
  for (u32 i = 0; i < meshes; ++i) {
    const size_t mesh = From(at, d.I32(at + 0x24 + size_t{i} * 4));
    if (!claims.Take(mesh, 0x40) || !Real(d, mesh, 6) || d.U32(mesh + 0x24) >= materials) return false;
    const size_t chain = (mesh + 0xBF) & ~size_t{0x7F}, length = d.U32(mesh + 0x34);
    if (length > d.Size() || !claims.Has(chain, length)) return false;  // how far it goes is seen as it is read
    if (d.U32(mesh + 0x1C) == kNone) continue;
    const size_t data = From(mesh, d.I32(mesh + 0x1C));
    if (data == 0 || !claims.Take(data, 0x48, 16) || !Real(d, data, 16)) return false;
    const u32 channels = d.U16(data + 0x42);
    if (static_cast<u32>(std::popcount(d.U16(data + 0x40))) > channels) return false;  // what moves is said twice: by a bit for each and by how many there are
    const size_t list = From(data, d.I32(data + 0x44));
    if (!claims.Table(list, channels, 8)) return false;
    for (u32 c = 0; c < channels; ++c) {
      const size_t entry = list + size_t{c} * 8, count = d.U32(entry);
      if (count == 0 || count > d.Size() / kPiece || !claims.Has(From(data, d.I32(entry + 4)), count * kPiece) || From(data, d.I32(entry + 4)) % 4 != 0) return false;
    }
  }
  return true;
}

// How many of each the scripts' file has, for the things that name them.
struct Shapes {
  u32 sets = 0, trees = 0, meshes = 0;
};

// tWorldScripts (loadCourseScripts).
bool Scripts(const Bytes& d, Shapes& out, std::string* why) {
  Claims claims(d.Size());
  constexpr u32 kDeepest = 5;  // SphereTreeBufCache has room for trees of 4
  constexpr size_t kMostNodes = size_t{1} << 18;
  if (!claims.Take(0, 0x28) || d.F32(0) != 1.01f) return Fail(why, "it isn't a course's script file");
  const u32 sets = d.U32(0x08), trees = d.U32(0x10), meshes = d.U32(0x18), scripts = d.U32(0x20);
  if (sets > d.Size() || trees > d.Size() || meshes > d.Size() || scripts > d.Size() || !claims.Table(d.U32(0x0C), sets, 0x1C) || !claims.Table(d.U32(0x14), trees, 12) ||
      !claims.Table(d.U32(0x1C), meshes, 12) || !claims.Table(d.U32(0x24), scripts, 8)) {
    return Fail(why, "its scripts' lists are damaged");
  }
  // Where each script's commands begin. How far they go is seen as they are read (course_scripts.cpp).
  const size_t commands = size_t{d.U32(0x24)} + size_t{scripts} * 8;
  for (u32 i = 0; i < scripts; ++i) {
    const u32 at = d.U32(d.U32(0x24) + size_t{i} * 8 + 4);
    if (at % 4 != 0 || at > d.Size() || commands + at > d.Size()) return Fail(why, "a script is missing");
  }
  for (size_t i = 0; i < size_t{sets} * 7; ++i) {
    const i32 script = d.I32(d.U32(0x0C) + i * 4);
    if (script < -1 || script >= static_cast<i32>(scripts)) return Fail(why, "a script is missing");
  }
  size_t all = 0;
  for (u32 i = 0; i < trees; ++i) {
    size_t at = d.U32(d.U32(0x14) + size_t{i} * 12);
    const u32 count = d.U32(d.U32(0x14) + size_t{i} * 12 + 8);
    if ((all += count) > d.Size()) return Fail(why, "it has too many shapes");
    for (u32 k = 0; k < count; ++k) {
      const size_t packed = d.U32(at), plain = d.U32(at + 4), depth = d.U32(at + 12);
      const size_t size = 0x70 + (depth + 1) * 12 + packed + plain;
      if (at % 4 != 0 || !claims.Has(at, 0x70) || depth > kDeepest || packed > d.Size() || plain > d.Size() || !claims.Has(at, size)) return Fail(why, "a shape of balls is damaged");
      size_t nodes = 1;
      for (size_t level = 0; level < depth; ++level) nodes += size_t{8} * std::min<size_t>(d.U32(at + 0x70 + level * 12 + 8), kMostNodes);
      if (nodes > kMostNodes) return Fail(why, "a shape has too many balls");
      at += size;
    }
  }
  all = 0;
  for (u32 i = 0; i < meshes; ++i) {
    size_t at = d.U32(d.U32(0x1C) + size_t{i} * 12);
    const u32 count = d.U32(d.U32(0x1C) + size_t{i} * 12 + 8);
    if ((all += count) > d.Size()) return Fail(why, "it has too many shapes");
    for (u32 k = 0; k < count; ++k) {
      const size_t faces = d.U32(at), points = d.U32(at + 4), gap = d.U32(at + 8);
      if (at % 4 != 0 || faces > d.Size() || points > d.Size() || gap > 64 || !claims.Has(at, 12 + faces * 12 + gap + (points + faces) * 16)) return Fail(why, "a shape is damaged");
      if ((at + 12 + faces * 12 + gap) % 16 != 0) return Fail(why, "a shape is out of place");
      for (size_t f = 0; f < faces * 3; ++f) {
        if (d.U32(at + 12 + f * 4) >= points) return Fail(why, "a shape's corner is missing");
      }
      at += 12 + faces * 12 + gap + (points + faces) * 16;
    }
  }
  out = {sets, trees, meshes};
  return true;
}

// The tables of a group, a square of the course (setupCourseTables).
struct Group {
  size_t header = 0, nodes = 0, refs = 0, instances = 0, patches = 0, segments = 0, lights = 0;
  u32 numInstances = 0, numPatches = 0, numSegments = 0, numLights = 0, numRefs = 0;
};

// The places where Section and Index of a reference point; 0xFFFF is none.
bool Refers(const std::vector<Group>& groups, const Bytes& d, size_t at, u32 Group::*count, bool none) {
  const u32 section = d.U16(at), index = d.U16(at + 2);
  if (section == 0xFFFF) return none;
  return section < groups.size() && index < groups[section].*count;
}

}  // namespace

bool CheckCourse(std::span<const u8> wdx, std::span<const u8> wdf, std::span<const u8> wdr, std::span<const u8> wfx, std::string* why) {
  const Bytes x(wdx), f(wdf), r(wdr);
  constexpr size_t kHeader = 0x48, kGroupHeader = 0x30, kNode = 0x30, kInstance = 0x110, kPatch = 0x1C0, kSegment = 0x80, kLight = 0x58, kRail = 0x34;
  constexpr u32 kSide = 256, kNodesWide = 32, kMost = 0x7FFF;  // far beyond the game's
  Claims claims(x.Size());
  const u32 across = x.U32(0x28), down = x.U32(0x2C), models = x.U32(0x30), materials = x.U32(0x34), flips = x.U32(0x38), wide = x.U16(0x42);
  if (!claims.Take(0, kHeader) || x.F32(0) != 9.71f) return Fail(why, "it isn't a course");
  if (!Real(x, 0x0C, 2) || across == 0 || down == 0 || across > kSide || down > kSide || wide == 0 || wide > kNodesWide || x.U16(0x40) == 0 || x.U32(0x24) != x.U16(0x40) * wide * 100 ||
      models > kMost || materials > kMost || flips > kMost) {
    return Fail(why, "its header is damaged");
  }
  const size_t modelList = kHeader, groupList = modelList + size_t{models} * 8, flipList = groupList + size_t{across} * down * 8, materialList = flipList + size_t{flips} * 0x14,
               rails = materialList + size_t{materials} * 0xC;
  if (!claims.Has(modelList, rails - modelList)) return Fail(why, "its lists are cut off");
  const size_t numRails = (x.Size() - rails) / kRail;
  for (u32 i = 0; i < flips; ++i) {
    if (x.U32(flipList + size_t{i} * 0x14) > 8) return Fail(why, "a material's pictures are missing");
  }
  for (u32 i = 0; i < materials; ++i) {
    const i32 flip = x.I16(materialList + size_t{i} * 0xC + 6);
    if (flip < -1 || flip >= static_cast<i32>(flips)) return Fail(why, "a material's pictures are missing");
  }

  Claims inModels(r.Size());
  for (u32 i = 0; i < models; ++i) {
    if (!Model(r, inModels, x.U32(modelList + size_t{i} * 8), materials)) return Fail(why, "a model is damaged");
  }
  Shapes shapes;
  if (!Scripts(Bytes(wfx), shapes, why)) return false;

  Claims inGroups(f.Size());
  std::vector<Group> groups(size_t{across} * down);
  const u32 nodes = wide * wide;
  for (size_t g = 0; g < groups.size(); ++g) {
    if (x.U32(groupList + g * 8 + 4) == 0) continue;
    Group& group = groups[g];
    group.header = x.U32(groupList + g * 8);
    if (!f.Has(group.header, kGroupHeader)) return Fail(why, "a part of it is missing");
    const auto count = [&](size_t at) { return f.U16(group.header + at); };
    group.numInstances = count(0x24), group.numPatches = count(0x26), group.numLights = count(0x28), group.numSegments = count(0x2A), group.numRefs = count(0x2C);
    if (std::max({group.numInstances, group.numPatches, group.numLights, group.numSegments, group.numRefs}) > kMost) return Fail(why, "a part of it is damaged");
    group.nodes = group.header + kGroupHeader, group.refs = group.nodes + nodes * kNode;
    group.instances = group.header + ((nodes * kNode + size_t{group.numRefs} * 4 + 0x3F) & ~size_t{0xF});
    group.patches = group.instances + group.numInstances * kInstance;
    group.segments = group.patches + group.numPatches * kPatch;
    group.lights = group.segments + group.numSegments * kSegment;
    if (!inGroups.Take(group.header, group.lights + group.numLights * kLight - group.header, 16) || !Real(f, group.header + 0xC, 6)) return Fail(why, "a part of it is cut off");
  }
  for (size_t g = 0; g < groups.size(); ++g) {
    const Group& group = groups[g];
    if (group.nodes == 0) continue;
    for (u32 n = 0; n < nodes; ++n) {
      const size_t node = group.nodes + n * kNode;
      const auto lists = [&](size_t counted, size_t first, u32 Group::*of, bool others) {
        const i32 many = f.I16(node + counted), from = f.I16(node + first);
        if (many == 0) return true;
        if (many < 0 || from < 0 || from + many > static_cast<i32>(group.numRefs)) return false;
        for (i32 i = 0; i < many; ++i) {
          const size_t ref = group.refs + static_cast<size_t>(from + i) * 4;
          if (others ? !Refers(groups, f, ref, of, false) : f.U16(ref + 2) >= group.*of) return false;
        }
        return true;
      };
      if (f.I16(node + 2) < 0 || f.I16(node + 2) > f.I16(node + 4) || !lists(0x0, 0xE, &Group::numPatches, false) || !lists(0x4, 0x10, &Group::numInstances, false) ||
          !lists(0x6, 0x12, &Group::numLights, false) || !lists(0x8, 0x14, &Group::numLights, true) || !lists(0xA, 0x16, &Group::numSegments, false)) {
        return Fail(why, "its lists of what is where are damaged");
      }
    }
    for (u32 i = 0; i < group.numInstances; ++i) {
      const size_t thing = group.instances + i * kInstance;
      const u32 method = f.U16(thing + 0xF0);
      constexpr u32 kMeshes = 1, kBalls = 3;  // tCollisionMethod
      if (f.U16(thing + 0xC0) != g || f.U16(thing + 0xC2) != i || !Refers(groups, f, thing + 0xC4, &Group::numInstances, true) || !Refers(groups, f, thing + 0xC8, &Group::numInstances, true) ||
          f.U32(thing + 0xCC) >= models || !Real(f, thing, 16) || !Real(f, thing + 0xD0, 6) || f.I16(thing + 0xFC) >= static_cast<i32>(shapes.sets)) {
        return Fail(why, "a thing on the course is damaged");
      }
      if ((method == kMeshes && f.U16(thing + 0xF2) >= shapes.meshes) || (method == kBalls && f.U16(thing + 0xF4) >= shapes.trees)) return Fail(why, "a thing's shape is missing");
    }
    for (u32 i = 0; i < group.numPatches; ++i) {
      if (f.U32(group.patches + i * kPatch + 0x1B0) >= materials) return Fail(why, "its ground is damaged");
    }
    for (u32 i = 0; i < group.numSegments; ++i) {
      const size_t at = group.segments + i * kSegment;
      const bool first = (f.U16(at + 0x5A) & 1) != 0, last = (f.U16(at + 0x5A) & 2) != 0;
      if ((!first && !Refers(groups, f, at + 0x50, &Group::numSegments, true)) || (!last && !Refers(groups, f, at + 0x54, &Group::numSegments, true)) || f.U16(at + 0x58) >= numRails) {
        return Fail(why, "a spline is broken");
      }
    }
  }
  for (size_t i = 0; i < numRails; ++i) {
    const size_t at = rails + i * kRail;
    if (x.I32(at + 0x28) > 0 && !Refers(groups, x, at + 0x2C, &Group::numSegments, true)) return Fail(why, "a spline has no beginning");
  }
  return true;
}

bool CheckModel(std::span<const u8> mdr, std::string* why) {
  const Bytes d(mdr);
  Claims claims(d.Size());
  const size_t behind = From(0, d.I32(8));
  const u32 materials = d.U32(behind + 4);
  if (!d.Has(behind, 8) || materials > d.Size() / 0xC || !d.Has(behind + 8, size_t{materials} * 0xC) || behind % 4 != 0) return Fail(why, "its materials are missing");
  return Model(d, claims, 0, materials) ? true : Fail(why, "its model is damaged");
}

bool CheckCoursePaths(std::span<const u8> file, std::string* why) {
  const Bytes d(file);
  constexpr u32 kStarts = 8;  // cPathSys::StartPaths
  constexpr u32 kMost = 4096;
  const u32 tracks = d.U32(0), others = d.U32(4);
  size_t at = 12 + size_t{kStarts} * 4;
  if (!d.Has(0, at) || tracks == 0 || others == 0 || tracks > kMost || others > kMost || d.U32(8) >= tracks) return Fail(why, "it has no paths");
  for (u32 i = 0; i < kStarts; ++i) {
    if (d.U32(12 + size_t{i} * 4) >= others) return Fail(why, "a start has no path");
  }
  for (u32 i = 0; i < tracks + others; ++i) {
    const size_t nodes = d.U32(at + 4), marks = d.U32(at + 8);
    if (nodes == 0 || nodes > d.Size() || marks > d.Size() || !d.Has(at, 48 + (nodes + marks) * 16)) return Fail(why, "a path is damaged");
    at += 48 + (nodes + marks) * 16;
  }
  return true;
}

}  // namespace ssx::online::ssx1
