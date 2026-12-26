#include "course_files.h"

#include "core/arena.h"
#include "course_check.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "world/coursedata.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <mutex>

namespace ssx::online::tricky {
namespace {

// Two gigabytes of addresses, of which only what the files need is ever used.
constexpr size_t kArena = size_t{1} << 31;

bool HaveArena() {
  static std::once_flag once;
  static bool have = false;
  std::call_once(once, [] { have = game::port::arena_reserve(kArena); });
  return have;
}

std::string Upper(std::string_view text) {
  std::string out(text);
  std::transform(out.begin(), out.end(), out.begin(), [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c; });
  return out;
}

}  // namespace

ResolvedCourse::~ResolvedCourse() {
  if (data_) game::freeCourseScripts(data_.get());
  if (soundMemory_) game::port::arena_free(soundMemory_);
  if (memory_) game::port::arena_free(memory_);
}

bool ResolvedCourse::Resolve(std::vector<u8> file, std::string* why, bool cameras) {
  if (!HaveArena()) {
    if (why) *why = "there is no memory for it";
    return false;
  }
  if (!CheckCourseData(file, why, cameras)) return false;
  memory_ = game::port::arena_alloc(file.size(), 16);
  if (!memory_) {
    if (why) *why = "there is no memory for it";
    return false;
  }
  size_ = file.size();
  std::memcpy(memory_, file.data(), file.size());
  data_ = std::make_unique<game::cCourseData>();
  data_->Scripts = nullptr;
  data_->SphereTrees = nullptr;
  data_->AllSphereTrees = nullptr;
  data_->PolyModelMeshes = nullptr;
  data_->AllPolyModelMeshes = nullptr;
  // The groups its terrain is divided into (.ltg) say what is near, which the engine works out for itself, which lights reach where (ReadLightLists) and what only showoffs have (ReadCourseParts).
  if (data_->Resolver.ResolveGrouplessData_(static_cast<game::tResolveFile*>(memory_)) != game::kResolve_Ok) {
    if (why) *why = "the game can't read it";
    return false;
  }
  return true;
}

bool ResolvedCourse::AddScripts(const std::vector<u8>& file, std::string* why) {
  if (!CheckCourseScripts(file, static_cast<u32>(File().NumInstances), static_cast<u32>(File().NumSplines), why)) return false;
  void* memory = game::port::arena_alloc(file.size(), 16);
  if (!memory) {
    if (why) *why = "there is no memory for it";
    return false;
  }
  std::memcpy(memory, file.data(), file.size());
  if (game::loadCourseScripts(data_.get(), memory)) {  // it is freed with the rest
    scripts_ = {static_cast<const char*>(memory), file.size()};
    return true;
  }
  game::port::arena_free(memory);
  if (why) *why = "the game can't read it";
  return false;
}

bool ResolvedCourse::AddSounds(const std::vector<u8>& file, std::string* why) {
  if (!CheckCourseSounds(file, why)) return false;
  void* memory = game::port::arena_alloc(file.size(), 16);
  if (!memory) {
    if (why) *why = "there is no memory for it";
    return false;
  }
  std::memcpy(memory, file.data(), file.size());
  soundMemory_ = memory;
  sounds_ = std::make_unique<game::cWorldSound>();
  sounds_->ResolveAudioFile(static_cast<char*>(memory), data_->Resolver.RefMan);
  return true;
}

CourseFiles::~CourseFiles() {
  if (!pathBytes.empty()) paths.purgePaths();
}

bool CourseFiles::Load(const std::string& from, std::string_view which, bool points, std::string* error) { return Read(from, which, points, Part::Course, error); }
bool CourseFiles::LoadStage(const std::string& from, std::string* error) { return Read(from, "ssxfe", false, Part::Stage, error); }
bool CourseFiles::LoadSky(const std::string& from, std::string_view which, std::string* error) { return Read(from, which, false, Part::Sky, error); }

bool CourseFiles::Read(const std::string& filesDir, std::string_view code, bool points, Part part, std::string* error) {
  const bool stage = part == Part::Stage;
  this->filesDir = filesDir, this->code = code;
  const std::string file = std::format("DATA/MODELS/{}.BIG", Upper(code));
  std::vector<u8> archive;
  std::vector<games::common::BigMember> members;
  if (!platform::ReadFile(platform::JoinPath(filesDir, file), archive) || !games::common::ReadC0fbArchive(archive, members)) {
    if (error) *error = std::format("{} can't be read", file);
    return false;
  }
  const auto read = [&](const std::string& name, std::vector<u8>& out) {
    const std::string wanted = Upper(name);
    for (const games::common::BigMember& m : members) {
      std::string own = Upper(m.path);
      std::replace(own.begin(), own.end(), '\\', '/');
      if (own.substr(own.rfind('/') + 1) != wanted) continue;
      const std::span<const u8> data = games::common::BigMemberData(archive, m);
      if (games::common::IsRefPack(data)) return games::common::RefPackDecompress(data, out);
      out.assign(data.begin(), data.end());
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
    if (!read(name, bytes) || !games::common::ReadShapeFile(bytes, out)) log::Warn("SSX Tricky: {} has no {}", file, name);
  };

  const std::string name(code);
  std::vector<u8> bytes;
  std::string why = "it is missing";
  const auto readSky = [&] {
    hasSky = read(name + "_sky.pbd", bytes) && sky.Resolve(std::move(bytes), &why);
    if (hasSky) pictures(name + "_sky.ssh", skyTextures);
    return hasSky;
  };
  if (part == Part::Sky) return readSky() || fail("its sky", why);
  if (!read(name + ".pbd", bytes) || !course.Resolve(std::move(bytes), &why, stage)) return fail("the course", why);
  bytes = {};
  if (!read(name + ".ssf", bytes) || !course.AddScripts(bytes, &why)) return fail("its scripts", why);
  if (stage) {
    pictures(name + ".ssh", textures);
    pictures(name + "_L.ssh", lightMaps);
    return true;
  }
  const bool lists = read(name + ".ltg", bytes);
  if (!lists || (lightLists = ReadLightLists(bytes, static_cast<u32>(course.File().NumLights), &why)).size == 0.0f) log::Warn("SSX Tricky: {}: where its lights reach: {}", file, why);
  if (lists && (parts = ReadCourseParts(bytes, static_cast<u32>(course.File().NumInstances), &why)).size == 0.0f) log::Warn("SSX Tricky: {}: {}", name, why);
  why = "it is missing";
  if (!read(name + (points ? ".sop" : ".aip"), bytes) || !CheckCoursePaths(bytes, &why)) return fail("its paths", why);
  pathBytes = std::move(bytes);
  paths.loadPaths(reinterpret_cast<char*>(pathBytes.data()));

  bytes = {};
  why = "it is missing";
  if (!read(name + ".adl", bytes) || !course.AddSounds(bytes, &why)) log::Warn("SSX Tricky: {}: what is heard of it: {}", file, why);

  pictures(name + ".ssh", textures);
  pictures(name.substr(0, 6) + "_L.ssh", lightMaps);  // world/coursedata.cpp's names: eight letters at most
  bytes = {};
  if (!readSky()) log::Warn("SSX Tricky: {} has no sky: {}", file, why);
  return true;
}

}  // namespace ssx::online::tricky
