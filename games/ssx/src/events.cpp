#include "ssx/games/ssx/events.h"

namespace ssx::games::ssx {

// Numbers and file names from the decomp's gVenueRecords (main/gamedata.cpp), names as the loading screens have them. All
// eight files are on a real NTSC-U disc.
const std::vector<EventCourse>& EventCourses() {
  static const std::vector<EventCourse> courses = {
      {0, "snow", "Snowdream"},
      {5, "elysium", "Elysium Alps"},
      {1, "mesa", "Mesablanca"},
      {8, "merquery", "Merqury City Meltdown"},
      {4, "megaplex", "Tokyo Megaplex"},
      {6, "aloha", "Aloha Ice Jam"},
      {3, "pipe", "Pipedream", true},
      {9, "untrack", "Untracked"},
  };
  return courses;
}

// From the decomp's gRiderRecords (main/gamedata.cpp), and the files in DATA/TEXTURES on a real NTSC-U disc.
const std::vector<EventCharacter>& EventCharacters() {
  static const std::vector<EventCharacter> characters = {
      {0, "Hiro", "hiro"}, {1, "Kaori", "kaori"}, {2, "Jurgen", "jurgen"}, {3, "Mac", "mac"},
      {4, "Moby", "moby"}, {5, "Zoe", "zoe"},     {6, "JP", "jp"},         {7, "Elise", "elise"},
  };
  return characters;
}

}  // namespace ssx::games::ssx
