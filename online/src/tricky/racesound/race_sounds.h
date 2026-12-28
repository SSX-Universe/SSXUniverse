#pragma once

#include "ssx/online/sounds.h"

#include <memory>
#include <span>
#include <string>

namespace ssx::online::tricky {

// What a race by SSX Tricky's rules sounds like, played by the game's own sound system (this folder) from the install's banks,
// songs and speech. `track` is the word that the game's sound lists have for the course, in capitals, and `venue` its number
// (tVenue), -1 for another game's course that this one doesn't have as well. Null, saying why, if there is nothing to play.
std::unique_ptr<RideSounds> LoadRaceSounds(const std::string& filesDir, std::string track, int venue, std::string* error);

// The announcer of one of the game's courses, for a race by another game's rules; `track` as in LoadRaceSounds, empty for none.
struct Announcer {
  std::string track;
  int venue = -1;
};
// The voices of the riders whose ids are this game's, for another game's race. Null, saying why, if they can't be read, and
// without a word if nobody has one.
std::unique_ptr<RiderVoices> LoadRiderVoices(const std::string& filesDir, std::span<const std::string> riders, Announcer announcer, std::string* error);

}  // namespace ssx::online::tricky
