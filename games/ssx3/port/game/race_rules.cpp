// The settings and cheats of a race and of its replay (race_rules.h).
#include "race_rules.h"

#include <string.h>

#include <vector>

#include "weather.h"

namespace port {
namespace {

struct Change {
    int32_t tick; // the first update that had them
    RaceRules rules;
};
static_assert(sizeof(Change) == 12, "saved as it is");

constexpr int32_t kMark = 0x31525252; // replays saved before this was have padding here

RaceRules g_rules;
RaceRules g_players; // the player's own
bool g_playing = false; // a replay's go for now
RaceRules g_before;
bool g_changed = false;
std::vector<Change> g_changes;
std::vector<Change> g_loaded; // a saved replay's, until playback takes them

// The last change at or before the update, or null.
const Change* change_at(int tick)
{
    const Change* found = g_changes.empty() ? nullptr : &g_changes[0];
    for (const Change& c : g_changes) {
        if (c.tick > tick) break;
        found = &c;
    }
    return found;
}

} // namespace

const RaceRules& race_rules()
{
    return g_rules;
}

bool race_rules_changed_in_replay(RaceRules* before)
{
    if (!g_changed) return false;
    *before = g_before;
    return true;
}

void race_rules_done()
{
    g_changed = false;
}

void race_rules_begin(const RaceRules& players)
{
    g_players = players;
    if (!g_playing) g_rules = players;
}

void race_rules_end_playback()
{
    g_playing = g_changed = false;
    g_rules = g_players;
}

void race_rules_record(int tick)
{
    if (g_playing) race_rules_end_playback();
    if (tick == 0) g_changes.clear();
    while (!g_changes.empty() && g_changes.back().tick >= tick) g_changes.pop_back();
    if (g_changes.empty() || !(g_changes.back().rules == g_rules)) g_changes.push_back({tick, g_rules});
}

void race_rules_playback(int tick)
{
    const Change* change = change_at(tick);
    if (!change) return; // saved before they were kept: it goes by the player's
    g_playing = true;
    if (change->tick == tick && change != &g_changes[0]) {
        g_before = change[-1].rules;
        g_changed = true;
    }
    g_rules = change->rules;
}

void race_rules_jump(int tick)
{
    g_changed = false;
    if (const Change* change = change_at(tick - 1)) {
        g_playing = true;
        g_rules = change->rules;
        g_rules.cheats &= ~(RaceRules::kSaveSpot | RaceRules::kGoSpot); // done already
    }
}

// The mark, how many, then each (native byte order, as the rest of the file).
int race_rules_save(char* out, int size)
{
    const size_t room = (size - 2 * sizeof(int32_t)) / sizeof(Change);
    const int32_t count = (int32_t)(g_changes.size() < room ? g_changes.size() : room); // the latest, as with the rates
    memcpy(out, &kMark, sizeof(kMark));
    memcpy(out + 4, &count, sizeof(count));
    if (count) memcpy(out + 8, g_changes.data() + g_changes.size() - count, count * sizeof(Change));
    return (int)(8 + count * sizeof(Change));
}

void race_rules_load(const char* data)
{
    g_loaded.clear();
    int32_t mark, count;
    memcpy(&mark, data, sizeof(mark));
    memcpy(&count, data + 4, sizeof(count));
    if (mark != kMark || count < 0 || count > 4096) return;
    std::vector<Change> changes(count);
    if (count) memcpy(changes.data(), data + 8, count * sizeof(Change));
    for (size_t i = 0; i < changes.size(); i++) {
        const Change& c = changes[i];
        if (c.rules.difficulty > RaceRules::kImpossible || c.rules.ability > 11 ||
            c.rules.weather >= weather::kKinds || (i && c.tick <= changes[i - 1].tick)) return;
    }
    g_loaded.swap(changes);
}

void race_rules_take_loaded()
{
    g_changes.swap(g_loaded);
}

} // namespace port
