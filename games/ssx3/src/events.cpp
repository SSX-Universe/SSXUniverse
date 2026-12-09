#include "ssx/games/ssx3/events.h"

namespace ssx::games::ssx3 {

const char* CourseTypeName(CourseType type) {
  switch (type) {
    case CourseType::Race: return "Race";
    case CourseType::Slopestyle: return "Slopestyle";
    case CourseType::BigAir: return "Big Air";
    case CourseType::HalfPipe: return "Half Pipe";
    case CourseType::Backcountry: return "Backcountry";
    case CourseType::PeakRace: return "Peak Race";
  }
  return "";
}

// Codes, names, short names, peaks and types as given by the project owner (December 2026).
// Not yet read from the game's own files; replace with the content provider once it can.
const std::vector<EventCourse>& EventCourses() {
  static const std::vector<EventCourse> courses = {
      {"ARA1", "Snow Jam", "Snow Jam", 1, CourseType::Race},
      {"BRA2", "Metro-City", "Metro", 1, CourseType::Race},
      {"CRA3", "Ruthless Ridge", "Ridge", 2, CourseType::Race},
      {"DRA4", "Intimidator", "Intimid", 2, CourseType::Race},
      {"ERA5", "Gravitude", "Gravitude", 3, CourseType::Race},
      {"ASS1", "R&B", "R&B", 1, CourseType::Slopestyle},
      {"DSS2", "Style Mile", "Style", 2, CourseType::Slopestyle},
      {"ESS3", "Kick Doubt", "Kick", 3, CourseType::Slopestyle},
      {"ABA1", "Crow's Nest", "Crow", 1, CourseType::BigAir},
      {"CBA2", "Launch Time", "Launch", 2, CourseType::BigAir},
      {"EBA3", "Much-2-Much", "Much", 3, CourseType::BigAir},
      {"BHP1", "The Junction", "Disfunk", 1, CourseType::HalfPipe},
      {"CHP2", "Schizophrenia", "Schizo", 2, CourseType::HalfPipe},
      {"EHP3", "Perpendiculous", "Perpend", 3, CourseType::HalfPipe},
      {"ABC1", "Happiness", "Happiness", 1, CourseType::Backcountry},
      {"DBC2", "Ruthless", "Ruthless", 2, CourseType::Backcountry},
      {"EBC3", "The Throne", "Throne", 3, CourseType::Backcountry},
      {"", "Peak 1 Race", "Time Chall. Peak 1", 1, CourseType::PeakRace},
      {"", "Peak 2 Race", "Time Chall. Peak 2", 2, CourseType::PeakRace},
      {"", "All Peak Race", "Time Chall. Peak 3", 3, CourseType::PeakRace},
  };
  return courses;
}

// Main riders: names from Erick Robertson's "SSX3 FAQ" v0.1 (GameFAQs, 2003, GameCube version);
// their ids (presumably 0-9) and executable names are not known yet, so they are left unset.
// The rest: ids, executable names and full names as given by the project owner (December 2026);
// in the NTSC-U executable they form one table of names, Brodi (10) to Myth (29).
// Art keys: the main riders' portraits are DATA/UI/CHARPIC.BIG's <key>_flat.ssh. The other
// riders' portraits are stored elsewhere and not extracted yet.
const std::vector<EventCharacter>& EventCharacters() {
  static const std::vector<EventCharacter> characters = {
      {-1, "", "Zoe Payne", "zoe"},
      {-1, "", "Moby Jones", "moby"},
      {-1, "", "Psymon Stark", "psymon"},
      {-1, "", "Griff Simmons", "griff"},
      {-1, "", "Viggo Rolig", "viggo"},
      {-1, "", "Elise Riggs", "elise"},
      {-1, "", "Nate Logan", "nate"},
      {-1, "", "Mac Fraser", "mac"},
      {-1, "", "Allegra Sauvagess", "allegra"},
      {-1, "", "Kaori Nishidake", "kaori"},
      {10, "Brodi", "Brodi", "brodi"},
      {11, "Eddie", "Eddie", "eddie"},
      {12, "JP", "JP", "jp"},
      {13, "Luther", "Luther", "luther"},
      {14, "Marisol", "Marisol", "marisol"},
      {15, "Marty", "Marty", "marty"},
      {16, "Seeiah", "Seeiah", "seeiah"},
      {17, "Hiro", "Hiro", "hiro"},
      {18, "Jurgen", "Jurgen", "jurgen"},
      {19, "Luther", "Svelte Luther", "svelteluther"},
      {20, "Stretch", "Stretch", "stretch"},
      {21, "Cudmore", "Cudmore the Cow", "cudmore"},
      {22, "Bun San", "Bunny San", "bunnysan"},
      {23, "Churchl", "Churchill", "churchill"},
      {24, "Gutless", "Gutless", "gutless"},
      {25, "Snowbal", "Snow Balls", "snowballs"},
      {26, "Legend", "North West Legend", "legend"},
      {27, "? Rider", "Unknown Rider", "unknownrider"},
      {28, "Canhuck", "Canhuck", "canhuck"},
      {29, "Myth", "Far East Myth", "myth"},
  };
  return characters;
}

}  // namespace ssx::games::ssx3
