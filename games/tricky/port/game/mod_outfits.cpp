// The outfits that mods bring (ps2/mod_outfits.h).
#include "ps2/mod_outfits.h"

#include "../../../common/port/mod_outfits.h"
#include "core/open_file.h"
#include "game/port_game.h"
#include "vfs/game_files.h"

namespace {

port::WornOutfits& outfits()
{
    // The riders by the game's own numbers for them.
    static port::WornOutfits worn(port::game_files().outfits(), { "eddie", "kaori", "luther", "mac", "moby", "zoe", "jp", "elise", "psymon", "seeiah", "brodi", "marisol" },
                                  std::string(port::save_directory()) + "mod_outfits.txt", port::open_file);
    return worn;
}

} // namespace

int port_outfit_count(int rider) { return (int)outfits().of(rider).size(); }

int port_outfit_at(int rider, int index)
{
    const std::vector<int> all = outfits().of(rider);
    return index >= 0 && (size_t)index < all.size() ? all[(size_t)index] : 0;
}

const char* port_outfit_name(int outfit) { return outfits().name(outfit); }

int port_worn_outfit(int player, int rider) { return outfits().worn(player, rider); }

void port_wear_outfit(int player, int rider, int outfit)
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(port::save_directory()), ec);
    outfits().wear(player, rider, outfit, port::open_file);
}

int port_outfit_texture(int texture, int outfit) { return port::tagged(texture, outfit); }

int port_game_texture(int texture) { return port::game_texture(texture); }

const char* port_texture_file(int texture, const char* own) { return outfits().file(texture, own); }
