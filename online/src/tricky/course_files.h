#pragma once

#include "course_check.h"
#include "game/util/surfprop.h"
#include "object/objunknown346488.h"
#include "object/scriptnode.h"
#include "path/pathsys.h"
#include "sound/icepick/worldsound.h"
#include "ssx/online/course.h"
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

  bool Resolve(std::vector<u8> file, std::string* why, bool cameras = false);  // with its cameras, or without
  bool AddScripts(const std::vector<u8>& file, std::string* why);  // needs the course
  bool AddSounds(const std::vector<u8>& file, std::string* why);   // likewise
  const game::tResolveFile& File() const { return *data_->Resolver.RefMan.Header; }
  const game::cCourseData& Data() const { return *data_; }
  game::cCourseData& Play() const { return *data_; }  // for one race at a time (object/courseplay.h)
  // What can be heard of it, null without.
  game::cWorldSound* Sounds() const { return sounds_.get(); }
  std::span<const char> Scripts() const { return scripts_; }  // their file, as it lies in memory
  // From there to the end of the file.
  size_t BytesFrom(const char* place) const { return static_cast<size_t>(reinterpret_cast<const char*>(memory_) + size_ - place); }

private:
  std::unique_ptr<game::cCourseData> data_;
  void* memory_ = nullptr;
  void* soundMemory_ = nullptr;
  std::unique_ptr<game::cWorldSound> sounds_;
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

  std::string filesDir, code;  // where it is from
  online::CourseLampMap lightLists;  // which of its lights reach where, by their numbers in it
  CourseParts parts;           // its squares and the things in them
  int venue = -1;              // the game's number for it (tVenue)

  ~CourseFiles();
  // `points`: for the game's showoffs, which have paths of their own.
  bool Load(const std::string& filesDir, std::string_view code, bool points, std::string* error);
  // Whether its races do without this thing: they neither show it nor wake it up nor let anybody hit it.
  bool OnlyInShowoffs(int instance) const { return static_cast<size_t>(instance) < parts.showoffs.size() && parts.showoffs[static_cast<size_t>(instance)]; }
  // The place of the game's menus, which has cameras, but no paths, sky or sounds.
  bool LoadStage(const std::string& filesDir, std::string* error);
  // Nothing of it but its sky.
  bool LoadSky(const std::string& filesDir, std::string_view code, std::string* error);

private:
  enum class Part { Course, Stage, Sky };
  bool Read(const std::string& filesDir, std::string_view code, bool points, Part part, std::string* error);
};

// Whether riders in the air turn to meet such ground (eSurfaceType). Tricky turns them to all they can land on (its
// cBoarder::getAirTurn), where a game like SSX 3 has the course say so.
constexpr bool RidersTurnTo(int surface) {
  return surface != game::eST_Undefined && surface != game::eST_Reset && surface != 6 && surface != game::eST_Rock_WipeOut && surface != game::eST_NoCollision;
}

}  // namespace ssx::online::tricky
