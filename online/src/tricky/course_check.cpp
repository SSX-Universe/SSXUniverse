#include "course_check.h"

#include "course_split.h"
#include "ssx/online/bytes.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <vector>

namespace ssx::online::tricky {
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

class DataCheck {
public:
  DataCheck(const Bytes& d) : d_(d), claims_(d.Size()) {}

  bool Run(std::string* why) {
    constexpr size_t kHeader = 0x88;
    constexpr u8 kPs2 = 1;
    // The game has room for this many (main/courseresolve_common.h).
    constexpr u32 kModels = 4000, kBlocks = 4000, kFlips = 1000;
    if (!claims_.Take(0, kHeader) || d_.U8(3) != kPs2) return Fail(why, "it isn't a course of the PS2's");
    const u32 patches = d_.U32(0x08), instances = d_.U32(0x0C), materials = d_.U32(0x14), blocks = d_.U32(0x18), lights = d_.U32(0x1C), splines = d_.U32(0x20),
              segments = d_.U32(0x24), flips = d_.U32(0x28), models = d_.U32(0x2C);
    if (models > kModels || blocks > kBlocks || flips > kFlips) return Fail(why, "it has more models or materials than the game takes");
    if (!claims_.Table(d_.U32(0x44), patches, 0x1C0, 16)) return Fail(why, "its ground is damaged");
    if (!claims_.Table(d_.U32(0x48), instances, 0x100, 16)) return Fail(why, "its things are damaged");
    if (!claims_.Table(d_.U32(0x50), materials, 0x48)) return Fail(why, "its materials are damaged");
    if (!claims_.Table(d_.U32(0x58), lights, 0x5C)) return Fail(why, "its lights are damaged");
    if (!claims_.Table(d_.U32(0x5C), splines, 0x28) || !claims_.Table(d_.U32(0x60), segments, 0x80, 16)) return Fail(why, "its splines are damaged");
    if (!Lists(d_.U32(0x64), flips, nullptr, 0) || !Lists(d_.U32(0x54), blocks, &blocks_, materials)) return Fail(why, "its lists of materials are damaged");
    for (u32 i = 0; i < materials; ++i) {
      const i32 flip = d_.I32(d_.U32(0x50) + size_t{i} * 0x48 + 0x44);
      if (flip < -1 || flip >= static_cast<i32>(flips)) return Fail(why, "a material's pictures are missing");
    }
    for (u32 i = 0; i < splines; ++i) {
      const size_t at = d_.U32(0x5C) + size_t{i} * 0x28;
      if (d_.U32(at + 0x20) >= segments) return Fail(why, "a spline has no beginning");
    }
    for (u32 i = 0; i < segments; ++i) {
      const size_t at = d_.U32(0x60) + size_t{i} * 0x80;
      const i32 before = d_.I32(at + 0x50), after = d_.I32(at + 0x54);
      if (before < -1 || before >= static_cast<i32>(segments) || after < -1 || after >= static_cast<i32>(segments) || d_.U32(at + 0x58) >= splines) return Fail(why, "a spline is broken");
    }
    const size_t first = d_.U32(0x6C), pointers = d_.U32(0x68);
    if (!claims_.Table(pointers, models, 4)) return Fail(why, "its models are missing");
    size_t at = first;
    for (u32 i = 0; i < models; ++i) {
      if (at != From(first, d_.I32(pointers + size_t{i} * 4)) || !Model(at)) return Fail(why, "a model is damaged");
      const u32 length = d_.U32(at);
      if (length == 0 || !claims_.Has(at, length)) return Fail(why, "a model has no end");
      at += length;
    }
    for (u32 i = 0; i < instances; ++i) {
      const size_t thing = d_.U32(0x48) + size_t{i} * 0x100;
      const i32 before = d_.I32(thing + 0xC4), after = d_.I32(thing + 0xC8);
      if (d_.U32(thing + 0xC0) >= models || d_.U32(thing + 0xF0) >= blocks || before >= static_cast<i32>(instances) || after >= static_cast<i32>(instances) || !Real(d_, thing, 48)) {
        return Fail(why, "a thing on the course is damaged");
      }
    }
    if (!claims_.Has(d_.U32(0x84), 0)) return Fail(why, "its packets are missing");
    if (!Cameras()) return Fail(why, "its cameras are damaged");
    if (const size_t names = d_.U32(0x80); names != 0) {  // tCourseHashTable
      if (!claims_.Take(names, 0x34)) return Fail(why, "its names are damaged");
      const u32 count = d_.U32(names + 0x0C);
      const size_t list = names + d_.U32(names + 0x10);
      if (!claims_.Table(list, count, 8)) return Fail(why, "its names are damaged");
      for (u32 i = 0; i < count; ++i) {
        if (d_.U32(list + size_t{i} * 8 + 4) >= instances) return Fail(why, "its names are damaged");
      }
      const u32 named = d_.U32(names + 0x2C);
      const size_t cameras = names + d_.U32(names + 0x30);
      if (named > 0 && !claims_.Table(cameras, named, 8)) return Fail(why, "its names are damaged");
      for (u32 i = 0; i < named; ++i) {
        if (d_.U32(cameras + size_t{i} * 8 + 4) >= d_.U32(0x38)) return Fail(why, "its names are damaged");
      }
    }
    return true;
  }

private:
  // One behind the other (tPS2Camera), each found by its place in a list as well.
  bool Cameras() {
    constexpr u32 kChannels = 16;  // NUM_ANIM_CHANNELS (object/keyframeanim.h)
    const u32 count = d_.U32(0x38);
    if (count == 0) return true;
    const size_t list = d_.U32(0x78), first = d_.U32(0x7C);
    if (first == 0 || !claims_.Table(list, count, 4)) return false;
    size_t at = first;
    for (u32 i = 0; i < count; ++i) {
      if (at != From(first, d_.I32(list + size_t{i} * 4)) || at % 4 != 0 || !claims_.Take(at, 0x58)) return false;
      const u32 length = d_.U32(at);
      if (length < 0x58 || !claims_.Has(at, length) || !Real(d_, at + 0x50, 1)) return false;
      if (const i32 offset = d_.I32(at + 0x54); offset != 0) {
        const size_t animation = From(at, offset);
        if (!Animation(animation)) return false;
        // What moves is said twice: by a bit for each and by how many there are.
        const u32 moving = d_.U32(animation + 0x18) & ((1u << kChannels) - 1), channels = d_.U32(animation + 0x1C);
        if (static_cast<u32>(std::popcount(moving)) > channels) return false;
        for (u32 c = 0; c < channels; ++c) {
          const size_t table = From(animation, d_.I32(animation + 0x20));
          if (d_.U32(From(animation, d_.I32(table + size_t{c} * 4))) == 0) return false;
        }
      }
      at += length;
    }
    return true;
  }

  // Lists behind one another, each its length and then so many numbers, which with `most` are below that.
  bool Lists(size_t at, u32 count, std::vector<u32>* lengths, u32 most) {
    for (u32 i = 0; i < count; ++i) {
      if (!claims_.Has(at, 4)) return false;
      const u32 length = d_.U32(at);
      if (!claims_.Table(at, 1, 4) || !claims_.Table(at + 4, length, 4)) return false;
      for (u32 k = 0; lengths && k < length; ++k) {
        if (d_.U32(at + 4 + size_t{k} * 4) >= most) return false;
      }
      if (lengths) lengths->push_back(length);
      at += 4 + size_t{length} * 4;
    }
    return true;
  }

  bool Model(size_t at) {
    constexpr u32 kMeshes = 24;  // MAX_MODEL_MESHES (object/instancerecord.h)
    if (!claims_.Take(at, 0x34)) return false;
    const u32 meshes = d_.U32(at + 4), block = d_.U32(at + 0xC);
    const size_t list = From(at, d_.I32(at + 8));
    if (meshes > kMeshes || block >= blocks_.size() || !claims_.Table(list, meshes, 0x18) || !Real(d_, at + 0x18, 3)) return false;
    for (u32 i = 0; i < meshes; ++i) {
      const size_t mesh = list + size_t{i} * 0x18;
      const i32 parent = d_.I32(mesh), high = d_.I32(mesh + 4), middle = d_.I32(mesh + 8), low = d_.I32(mesh + 0xC), animation = d_.I32(mesh + 0x10);
      if (parent < -1 || parent >= static_cast<i32>(i)) return false;
      if (high != 0 && !Mesh(From(mesh, high))) return false;
      if (middle != 0 && middle != high && !Mesh(From(mesh, middle))) return false;
      if (low != 0 && low != high && low != middle && !Mesh(From(mesh, low))) return false;
      if (d_.U32(mesh + 0x14) != 0xFFFFFFFF) {
        const size_t matrix = From(mesh, d_.I32(mesh + 0x14));
        if (matrix % 16 != 0 || !claims_.Has(matrix, 64) || !Real(d_, matrix, 16)) return false;
      }
      if (animation != 0 && !Animation(From(mesh, animation))) return false;
    }
    return true;
  }

  bool Mesh(size_t at) {
    if (!claims_.Take(at, 0x2C)) return false;
    const u32 contexts = d_.U32(at + 0x20);
    const size_t table = From(at, d_.I32(at + 0x28));
    if (!claims_.Table(table, contexts, 4)) return false;
    for (u32 i = 0; i < contexts; ++i) {
      const size_t entry = table + size_t{i} * 4, context = From(entry, d_.I32(entry));
      if (!claims_.Take(context, 0x1C)) return false;
      const size_t packet = size_t{d_.U32(0x84)} + d_.U32(context + 0xC);
      if (packet % 4 != 0 || !claims_.Has(packet, 16)) return false;  // how far it goes is seen as it is read
    }
    return true;
  }

  bool Animation(size_t at) {
    if (!claims_.Take(at, 0x24)) return false;
    const u32 channels = d_.U32(at + 0x1C);
    const size_t list = From(at, d_.I32(at + 0x20));
    if (!claims_.Table(list, channels, 4)) return false;
    for (u32 i = 0; i < channels; ++i) {
      const size_t channel = From(at, d_.I32(list + size_t{i} * 4));
      if (!claims_.Take(channel, 8)) return false;
      const size_t pieces = From(channel, d_.I32(channel + 4)), count = d_.U32(channel);
      if (count > d_.Size() / 0x18 || !claims_.Has(pieces, count * 0x18)) return false;
    }
    return true;
  }

  const Bytes& d_;
  Claims claims_;
  std::vector<u32> blocks_;  // how many materials each has
};

}  // namespace

bool CheckCourseData(std::span<u8> file, std::string* why, bool cameras) {
  if (file.size() < 0x88) return Fail(why, "it is too short");
  const auto clear = [&](size_t at) { std::memset(file.data() + at, 0, 4); };
  for (const size_t count : {0x04, 0x10, 0x30}) clear(count);  // starts, clouds, their models
  for (const size_t place : {0x40, 0x4C, 0x70, 0x74}) clear(place);
  if (!cameras) clear(0x38), clear(0x78), clear(0x7C);
  // Its names are only for finding its things by.
  const size_t names = Bytes(file).U32(0x80);
  if (names != 0) {
    if (names > file.size() || file.size() - names < 0x34) return Fail(why, "its names are missing");
    for (const size_t count : {0x04, 0x14, 0x1C, 0x24}) clear(names + count);
    if (!cameras) clear(names + 0x2C);
  }
  const Bytes d(file);
  return DataCheck(d).Run(why);
}

CourseParts ReadCourseParts(std::span<const u8> file, u32 things, std::string* why) {
  const Bytes d(file);
  constexpr u32 kSide = 1024, kNodes = 16;  // as in ReadLightLists; kNumINodes
  constexpr size_t kGroup = 0x58, kNode = 0x4C;
  const float size = d.F32(0x28);
  const u32 across = d.U32(0x2C), down = d.U32(0x30), count = d.U32(0x34), groups = d.U32(0x4C);
  const auto damaged = [&] { return (void)Fail(why, "its lists of things are damaged"), CourseParts{}; };
  if (!Real(d, 4, 10) || !(size > 1.0f && size < 1e8f) || across == 0 || down == 0 || across > kSide || down > kSide || count != across * down || groups == 0 ||
      !d.Has(groups, size_t{count} * 4)) {
    return damaged();
  }
  CourseParts parts{.corner = d.V3(4) * kMetres, .size = size * kMetres, .across = static_cast<i32>(across), .down = static_cast<i32>(down)};
  std::vector<bool> always(things), showoffs(things);
  size_t taken = 0;
  for (u32 g = 0; g < count; ++g) {
    const size_t group = d.U32(groups + size_t{g} * 4);
    if (group == 0) continue;  // nothing there
    if (!d.Has(group, kGroup)) return damaged();
    const size_t nodes = group + d.U32(group + 0x38);
    if (!d.Has(nodes, kNodes * kNode)) return damaged();
    for (size_t n = 0; n < kNodes; ++n) {
      // NumModelsInside and NumModelsAndGemsInside
      const i32 first = d.I16(nodes + n * kNode + 0x26), all = d.I16(nodes + n * kNode + 0x28);
      if (all == 0 && first == 0) continue;
      const size_t list = group + d.U32(nodes + n * kNode + 0x38);
      taken += static_cast<size_t>(std::max(all, 0));  // lists may lie over each other in a damaged file
      if (first < 0 || all < first || !d.Has(list, static_cast<size_t>(all) * 4) || taken > d.Size() / 4) return damaged();
      for (i32 i = 0; i < all; ++i) {
        const u32 thing = d.U32(list + static_cast<size_t>(i) * 4);
        if (thing >= things) return damaged();
        (i < first ? always : showoffs)[thing] = true;
        parts.in.push_back({static_cast<i32>(thing), static_cast<i32>(g)});
      }
    }
  }
  for (size_t i = 0; i < things; ++i) showoffs[i] = showoffs[i] && !always[i];
  parts.showoffs = std::move(showoffs);
  return parts;
}

// tPS2TGroupData and what is in it: a grid of groups, each of a grid of inodes, which have a list of lights each
// (LightsCrossing, read by the game's getLightsAt). The rest of the file says what else is near, which the engine works out.
online::CourseLampMap ReadLightLists(std::span<const u8> file, u32 lights, std::string* why) {
  const Bytes d(file);
  constexpr u32 kSide = 1024, kNodes = 4;  // groups along a side, far beyond the game's; inodes along a group's (kNumINodes)
  constexpr size_t kGroup = 0x58, kNode = 0x4C;
  const float size = d.F32(0x28);
  const u32 across = d.U32(0x2C), down = d.U32(0x30), groups = d.U32(0x4C);
  const auto damaged = [&] { return (void)Fail(why, "its lists of lights are damaged"), online::CourseLampMap{}; };
  if (!Real(d, 4, 10) || !(size > 1.0f && size < 1e8f) || across == 0 || down == 0 || across > kSide || down > kSide || d.U32(0x34) != across * down || d.U32(0x44) != kNodes ||
      !d.Has(groups, size_t{across} * down * 4)) {
    return damaged();
  }
  online::CourseLampMap map{.corner = d.V3(4) * kMetres, .size = size / kNodes * kMetres, .across = across * kNodes, .down = down * kNodes};
  for (u32 y = 0; y < map.down; ++y) {
    for (u32 x = 0; x < map.across; ++x) {
      map.first.push_back(static_cast<u32>(map.lamps.size()));
      const size_t group = d.U32(groups + (size_t{y / kNodes} * across + x / kNodes) * 4);
      if (group == 0) continue;  // nothing there
      const size_t node = group + d.U32(group + 0x38) + (size_t{y % kNodes} * kNodes + x % kNodes) * kNode;
      if (!d.Has(group, kGroup) || !d.Has(node, kNode)) return damaged();
      const i32 count = d.I16(node + 0x2E);
      if (count == 0) continue;
      const size_t list = group + d.U32(node + 0x44);
      // Lists may lie over each other in a damaged file: no more is taken than there is in all.
      if (count < 0 || !d.Has(list, static_cast<size_t>(count) * 4) || map.lamps.size() + static_cast<size_t>(count) > d.Size() / 4) return damaged();
      for (i32 i = 0; i < count; ++i) {
        const u32 light = d.U32(list + static_cast<size_t>(i) * 4);
        if (light >= lights) return damaged();
        map.lamps.push_back(light);
      }
    }
  }
  map.first.push_back(static_cast<u32>(map.lamps.size()));
  return map;
}

bool CheckCourseScripts(std::span<const u8> file, u32 instances, u32 splines, std::string* why) {
  const Bytes d(file);
  Claims claims(d.Size());
  constexpr u32 kMeshes = 1, kBalls = 3;                // tInstanceScripts::Method
  constexpr u32 kDeepest = 5;                           // SphereTreeBufCache has room for trees of 4
  constexpr size_t kMostNodes = size_t{1} << 18;
  if (!claims.Take(0, 0x4C) || d.U16(4) != 0x1500) return Fail(why, "it isn't a course's script file");
  if (d.U32(0x3C) != instances || d.U32(0x44) > splines) return Fail(why, "it is another course's");
  const u32 trees = d.U32(0x14), models = d.U32(0x1C);
  if (!claims.Table(d.U32(0x18), trees, 12) || !claims.Table(d.U32(0x20), models, 12) || !claims.Table(d.U32(0x28), d.U32(0x24), 8) ||
      !claims.Table(d.U32(0x30), d.U32(0x2C), 0x18) || !claims.Table(d.U32(0x40), instances, 4) || !claims.Table(d.U32(0x48), d.U32(0x44), 8)) {
    return Fail(why, "its lists are damaged");
  }
  // Where each script's commands begin. How far they go is seen as they are read (course_scripts.cpp).
  const size_t commands = size_t{d.U32(0x28)} + size_t{d.U32(0x24)} * 8;
  const auto begins = [&](size_t script) { return d.U32(script + 4) <= d.Size() && commands + d.U32(script + 4) <= d.Size(); };
  for (u32 i = 0; i < d.U32(0x24); ++i) {
    if (!begins(d.U32(0x28) + size_t{i} * 8)) return Fail(why, "a script is missing");
  }
  for (u32 i = 0; i < d.U32(0x2C); ++i) {
    if (!begins(d.U32(0x30) + size_t{i} * 0x18)) return Fail(why, "a script is missing");
  }
  if (!claims.Has(d.U32(0x10), 0) || !claims.Has(d.U32(0x38), 0)) return Fail(why, "its lists are damaged");
  for (u32 i = 0; i < instances; ++i) {
    const u32 which = d.U32(d.U32(0x40) + size_t{i} * 4);
    const size_t at = d.U32(0x38) + size_t{which} * 0x18;
    if (which > d.Size() || at % 4 != 0 || !claims.Has(at, 0x18)) return Fail(why, "a thing's scripts are missing");
    const u32 method = d.U16(at + 0x10), model = d.U16(at + 0x12), row = d.U16(at + 0x14);
    if (row < 0x8000 && !claims.Has(size_t{d.U32(0x10)} + size_t{row} * 0x1C, 0x1C)) return Fail(why, "a thing's scripts are missing");
    if ((method == kMeshes && model >= models) || (method == kBalls && model >= trees)) return Fail(why, "a thing's shape is missing");
  }
  size_t all = 0;
  for (u32 i = 0; i < trees; ++i) {
    size_t at = d.U32(d.U32(0x18) + size_t{i} * 12);
    const u32 count = d.U32(d.U32(0x18) + size_t{i} * 12 + 8);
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
  for (u32 i = 0; i < models; ++i) {
    size_t at = d.U32(d.U32(0x20) + size_t{i} * 12);
    const u32 count = d.U32(d.U32(0x20) + size_t{i} * 12 + 8);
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
  return true;
}

bool CheckCourseSounds(std::span<const u8> file, std::string* why) {
  const Bytes d(file);
  Claims claims(d.Size());
  constexpr u32 kMostVolumes = 4;                                          // GetAudioVolumeTriggers
  constexpr std::array<size_t, 4> kSizes{0x1C, 0x30, 0x30, 0x18};  // of each eAudioVolumeType
  if (!claims.Take(0, 12) || d.U8(0) != 0 || d.F32(4) != 1.0f) return Fail(why, "it isn't a course's sound file");
  const u32 count = d.U32(8);
  if (!claims.Table(12, count, 8)) return Fail(why, "its list is damaged");
  for (u32 i = 0; i < count; ++i) {
    size_t at = d.U32(12 + size_t{i} * 8 + 4);
    if (at % 4 != 0 || !claims.Has(at, 8)) return Fail(why, "a thing's sounds are missing");
    const u32 volumes = d.U32(at + 4);
    if (volumes > kMostVolumes) return Fail(why, "a thing has too many sounds");
    at += 8;
    for (u32 k = 0; k < volumes; ++k) {
      if (!claims.Has(at, 8) || d.U32(at) >= kSizes.size() || !claims.Has(at, kSizes[d.U32(at)]) || !Real(d, at + 8, kSizes[d.U32(at)] / 4 - 2)) return Fail(why, "a place that sounds is damaged");
      at += kSizes[d.U32(at)];
    }
  }
  return true;
}

bool CheckCoursePaths(std::span<const u8> file, std::string* why) {
  const Bytes d(file);
  constexpr u32 kRiders = 0, kTrack = 1;  // the blocks
  constexpr u32 kStarts = 6;              // cPathSys::StartPaths
  constexpr u32 kMost = 4096;
  bool have[2] = {};
  const u32 blocks = d.U32(4);
  size_t at = 8;
  if (blocks > kMost) return Fail(why, "it isn't a course's paths");
  for (u32 b = 0; b < blocks; ++b) {
    const u32 type = d.U32(at), size = d.U32(at + 4);
    at += 8;
    if (!d.Has(at, size) || size % 4 != 0) return Fail(why, "its paths are cut off");
    if (type == kRiders || type == kTrack) {
      if (have[type]) return Fail(why, "it has its paths twice");
      have[type] = true;
      const u32 count = d.U32(at), more = d.U32(at + 4);  // where they start, or the first of the track's
      size_t p = at + 8;
      if (count == 0 || count > kMost || (type == kRiders ? more > kStarts : more >= count)) return Fail(why, "it has no paths");
      if (type == kRiders) {
        for (u32 i = 0; i < more; ++i, p += 4) {
          if (d.U32(p) >= count) return Fail(why, "a start has no path");
        }
      }
      for (u32 i = 0; i < count; ++i) {
        const u32 extra = d.U32(p);
        p += 4;
        if (extra > kMost) return Fail(why, "a path is damaged");
        for (u32 k = 0; k < extra; ++k) {
          const size_t bytes = d.U32(p + 4);
          if (bytes < 4 || bytes % 4 != 0 || bytes > d.Size()) return Fail(why, "a path is damaged");
          p += 8 + bytes;
        }
        const size_t nodes = d.U32(p), marks = d.U32(p + 4);
        if (nodes == 0 || nodes > d.Size() || marks > d.Size() || !d.Has(p, 44 + (nodes + marks) * 16)) return Fail(why, "a path is damaged");
        p += 44 + (nodes + marks) * 16;
      }
      if (p > at + size) return Fail(why, "its paths are cut off");
    }
    at += size;
  }
  return have[kRiders] && have[kTrack] ? true : Fail(why, "it has no paths");
}

}  // namespace ssx::online::tricky
