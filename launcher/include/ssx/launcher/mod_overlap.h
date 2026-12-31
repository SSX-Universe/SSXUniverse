#pragma once

// Which mods change the same things. A mod's changes are told apart as finely as mods can be used together: files, those in an
// archive, single pictures of a texture file, single texts and songs. That goes by the names in the mods alone, so nothing of the
// game is read; one place it can't tell is a file that lies beside the archives that have it, against the same one in such an archive.
#include "ssx/core/types.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx::launcher {

struct WorkshopMod;

// What a mod changes, each by a path of its own, in order: "data/char/mactxp/board01/2" is the third picture of board01.ssh in
// MACTXP.BIG, however the mod has it. One that begins with another ("data/char/mactxp") is a part of it.
using ModChanges = std::vector<std::string>;

// Where a path of a mod's "files" leads, as above. `path` is without "files/".
std::string ChangedPlace(std::string_view path);
// Where a game keeps its courses, for those that mods bring: "data/models/gari" and so on, and the end of the name of the file with
// the ground in each (".pbd").
struct CourseFiles {
  std::vector<std::string> places;
  std::string ground;
};
// A mod that changes the ground of a single course brings a course of its own: the place of the one it is made from, or empty.
// SSX Tricky lists those beside its own, and they clash with nothing.
std::string OwnCourse(const ModChanges& changes, const CourseFiles& game);
// What of `changes` isn't a part of that course.
ModChanges Besides(const ModChanges& changes, const std::string& course);
// The single things that a table of texts (".csv") or a list of songs (".add.inf") changes in its file.
ModChanges ChangedWithin(std::string_view path, std::string_view text);

struct Overlap {
  int count = 0;                    // of the first's changes: those that the other one changes too, or a part of
  std::vector<u32> covered = {};    // those of them that the other one changes as a whole
  std::vector<u32> same = {};       // and of these, those that it doesn't change by a larger thing they are in
};
Overlap OverlapOf(const ModChanges& of, const ModChanges& with);

// What there is to tell the player about each mod, given the order and which are on.
struct ModRelations {
  struct Other {
    std::string name;
    int count = 0;
    bool wins = false;  // the other one, being further down
  };
  std::vector<Other> others;        // that are on, and change the same things
  bool hidden = false;              // every single thing it changes is changed by others that win
  std::vector<std::string> needs;   // what it needs and can't have, for the player: "Sky Pack, which is off"
  bool Any() const { return !others.empty() || !needs.empty(); }
};

// Works that out for a list of mods, again and again while they are dragged about: what two share is only compared once.
class ModRelating {
public:
  std::vector<ModRelations> Of(const std::vector<WorkshopMod>& mods);

private:
  using Changes = std::shared_ptr<const ModChanges>;
  std::map<std::pair<Changes, Changes>, Overlap> known_;
};

}  // namespace ssx::launcher
