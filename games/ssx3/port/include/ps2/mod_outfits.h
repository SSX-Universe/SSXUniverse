// The outfits that mods bring (games/common/port/mod_outfits.h), for the game's own code. One is a rider's clothes with
// pictures of its own on them. What the player has bought and put on stays as it is in the save: while such an outfit is on,
// the career record that riders are dressed by is a copy that wears the outfit's clothes, with the player's own board.
#ifndef PS2_MOD_OUTFITS_H
#define PS2_MOD_OUTFITS_H

class cBEProfileLib;
struct tEquipItem;

// The record to dress a rider by: the player's own if no such outfit is on.
cBEProfileLib* port_dressed_career(int profile, int character);
// Around a race, for which the game keeps only the pieces that somebody wears (cBEBoltDB::equipFlaggedBolts).
void port_dress_for_race(bool race);
// Puts the outfit's file for a texture in place of the game's ("data/char/mactxp.big|mac_suit_a01_b01.ssh"), if it has one.
void port_outfit_texture_file(int profile, int character, char* path);

// The equipment screen's rows for them: a list of its own beside the game's.
constexpr short kModOutfitList = 0x7000;
inline bool port_is_outfit_row(int id) { return id >= kModOutfitList; }
const char* port_outfit_row_name(int id);
// Adds the list's row to the root's, or fills in the list. Returns how many rows there are then.
int port_add_outfit_list(int character, tEquipItem** items, int count);
int port_list_outfits(int character, tEquipItem** items, int most);

// Whether a player has one on, whether it is that row's, putting on a row's, and taking it off.
bool port_wears_outfit(int profile, int character);
bool port_wears_outfit_row(int profile, int character, int id);
void port_wear_outfit_row(int profile, int character, int id);
void port_take_outfit_off(int profile, int character);

#endif
