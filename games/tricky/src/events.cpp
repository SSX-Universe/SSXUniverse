#include "ssx/games/tricky/events.h"

namespace ssx::games::tricky {

// Names, numbers and file names from the decomp's gVenueRecords (main/riderstats_data.inc), in the order of
// kFrontEndVenueOrder (fe/fe3dscene.cpp). All ten files are on a real NTSC-U disc.
const std::vector<EventCourse>& EventCourses() {
  static const std::vector<EventCourse> courses = {
      {0, "gari", "Garibaldi"},
      {1, "snow", "Snowdream"},
      {2, "elysium", "Elysium Alps"},
      {3, "mesa", "Mesablanca"},
      {4, "merquer", "Merqury City"},
      {8, "megaple", "Tokyo Megaplex"},
      {5, "aloha", "Aloha Ice Jam"},
      {11, "alaska", "Alaska"},
      {7, "untrack", "Untracked"},
      {6, "pipe", "Pipedream", true},
  };
  return courses;
}

// Ids from the decomp's tRiderId (main/raceopening.h); names from the riders' profiles in DATA/LANG/AMERICAN.LOC on a
// real NTSC-U disc, by the name they go by. File names from DATA/CHAR/MDLPS2.BIG on the same disc.
const std::vector<EventCharacter>& EventCharacters() {
  static const std::vector<EventCharacter> characters = {
      {0, "Eddie Wachowski", "eddie"},
      {1, "Kaori Nishidake", "kaori"},
      {2, "Luther Grady", "luther"},
      {3, "Mac Fraser", "mac"},
      {4, "Moby Jones", "moby"},
      {5, "Zoe Payne", "zoe"},
      {6, "JP Arsenault", "jp"},
      {7, "Elise Riggs", "elise"},
      {8, "Psymon Stark", "psymon"},
      {9, "Seeiah Owens", "seeiah"},
      {10, "Brodi Ford", "brodi"},
      {11, "Marisol Diez Delgado", "marisol"},
      {12, "Mix Master Mike", "mmm", true},
  };
  return characters;
}

}  // namespace ssx::games::tricky
