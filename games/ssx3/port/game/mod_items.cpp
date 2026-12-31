// The versions of the game's pieces of clothing that mods have (ps2/mod_items.h). Each is a whole record of the bolt table, a copy
// of its piece's with what the mod has of its own put in; the rules, the shop and the saves go on by the piece. So far that is
// the name, and paint, a picture that the host lays over the piece's texture (SsxGfxTextureCommand::layers) wherever one of the two
// players wears it. For models of their own see docs/plans/mod-format.md.
// Their boards are the same for every rider, and are each for one of the shapes that boards have. The game's boards of a shape only
// differ in their picture, so any that the player owns can be what such a board is a version of.
#include "ps2/mod_items.h"

#include <string.h>

#include <memory>
#include <set>
#include <unordered_map>

#include "../../../common/port/mod_outfits.h"
#include "../core/log.h"
#include "../core/open_file.h"
#include "../vfs/game_files.h"
#include "common.h"
#include "be/bedbbolt.h"
#include "be/beinterface.h"
#include "be/beintbolt.h"
#include "be/belibrary.h"
#include "fe/festatecharequip.h"
#include "graphics_native.h"
#include "port_game.h"
#include "shape.h"

namespace {

constexpr int kPlayers = 2; // the profiles from there on are computer riders'

struct Item {
    int character;
    int piece;         // -1 for a board
    const char* shape; // of a board, as in the names of the game's textures for them; else null
    const char *id, *paint, *icon; // the pictures may be null
    std::string name; // as the game's texts take it
    tCharBolt row;    // the piece's record, for the list
};

struct Clothes {
    std::vector<std::unique_ptr<Item>> all; // by name
    port::PlayerChoices worn;                  // by the mods' ids; "rider" is the rider and the piece in one
};

// The riders by the game's own numbers for them, as the mods' list calls them.
const char* const kRiders[] = { "moby", "kaori", "allegra", "mac", "zoe", "griff", "elise", "nate", "psymon", "viggo" };

// The shapes of boards by the mods' numbers for them (kBoardModels in online/src/ssx3/riders.h, whose others are the hidden riders').
const char* const kShapes[] = { "_bord_A", "_bord_C", "_bord_H", "_bord_I", "_bord_J", "_bord_L" };

int place(int character, int piece) { return character * 100000 + piece; } // the game's numbers for pieces are 16 bits

Clothes& clothes()
{
    static Clothes c;
    static const bool read = [] {
        const auto add = [](const Item& item, const std::string& name) {
            auto p = std::make_unique<Item>(item);
            for (const char letter : name) { // the lists take plain letters: one for each of the others
                if ((letter & 0x80) == 0) p->name += letter;
                else if ((letter & 0xC0) == 0xC0) p->name += '?';
            }
            c.all.push_back(std::move(p));
        };
        for (int i = 0; i < (int)(sizeof(kRiders) / sizeof(kRiders[0])); i++) {
            for (const port::ModItem& m : port::game_files().items()) {
                if (m.character == kRiders[i]) add({ i, m.piece, nullptr, m.id.c_str(), m.own("paint"), m.own("icon"), {}, {} }, m.name);
            }
            for (const port::ModBoard& b : port::game_files().boards()) {
                if (b.type < (int)(sizeof(kShapes) / sizeof(kShapes[0]))) add({ i, -1, kShapes[b.type], b.id.c_str(), b.file.c_str(), b.icon.empty() ? nullptr : b.icon.c_str(), {}, {} }, b.name);
            }
        }
        std::stable_sort(c.all.begin(), c.all.end(), [](const auto& a, const auto& b) { return port::name_before(a->name, b->name); });
        c.worn.load(std::string(port::save_directory()) + "mod_items.txt", port::open_file);
        return true;
    }();
    (void)read;
    return c;
}

// The one that a row of the list is, or null for the game's own piece.
const Item* item_of(const tEquipItem* item)
{
    for (const auto& p : clothes().all) {
        if (reinterpret_cast<const tEquipItem*>(&p->row) == item) return p.get();
    }
    return nullptr;
}

// Whether it can be a version of a piece of its rider's.
bool goes_over(const Item& p, const tCharBolt& bolt)
{
    return p.shape ? bolt.TexturePath && strstr(bolt.TexturePath, p.shape) : p.piece == bolt.BoltID;
}

// The one that a player has on over a piece, or null: also if its mod isn't on any more.
const Item* worn(int player, int character, const tCharBolt& bolt)
{
    const int piece = bolt.BoltID;
    if (player < 0 || player >= kPlayers || clothes().all.empty()) return nullptr;
    const std::string id = clothes().worn.of(player, place(character, piece));
    if (id.empty()) return nullptr;
    for (const auto& p : clothes().all) {
        if (p->character == character && p->id == id && goes_over(*p, bolt)) return p.get();
    }
    return nullptr;
}

typedef std::vector<SsxGfxPictureLayer> Layers;

// Kept for as long as the game runs, as frames that are on their way point to them. There are only as many as somebody tries on.
const Layers* keep(Layers layers)
{
    const auto before = [](const Layers& a, const Layers& b) {
        return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), [](const SsxGfxPictureLayer& x, const SsxGfxPictureLayer& y) {
            const int order = strcmp(x.picture, y.picture);
            return order != 0 ? order < 0 : x.whole < y.whole;
        });
    };
    static std::set<Layers, decltype(before)> kept(before);
    return layers.empty() ? nullptr : &*kept.insert(std::move(layers)).first;
}

std::unordered_map<const void*, const Layers*> g_next; // the shapes that are about to become textures

} // namespace

int port_add_mod_items(int player, int character, tEquipItem** items, int count, int room)
{
    if (clothes().all.empty()) return count;
    // What each is a version of: a board of the one that it is on already, else of the first of its shape. It comes after the last.
    struct Over {
        const Item* item;
        const tCharBolt* piece;
        int after;
    };
    std::vector<Over> over;
    for (const auto& p : clothes().all) {
        if (p->character != character) continue;
        Over o = { p.get(), nullptr, 0 };
        for (int i = 0; i < count; i++) {
            const tCharBolt* const bolt = reinterpret_cast<const tCharBolt*>(items[i]);
            if ((items[i]->mFlags & 0x20) || !goes_over(*p, *bolt)) continue; // 0x20: a folder
            if (!o.piece || worn(player, character, *bolt) == p.get()) o.piece = bolt;
            o.after = i;
        }
        if (!o.piece) continue;
        p->row = *o.piece;
        p->row.mName = p->name.c_str();
        over.push_back(o);
    }
    std::vector<tEquipItem*> with;
    for (int i = 0; i < count; i++) {
        with.push_back(items[i]);
        for (const Over& o : over) {
            if (o.after == i) with.push_back(reinterpret_cast<tEquipItem*>(const_cast<tCharBolt*>(&o.item->row)));
        }
    }
    // The screen has room for every piece a rider can have, and no folder of the game's comes near that.
    if ((int)with.size() > room) PORT_LOGW("mods: %d pieces of a folder don't fit into the list", (int)with.size() - room);
    count = (int)std::min(with.size(), (size_t)room);
    std::copy(with.begin(), with.begin() + count, items);
    return count;
}

bool port_wears(int player, int character, const tEquipItem* item)
{
    return clothes().all.empty() || worn(player, character, *reinterpret_cast<const tCharBolt*>(item)) == item_of(item);
}

void port_wear(int player, int character, const tEquipItem* item)
{
    if (player < 0 || player >= kPlayers || port_wears(player, character, item)) return; // what a mod that is off has is kept for when it is on again
    const Item* const p = item_of(item);
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(port::save_directory()), ec);
    clothes().worn.choose(player, place(character, item->mId), p ? std::string(p->id) : std::string(), port::open_file);
}

void port_mod_item_icon(int texture, const tEquipItem* item)
{
    const Item* const p = item_of(item);
    const char* const icon = p ? p->icon : nullptr;
    port::gfx::texture_layers(texture, icon ? keep({{icon, 1}}) : nullptr);
}

void port_mod_item_textures(void* file, int profile, int character, const char* path)
{
    if (!file || profile < 0 || profile >= kPlayers || character < 0 || clothes().all.empty()) return;
    cBEBoltInterface* bolts = static_cast<cBEBoltInterface*>(cBE::getBE()->getInterface(kInt_Unknown9));
    cBEProfileLib* career = bolts->getCareer(profile, character);
    Layers layers;
    cBEBoltDB* db = cBEBoltInterface::getBoltDB();
    tCharBolt* bolt = db->getCharBolts(character);
    for (int i = 0, count = db->getNumCharBolts(character); i < count; i++, bolt++) {
        const Item* const p = worn(profile, character, *bolt);
        char name[256];
        if (!p || !p->paint || !career->findSlot(bolt->BoltID)->isEquipped()) continue;
        if (!bolts->getBoltModelName(profile, character, bolt, name) || strcasecmp(name, path) != 0) continue;
        // Where another piece shares the texture, it is only that much of it (docs/plans/mod-format.md).
        layers.push_back({p->paint, strchr(bolt->TexturePath, '$') ? 0 : 1});
    }
    if (const Layers* const kept = keep(std::move(layers))) g_next[INLINESHAPE_pointer(file, 0)] = kept;
}

void port_mod_item_textures_done() { g_next.clear(); }

void port_texture_made(int texture, const SHAPE* shape)
{
    const auto it = g_next.empty() ? g_next.end() : g_next.find(shape);
    port::gfx::texture_layers(texture, it != g_next.end() ? it->second : nullptr);
}
