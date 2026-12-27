#include "course_files.h"

#include "core/arena.h"
#include "course_check.h"
#include "course_split.h"
#include "object/instancerecord.h"
#include "object/spline3d.h"
#include "render/lightrecord.h"
#include "render/mdrmodel.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <mutex>

namespace ssx::online::ssx1 {
namespace {

// The game's records as they lie in its files.
static_assert(sizeof(game::tWorldHeader) == 0x48 && sizeof(game::tPS2INode) == 0x30 && sizeof(game::tGroupHeader) == 0x30);
static_assert(sizeof(game::tInstanceRecord) == 0x110 && sizeof(game::tPatchRecord) == 0x1C0 && sizeof(game::cSplineSegment) == 0x80 && sizeof(game::tLightRecord) == 0x58);
static_assert(sizeof(game::tSplineRecord) == 0x34 && sizeof(game::tMdrMesh) == 0x40 && sizeof(game::tWorldMaterial) == 0xC && sizeof(game::tWorldTexFlip) == 0x14);

// Two gigabytes of addresses, of which only what the files need is ever used.
constexpr size_t kArena = size_t{1} << 31;
constexpr size_t kModelAlign = 128;  // fixupMeshChain finds a mesh's packet by it

bool HaveArena() {
  static std::once_flag once;
  static bool have = false;
  std::call_once(once, [] { have = game::port::arena_reserve(kArena); });
  return have;
}

// The file where the game's references reach it; null without room.
char* InArena(const std::vector<u8>& file, size_t align) {
  char* memory = HaveArena() ? static_cast<char*>(game::port::arena_alloc(file.size(), align)) : nullptr;
  if (memory) std::memcpy(memory, file.data(), file.size());
  return memory;
}

std::string Upper(std::string_view text) {
  std::string out(text);
  std::transform(out.begin(), out.end(), out.begin(), [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c; });
  return out;
}

}  // namespace

ResolvedModel::~ResolvedModel() {
  if (memory_) game::port::arena_free(memory_);
}

bool ResolvedModel::Resolve(const std::vector<u8>& file, std::string* why) {
  if (!CheckModel(file, why)) return false;
  memory_ = InArena(file, kModelAlign);
  if (!memory_) {
    if (why) *why = "there is no memory for it";
    return false;
  }
  model_ = reinterpret_cast<const game::tMdrModelFile*>(memory_);
  const int* behind = game::fixupModel(reinterpret_cast<game::tMdrModelFile*>(memory_));  // a word, how many materials, and those
  materials_ = reinterpret_cast<const game::tWorldMaterial*>(behind + 2);
  return true;
}

CourseFiles::~CourseFiles() {
  if (!pathBytes.empty()) paths.purgePaths();
  if (data.Header) game::freeCourse(&data);
}

bool CourseFiles::Load(const std::string& from, std::string_view which, std::string* error) { return Read(from, which, false, error); }
bool CourseFiles::LoadSky(const std::string& from, std::string_view which, std::string* error) { return Read(from, which, true, error); }

bool CourseFiles::Read(const std::string& from, std::string_view which, bool onlySky, std::string* error) {
  filesDir = from, code = which;
  const std::string file = std::format("DATA/MODELS/{}.BIG", Upper(code));
  std::vector<u8> archive;
  std::vector<games::common::BigMember> members;
  if (!platform::ReadFile(platform::JoinPath(filesDir, file), archive) || !games::common::ReadBigArchive(archive, members)) {
    if (error) *error = std::format("{} can't be read", file);
    return false;
  }
  const auto nameOf = [](const games::common::BigMember& m) {
    std::string own = Upper(m.path);
    std::replace(own.begin(), own.end(), '\\', '/');
    return own.substr(own.rfind('/') + 1);
  };
  const auto read = [&](const std::string& wanted, std::vector<u8>& out) {
    out.clear();
    for (const games::common::BigMember& m : members) {
      if (nameOf(m) != wanted) continue;
      const std::span<const u8> bytes = games::common::BigMemberData(archive, m);
      if (games::common::IsRefPack(bytes)) return games::common::RefPackDecompress(bytes, out);
      out.assign(bytes.begin(), bytes.end());
      return !out.empty();
    }
    return false;
  };
  const auto fail = [&](std::string_view what, const std::string& why) {
    if (error) *error = std::format("{}: {}: {}", file, what, why);
    return false;
  };
  const auto pictures = [&](const std::string& name, std::vector<games::common::ShapeImage>& out) {
    std::vector<u8> bytes;
    if (!read(name, bytes) || !games::common::ReadShapeFile(bytes, out)) log::Warn("SSX (2000): {} has no {}", file, name);
  };

  // Its files are called after the course, not after the archive.
  constexpr std::string_view kTables = ".WDX";
  for (const games::common::BigMember& m : members) {
    if (const std::string own = nameOf(m); own.ends_with(kTables)) name = own.substr(0, own.size() - kTables.size());
  }
  std::string why = "it is missing";
  if (name.empty()) return fail("the course", why);
  std::vector<u8> bytes;
  const bool hasSky = read(name + "_SKY.MDR", bytes) && sky.Resolve(bytes, &why);
  if (hasSky) pictures(name + "_SKY.SSH", skyTextures);
  if (onlySky) return hasSky || fail("its sky", why);
  if (!hasSky) log::Warn("SSX (2000): {} has no sky: {}", file, why);

  why = "it is missing";
  std::vector<u8> wdf, wdr, wfx;
  if (!read(name + ".WDX", bytes) || !read(name + ".WDF", wdf) || !read(name + ".WDR", wdr) || !read(name + ".WFX", wfx) || !Resolve(bytes, wdf, wdr, wfx, &why)) return fail("the course", why);

  why = "it is missing";
  if (!read(name + ".AIP", bytes) || !CheckCoursePaths(bytes, &why)) return fail("its paths", why);
  pathBytes = std::move(bytes);
  paths.loadPaths(reinterpret_cast<char*>(pathBytes.data()));
  if (!read(name + ".WDS", soundBoxes)) log::Warn("SSX (2000): {} has no sounds of its surroundings", file);
  pictures(name + ".SSH", textures);
  pictures(name + "L.SSH", lightMaps);
  return true;
}

bool CourseFiles::Resolve(const std::vector<u8>& wdx, const std::vector<u8>& wdf, const std::vector<u8>& wdr, const std::vector<u8>& wfx, std::string* why) {
  if (!CheckCourse(wdx, wdf, wdr, wfx, why)) return false;
  char* const parts[] = {InArena(wdx, 16), InArena(wdf, 16), InArena(wdr, kModelAlign), InArena(wfx, 16)};
  if (std::any_of(std::begin(parts), std::end(parts), [](const char* p) { return p == nullptr; })) {
    for (char* const p : parts) {
      if (p) game::port::arena_free(p);
    }
    if (why) *why = "there is no memory for it";
    return false;
  }
  game::loadCourse(&data, parts[0], parts[1], parts[2], parts[3]);  // they are its own from here on
  scriptBytes_ = wfx.size();
  const size_t numRails = (wdx.size() - static_cast<size_t>(data.Rails - reinterpret_cast<const char*>(data.Header))) / sizeof(game::tSplineRecord);
  for (size_t i = 0; i < numRails; ++i) rails.push_back(game::getRailResource(&data, static_cast<int>(i)));
  Count();
  return true;
}

void CourseFiles::Count() {
  const game::tWorldHeader& header = *data.Header;
  std::vector<u32> firstLight;
  for (int g = 0; g < data.NumGroups; ++g) {
    firstThing_.push_back(static_cast<int>(things.size()));
    firstLight.push_back(static_cast<u32>(lights.size()));
    const game::tPS2TGroup* group = data.getGroup(g);
    if (!group) continue;
    for (int i = 0; i < group->Header->NumInstances; ++i) things.push_back(&group->Instances[i]);
    for (int i = 0; i < group->Header->NumPatches; ++i) patches.push_back(&group->Patches[i]);
    for (int i = 0; i < group->Header->NumLights; ++i) lights.push_back(game::ps2_ptr_cast<const game::tLightRecord*>(group->Lights) + i);
  }
  // Each square of a part lists first what is always there, then what only showoffs have (cIntersect's loops).
  std::vector<bool> always(things.size());
  onlyInShowoffs.assign(things.size(), false);
  const u32 wide = static_cast<u32>(header.NodesWide);
  lightLists = {.corner = Vec3{header.OriginX, header.OriginY, 0.0f} * kMetres, .size = static_cast<float>(header.NodeSize),
                .across = static_cast<u32>(header.GroupsWide) * wide, .down = static_cast<u32>(header.GroupsHigh) * wide};
  for (u32 y = 0; y < lightLists.down; ++y) {
    for (u32 x = 0; x < lightLists.across; ++x) {
      lightLists.first.push_back(static_cast<u32>(lightLists.lamps.size()));
      const int g = static_cast<int>(y / wide) * header.GroupsWide + static_cast<int>(x / wide);
      const game::tPS2TGroup* group = data.getGroup(g);
      if (!group) continue;
      const game::tPS2INode& node = group->Nodes[(y % wide) * wide + x % wide];
      for (int i = 0; i < node.NumLightsCrossing; ++i) {
        const game::tGroupRef& ref = group->Refs[node.FirstLightCrossing + i];
        lightLists.lamps.push_back(firstLight[ref.Section] + ref.Index);
      }
      for (int i = 0; i < node.NumModelsAndGems; ++i) {
        (i < node.NumModels ? always : onlyInShowoffs)[static_cast<size_t>(firstThing_[static_cast<size_t>(g)]) + group->Refs[node.FirstModel + i].Index] = true;
      }
    }
  }
  lightLists.first.push_back(static_cast<u32>(lightLists.lamps.size()));
  for (size_t i = 0; i < things.size(); ++i) onlyInShowoffs[i] = onlyInShowoffs[i] && !always[i];
}

int CourseFiles::ThingAt(game::tInstanceId id) const {
  if (id.Section >= firstThing_.size()) return -1;
  const game::tPS2TGroup* group = data.getGroup(id.Section);
  return group && id.Index < group->Header->NumInstances ? firstThing_[id.Section] + id.Index : -1;
}

}  // namespace ssx::online::ssx1
