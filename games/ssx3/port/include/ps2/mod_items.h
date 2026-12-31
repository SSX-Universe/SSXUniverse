// The versions of the game's pieces of clothing and boards that mods have (port/game/mod_items.cpp), for the game's code. Its equipment
// screen lists each after the piece it is a version of, for who owns that one, and to the game's rules and saves it is that one.
// Which one each of the two players has on is kept beside their saves, never in them.
#ifndef PS2_MOD_ITEMS_H
#define PS2_MOD_ITEMS_H

struct SHAPE;
struct tEquipItem;

// Adds them to a sorted list of a character's items that the player owns that has room for `room`, and returns how many there are now.
int port_add_mod_items(int player, int character, tEquipItem** items, int count, int room);
// Whether a piece that the player has on looks like this item of the list.
bool port_wears(int player, int character, const tEquipItem* item);
void port_wear(int player, int character, const tEquipItem* item);
// The item's icon goes over the game's, which the texture has.
void port_mod_item_icon(int texture, const tEquipItem* item);

// The texture file `path` of a rider is about to be made into textures: what the versions they wear have over it goes with them. The profile
// is a player's or, for a computer rider, another one.
void port_mod_item_textures(void* file, int profile, int character, const char* path);
void port_mod_item_textures_done(); // they are made
// A texture got its pixels from this shape.
void port_texture_made(int texture, const SHAPE* shape);

#endif
