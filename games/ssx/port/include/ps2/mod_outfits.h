// The outfits that mods bring (games/common/port/mod_outfits.h), for the game's code: its outfit screen lists them for a
// rider, and its loader reads their textures in place of the game's.
#ifndef PS2_MOD_OUTFITS_H
#define PS2_MOD_OUTFITS_H

// How many there are for a rider, and the number (from 1) of each.
int port_outfit_count(int rider);
int port_outfit_at(int rider, int index);
const char* port_outfit_name(int outfit);

// Which one a player has on as a rider, 0 for one of the game's own, and putting one on.
int port_worn_outfit(int player, int rider);
void port_wear_outfit(int player, int rider, int outfit);

// A texture's number in a roster entry with the outfit in it, the game's own number in that, and the file to load for it.
int port_outfit_texture(int texture, int outfit);
int port_game_texture(int texture);
const char* port_texture_file(int texture, const char* own);

// The boards that a player can ride beside the rider's own: every rider's of the game's, and the mods'. They are numbered from
// 1, the game's first, rider by rider (ps2/more_boards.h has them for the game's code). A board brings its look and its type;
// its stats are those of the best one of that type that the rider has.
int port_mod_board_count();
const char* port_mod_board_name(int board);
int port_mod_board_kind(int board);

// Which one a player rides as a rider, 0 for the one the game has them on, and getting on one.
int port_board(int player, int rider);
void port_ride_board(int player, int rider, int board);

// The number of a mod's board texture for a roster entry, and the file to load for one, out of the game's own names.
int port_board_texture(int board);
const char* port_board_file(int texture, const char* const* own);

#endif
