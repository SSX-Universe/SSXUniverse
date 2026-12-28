#pragma once

#include <string>
#include <string_view>

namespace ssx::games::common {

// SSX 3's songs (DATA/CONFIG/MUSIC.INF: a "[name]" and what belongs to it for each) with those of `more`. One that is there already
// is replaced, and new ones go before "[charsel]", as the songs after it aren't for races but for the menus (as SSX Mod Manager
// does it).
std::string AddSongs(std::string_view songs, std::string_view more);

// Its playlist (PLAYLIST.INF, lines of SONG = "name") with the songs of `more` that it hasn't got.
std::string AddToPlaylist(std::string_view list, std::string_view more);

}  // namespace ssx::games::common
