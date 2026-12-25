#pragma once

#include "object/objunknown346488.h"
#include "path/pathsys.h"
#include "ssx/core/types.h"
#include "ssx/games/common/ea_shape.h"

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online::tricky {

// One of the game's course files (.pbd) with its offsets made pointers by the game's own code, in the memory its 32-bit
// references reach (core/arena.h).
class ResolvedCourse {
public:
  ResolvedCourse() = default;
  ~ResolvedCourse();
  ResolvedCourse(const ResolvedCourse&) = delete;
  ResolvedCourse& operator=(const ResolvedCourse&) = delete;

  bool Resolve(std::vector<u8> file, std::string* why);
  bool AddScripts(const std::vector<u8>& file, std::string* why);  // needs the course
  const game::tResolveFile& File() const { return *data_->Resolver.RefMan.Header; }
  const game::cCourseData& Data() const { return *data_; }
  std::span<const char> Scripts() const { return scripts_; }  // their file, as it lies in memory
  // From there to the end of the file.
  size_t BytesFrom(const char* place) const { return static_cast<size_t>(reinterpret_cast<const char*>(memory_) + size_ - place); }

private:
  std::unique_ptr<game::cCourseData> data_;
  void* memory_ = nullptr;
  size_t size_ = 0;
  std::span<const char> scripts_;
};

// Everything of a course that is read, from its archive (DATA/MODELS/<CODE>.BIG).
struct CourseFiles {
  ResolvedCourse course, sky;
  bool hasSky = false;
  std::vector<u8> pathBytes;
  game::cPathSys paths{};
  std::vector<games::common::ShapeImage> textures, lightMaps, skyTextures;  // by the numbers the records use

  ~CourseFiles();
  // `points`: for the game's showoffs, which have paths of their own.
  bool Load(const std::string& filesDir, std::string_view code, bool points, std::string* error);
};

}  // namespace ssx::online::tricky
