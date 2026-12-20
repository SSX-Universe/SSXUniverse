#pragma once

#include "ssx/core/types.h"

#include <string>

namespace ssx::online {

// What plays as the music of a race, for its display to say.
struct SongPlaying {
  std::string title, artist, album;  // UTF-8; what isn't known is empty
  u32 turn = 0;                      // goes up with every song that begins
};

}  // namespace ssx::online
