#pragma once

#include "object/instancerecord.h"
#include "object/spline3d.h"
#include "path/pathsys.h"
#include "render/lightrecord.h"
#include "render/mdrmodel.h"
#include "ssx/core/types.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/online/course.h"
#include "util/surfprop.h"
#include "world/coursedata.h"

#include <string>
#include <string_view>
#include <vector>

namespace ssx::online::ssx1 {

// One model with materials of its own (an .mdr), with its offsets made pointers by the game's own code.
class ResolvedModel {
public:
  ResolvedModel() = default;
  ~ResolvedModel();
  ResolvedModel(const ResolvedModel&) = delete;
  ResolvedModel& operator=(const ResolvedModel&) = delete;

  bool Resolve(const std::vector<u8>& file, std::string* why);
  const game::tMdrModelFile* Model() const { return model_; }  // null without
  const game::tWorldMaterial* Materials() const { return materials_; }

private:
  char* memory_ = nullptr;
  const game::tMdrModelFile* model_ = nullptr;
  const game::tWorldMaterial* materials_ = nullptr;
};

// Everything of a course that is read, from its archive (DATA/MODELS/<CODE>.BIG), with its offsets made pointers by the
// game's own code, in the memory its 32-bit references reach (core/arena.h).
//
// The game knows a thing, a piece of ground or a lamp by its part of the course and its place there. Here each kind is
// counted through from the first part to the last.
struct CourseFiles {
  mutable game::cCourseData data;  // changed by what happens in a race: for one at a time (object/courseplay.h)
  ResolvedModel sky;
  std::vector<u8> pathBytes;
  game::cPathSys paths{};
  std::vector<games::common::ShapeImage> textures, lightMaps, skyTextures;  // by the numbers the records use

  std::string filesDir, code;  // where it is from
  std::string name;            // what its files are called, in capitals
  std::vector<u8> soundBoxes;  // what its surroundings sound like (.wds), not checked
  int venue = -1;              // the game's number for it (eVenue)

  std::vector<game::tInstanceRecord*> things;
  std::vector<bool> onlyInShowoffs;  // of each thing: races neither show it nor wake it up nor let anybody hit it
  std::vector<const game::tPatchRecord*> patches;
  std::vector<const game::tLightRecord*> lights;
  std::vector<const game::tSplineRecord*> rails;
  online::CourseLampMap lightLists;  // which of `lights` reach where, in metres

  CourseFiles() = default;
  ~CourseFiles();
  CourseFiles(const CourseFiles&) = delete;
  CourseFiles& operator=(const CourseFiles&) = delete;

  bool Load(const std::string& filesDir, std::string_view code, std::string* error);
  // Nothing of it but its sky.
  bool LoadSky(const std::string& filesDir, std::string_view code, std::string* error);

  // The course itself, without its pictures, paths and sky, from its files' contents (CheckCourse). Once for each of these.
  bool Resolve(const std::vector<u8>& wdx, const std::vector<u8>& wdf, const std::vector<u8>& wdr, const std::vector<u8>& wfx, std::string* why);

  // By its part and place; -1 for none.
  int ThingAt(game::tInstanceId id) const;
  const game::tMdrModelFile& ModelOf(const game::tInstanceRecord& thing) const { return *data.Models[thing.ModelIndex].Model; }
  size_t ScriptBytes() const { return scriptBytes_; }  // how long their file is, from `data.Scripts`

private:
  bool Read(const std::string& filesDir, std::string_view code, bool onlySky, std::string* error);
  void Count();

  std::vector<int> firstThing_;  // of each part
  size_t scriptBytes_ = 0;
};

// Whether riders in the air turn to meet such ground (eSurfaceType): all they can land on (cBoarder's).
constexpr bool RidersTurnTo(int surface) {
  return surface != game::eST_Undefined && surface != game::eST_Reset && surface != 6 && surface != game::eST_Rock_WipeOut && surface != game::eST_NoCollision;
}

// The game's kinds of surface (util/surfprop.h). Those without a known name go by how they ride.
constexpr GroundKind KindOf(int surface) {
  switch (surface) {
    case game::eST_Snow_Loose: return GroundKind::LooseSnow;
    case game::eST_Snow_Powder: return GroundKind::Powder;
    case game::eST_Snow_DeepPowder: return GroundKind::DeepPowder;
    case game::eST_Ice_Surface: case 6: return GroundKind::Ice;
    case 7: case 8: return GroundKind::Slush;  // a board sinks in, and nothing holds it
    case game::eST_Rock_Surface: return GroundKind::Rock;
    case game::eST_Rock_WipeOut: return GroundKind::Hazard;
    case 11: return GroundKind::Water;  // hardly any grip, and no edge digs in
    case game::eST_Wood_Surface: return GroundKind::Wood;
    case game::eST_Metal_Surface: return GroundKind::Metal;
    case game::eST_Glass_Surface: return GroundKind::Glass;
    default: return GroundKind::PackedSnow;
  }
}

}  // namespace ssx::online::ssx1
