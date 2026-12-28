// The outfits that mods bring, and the boards beside a rider's own (ps2/mod_outfits.h).
#include "ps2/mod_outfits.h"

#include "../../../common/port/mod_outfits.h"
#include "core/open_file.h"
#include "game/port_game.h"
#include "vfs/game_files.h"

namespace {

// The riders by the game's own numbers for them.
const std::vector<std::string> kRiders = { "eddie", "kaori", "luther", "mac", "moby", "zoe", "jp", "elise", "psymon", "seeiah", "brodi", "marisol" };

port::WornOutfits& outfits()
{
    static port::WornOutfits worn(port::game_files().outfits(), kRiders,
                                  std::string(port::save_directory()) + "mod_outfits.txt", port::open_file);
    return worn;
}

port::RiddenBoards& boards()
{
    static port::RiddenBoards ridden(port::game_files().boards(), kRiders, 12, std::string(port::save_directory()) + "boards.txt", port::open_file);
    return ridden;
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

int port_mod_board_count() { return boards().count(); }

const char* port_mod_board_name(int board)
{
    const port::ModBoard* const mod = boards().mod(board);
    return mod ? mod->name.c_str() : "";
}

int port_mod_board_kind(int board)
{
    const port::ModBoard* const mod = boards().mod(board);
    return mod ? mod->type : 0;
}

int port_board(int player, int rider) { return boards().ridden(player, rider); }

void port_ride_board(int player, int rider, int board)
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(port::save_directory()), ec);
    boards().ride(player, rider, board, port::open_file);
}

int port_board_texture(int board) { return port::tagged(0, board - boards().games()); }

const char* port_board_file(int texture, const char* const* own)
{
    const port::ModBoard* const mod = port::outfit_of(texture) ? boards().mod(boards().games() + port::outfit_of(texture)) : nullptr;
    return mod ? mod->file.c_str() : own[port::game_texture(texture)];
}
