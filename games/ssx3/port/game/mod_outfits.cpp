// The outfits that mods bring (ps2/mod_outfits.h).
#include "ps2/mod_outfits.h"

#include <stddef.h>
#include <string.h>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "common.h"
#include "be/bedbbolt.h"
#include "be/beintbolt.h"
#include "be/belibrary.h"
#include "fe/festatecharequip.h"

#include "../../../common/port/mod_outfits.h"
#include "../core/log.h"
#include "../core/open_file.h"
#include "../core/sys_alloc.h"
#include "../vfs/game_files.h"
#include "port_game.h"

namespace {

constexpr int kPlayers = 2, kRiders = 10; // cBELibrary::profileLib's third row is the computer's riders
constexpr int kEquipped = 0x10, kChosen = 4; // tBEProfileSlot::Flags: what is on now, and what the player picked
constexpr int kBoardTexture = 4;
constexpr int kAlwaysOn = 4; // the piece that cBEBoltDB::equipFlaggedBolts puts on everybody

port::WornOutfits& outfits()
{
    // By the game's own numbers, as games/ssx3/src/events.cpp has them.
    static port::WornOutfits worn(port::game_files().outfits(),
                                  { "moby", "kaori", "allegra", "mac", "zoe", "griff", "elise", "nate", "psymon", "viggo" },
                                  std::string(port::save_directory()) + "mod_outfits.txt", port::open_file);
    return worn;
}

struct Dressed {
    cBEProfileLib* career = nullptr; // a copy, only ever read by the game; its map of the slots is the player's own
    int outfit = 0;
    std::vector<short> boards; // the player's, which it was worked out with
    std::vector<bool> worn, racing; // by slot
};
Dressed g_dressed[kPlayers][kRiders];
bool g_race = false;

int outfit_on(int profile, int character)
{
    if (profile < 0 || profile >= kPlayers || character < 0 || character >= kRiders || port::game_files().outfits().empty()) return 0;
    return outfits().worn(profile, character);
}

// Works out what is on with an outfit, by the game's own rules: the usual clothes, what the outfit changes about them, and the
// player's board.
void dress(Dressed& d, const cBEProfileLib& own, int outfit, std::vector<short> boards)
{
    if (!d.career) d.career = static_cast<cBEProfileLib*>(port::sys_calloc(1, sizeof(cBEProfileLib)));
    cBEProfileLib& c = *d.career;
    memcpy(static_cast<void*>(&c), &own, sizeof(c));
    for (int i = 0; i < c.mNumSlots; i++) c.mSlots[i].Flags &= ~kEquipped;
    c.equipDefaultBolts();
    const std::string& clothes = outfits().get(outfit)->clothes;
    for (size_t at = 0; at < clothes.size();) {
        const bool on = clothes[at] == '+';
        int id = 0;
        for (at++; at < clothes.size() && clothes[at] >= '0' && clothes[at] <= '9'; at++) id = id < gTotalNumBolts ? id * 10 + (clothes[at] - '0') : id;
        tBEProfileSlot* const slot = id < gTotalNumBolts ? c.findSlot(id) : nullptr;
        if (slot) slot->Flags = on ? slot->Flags | kEquipped : slot->Flags & ~kEquipped;
    }
    c.equipMissingDefaults();
    for (const short id : boards) c.setBoltEquipped(id, 1);
    d.worn.assign((size_t)c.mNumSlots, false);
    for (int i = 0; i < c.mNumSlots; i++) d.worn[(size_t)i] = c.mSlots[i].isEquipped();
    d.racing.clear();
    d.outfit = outfit;
    d.boards = std::move(boards);
}

} // namespace

cBEProfileLib* port_dressed_career(int profile, int character)
{
    cBEProfileLib* const own = &cBELibrary::getCareer(profile, character);
    const int outfit = outfit_on(profile, character);
    if (outfit == 0 || !own->mpBoltsMap) return own;
    Dressed& d = g_dressed[profile][character];
    if (!g_race) {
        std::vector<short> boards;
        cBEBoltDB* const db = cBEBoltInterface::getBoltDB();
        const tCharBolt* bolt = db->getCharBolts(character);
        for (int i = 0; i < db->getNumCharBolts(character); i++, bolt++) {
            if (bolt->TextureType != kBoardTexture || !(bolt->Flags & kChosen)) continue; // one that can be picked
            const tBEProfileSlot* const slot = own->findSlot(bolt->BoltID);
            if (slot && (slot->Flags & kChosen)) boards.push_back(bolt->BoltID);
        }
        if (d.outfit != outfit || d.boards != boards || d.worn.size() != (size_t)own->mNumSlots) dress(d, *own, outfit, std::move(boards));
    } else if (d.outfit != outfit || d.racing.size() != (size_t)own->mNumSlots) {
        return own; // the pieces it needs aren't there
    }
    // What isn't clothes stays the player's. A slot is written once, as somebody may be reading the record.
    cBEProfileLib& c = *d.career;
    const std::vector<bool>& worn = g_race ? d.racing : d.worn;
    char* const to = reinterpret_cast<char*>(&c);
    const char* const from = reinterpret_cast<const char*>(own);
    constexpr size_t kSlots = offsetof(cBEProfileLib, mSlots), kAfter = kSlots + sizeof(own->mSlots);
    memcpy(to, from, kSlots);
    memcpy(to + kAfter, from + kAfter, sizeof(cBEProfileLib) - kAfter);
    for (int i = 0; i < c.mNumSlots; i++) {
        tBEProfileSlot slot = own->mSlots[i];
        slot.Flags = worn[(size_t)i] ? slot.Flags | kEquipped : slot.Flags & ~kEquipped;
        c.mSlots[i] = slot;
    }
    return &c;
}

void port_dress_for_race(bool race)
{
    g_race = false;
    if (!race) return;
    cBEBoltDB* const db = cBEBoltInterface::getBoltDB();
    for (int profile = 0; profile < kPlayers; profile++) {
        for (int character = 0; character < kRiders; character++) {
            cBEProfileLib* const career = port_dressed_career(profile, character);
            Dressed& d = g_dressed[profile][character];
            if (!d.career || career != d.career) continue;
            // As cBEBoltDB::equipFlaggedBolts does for the player's own.
            d.racing = d.worn;
            const auto put_on = [&](int id) {
                const int slot = id >= 0 && id < gTotalNumBolts ? career->getSlotIndex(id) : -1;
                if (slot >= 0) d.racing[(size_t)slot] = true;
            };
            const tBEBoltRecordC* pair = db->getTableCRecords(character);
            for (int i = 0; i < db->getNumTableCRecords(character); i++, pair++) {
                const int slot = pair->Unknown04 >= 0 && pair->Unknown04 < gTotalNumBolts ? career->getSlotIndex(pair->Unknown04) : -1;
                if (slot >= 0 && d.worn[(size_t)slot]) put_on(pair->Unknown06);
            }
            put_on(kAlwaysOn);
        }
    }
    g_race = true;
}

void port_outfit_texture_file(int profile, int character, char* path)
{
    const int outfit = outfit_on(profile, character);
    if (outfit == 0) return;
    const char* name = strrchr(path, '|');
    name = name ? name + 1 : path;
    std::string key(name, strcspn(name, "."));
    for (char& c : key) c = (char)tolower((unsigned char)c);
    for (const auto& [texture, file] : outfits().get(outfit)->wears) {
        if (texture != key) continue;
        constexpr size_t kLongest = 255; // the game's buffers for these are 256 long
        if (file.size() <= kLongest) strcpy(path, file.c_str());
        else PORT_LOGW("mod outfits: the name of a texture is too long: %s", file.c_str());
        return;
    }
}

const char* port_outfit_row_name(int id)
{
    return id == kModOutfitList ? "Mod Outfits" : id == kModOutfitList + 1 ? "No Mod Outfit" : outfits().name(id - kModOutfitList - 1);
}

namespace {

// The rows of the equipment screen are pieces of the game's own; these stand among them.
tEquipItem* row(size_t index, int id, int flags)
{
    static std::vector<std::unique_ptr<tEquipItem>> rows; // the screen keeps pointers to them
    while (rows.size() <= index) rows.push_back(std::make_unique<tEquipItem>());
    tEquipItem* const item = rows[index].get();
    memset(static_cast<void*>(item), 0, sizeof(*item));
    item->mId = (short)id;
    item->mSortKey = (short)index;
    item->mFlags = flags;
    return item;
}
constexpr int kCanBePicked = 4, kList = 0x20; // tEquipItem::mFlags

} // namespace

int port_add_outfit_list(int character, tEquipItem** items, int count)
{
    if (port::game_files().outfits().empty() || outfits().of(character).empty()) return count;
    items[count] = row(0, kModOutfitList, kCanBePicked | kList);
    return count + 1;
}

int port_list_outfits(int character, tEquipItem** items, int most)
{
    int count = 0;
    items[count++] = row(1, kModOutfitList + 1, kCanBePicked);
    for (const int outfit : outfits().of(character)) {
        // The game's table of rows ends there, and so do its numbers for them.
        if (count >= most || outfit > 0x7FFF - kModOutfitList - 1) {
            PORT_LOGW("mod outfits: there are more than the list can show");
            break;
        }
        items[count] = row((size_t)count + 1, kModOutfitList + 1 + outfit, kCanBePicked);
        count++;
    }
    return count;
}

bool port_wears_outfit(int profile, int character) { return outfit_on(profile, character) != 0; }

bool port_wears_outfit_row(int profile, int character, int id) { return outfit_on(profile, character) == id - kModOutfitList - 1; }

void port_wear_outfit_row(int profile, int character, int id)
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(port::save_directory()), ec);
    outfits().wear(profile, character, id - kModOutfitList - 1, port::open_file);
}

void port_take_outfit_off(int profile, int character) { port_wear_outfit_row(profile, character, kModOutfitList + 1); }
