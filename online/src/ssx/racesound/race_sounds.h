#pragma once

#include "ssx/online/sounds.h"

#include <memory>
#include <span>
#include <string>

namespace ssx::online::ssx1 {

// What a race by SSX (2000)'s rules sounds like, played by the game's own sound system (this folder) from the install's banks,
// songs and speech. `track` is the word that the game's sound lists have for the course, and `venue` its number
// (tVenue), -1 for another game's course that this one doesn't have as well. `announcer`: the number of the course whose
// announcer speaks. Null, saying why, if there is nothing to play.
// `gate`: with the sound of the game's starting gates, for a course that has none of its own.
std::unique_ptr<RideSounds> LoadRaceSounds(const std::string& filesDir, std::string track, int venue, int announcer, bool gate, std::string* error);

// The word that the sound lists' sections for a course go by.
std::string TrackWord(std::string_view code);

// The announcer of one of the game's courses, for a race by another game's rules; `track` as in LoadRaceSounds, empty for none.
struct Announcer {
  std::string track;
  int venue = -1;
};
// The voices of the riders whose ids are this game's, for another game's race. Null, saying why, if they can't be read, and
// without a word if nobody has one.
std::unique_ptr<RiderVoices> LoadRiderVoices(const std::string& filesDir, std::span<const std::string> riders, Announcer announcer, std::string* error);

}  // namespace ssx::online::ssx1
