// The launcher's settings and its Cheats page for SSX (options_native.h). They work through what the game has for them
// itself: its volumes and the settings its option menus change, which the launcher's stand in for.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>

#include "common.h"
#include "bx/appman.h"
#include "main/gametable.h"
#include "main/loadmodules.h"
#include "sound/bxaudio.h"

#include "options_native.h"
#include "port_game.h"
#include "ps2/options.h"
#include "ssx/host/host_api.h"

extern cGameData gGameData;

namespace {

// The game's own volumes stay as it starts with them (cBXAudio::SetPreset), with the launcher's on top.
constexpr float kOwnVolume = 10.0f / 11.0f;

void update_volumes()
{
    if (!gpBXAudio) return;
    cBXAudio& audio = *gpBXAudio;
    // What the options hold (and a save gets) are the game's own; only its sound code sees the launcher's.
    gGameData.MasterVolume = gGameData.MusicVolume = gGameData.SpeechVolume = gGameData.SFXVolume = kOwnVolume;
    const float music = kOwnVolume * port::sound_volume(SSX_SOUND_MUSIC);
    const float effects = kOwnVolume * port::sound_volume(SSX_SOUND_EFFECTS);
    const float voice = kOwnVolume * port::sound_volume(SSX_SOUND_VOICE);
    if (audio.MasterVolume != kOwnVolume) audio.SetMasterVolume(kOwnVolume);
    if (audio.MusicVolume != music) audio.SetMusicVolume(music);
    if (audio.SpeechVolume != voice) audio.SetSpeechVolume(voice);
    if (audio.SFXVolume != effects) audio.SetSFXVolume(effects);
}

int wanted_controls(int player)
{
    return port::option_is(player == 0 ? "controls" : "controls_2", "pro") ? 1 : 0;
}

// The game's options that are plain values, also over what a loaded save brings.
void update_values()
{
    gGameData.Vibration1 = gGameData.Vibration2 = 1; // vibration: port::rumble looks at the launcher's own switches
    gGameData.IsMetric = !port::option_is("speed_units", "mph");
    gGameData.HUDDetail = port::option_is("hud_detail", "medium") ? 1 : port::option_is("hud_detail", "low") ? 2 : 0;
    gGameData.AdvancedReplay = port::option_on("replay_controls");
    gGameData.MaxBoarders = 6;
    for (int riders : {2, 3, 4, 5, 12, 32, 64, PORT_MAX_RIDERS}) { // the choices in games/ssx/src/options.cpp
        char choice[8];
        snprintf(choice, sizeof(choice), "%d", riders);
        if (port::option_is("race_riders", choice)) gGameData.MaxBoarders = riders;
    }
    for (int i = 0; i < 2; i++) gGameData.PadConfigs[i] = wanted_controls(i); // a race starts with these
}

// The rows on the launcher's in-game menu, read by the host's thread while the game waits in present.
struct tRow {
    SsxCheat shown;
    std::atomic<int> can; // updates for which it still can be used
    std::atomic<bool> chosen;
};
constexpr int kRowUpdates = 8;
tRow g_rows[] = {
    {{"game_screen", "Save, load and credits", nullptr, SSX_CHEAT_MENU_ROW, nullptr, nullptr}, 0, false},
    {{"pause_screen", "Brightness and song", nullptr, SSX_CHEAT_MENU_ROW, nullptr, nullptr}, 0, false},
};
constexpr int kRows = sizeof(g_rows) / sizeof(g_rows[0]);

bool take_row(tRow& row)
{
    row.can = kRowUpdates;
    return row.chosen.exchange(false);
}

tRow* find_row(const char* key)
{
    for (tRow& row : g_rows) {
        if (strcmp(key, row.shown.key) == 0) return &row;
    }
    return nullptr;
}

struct tCheat {
    SsxCheat shown;
    std::atomic<int> wanted; // -1: as it is
};
const char kFrontEnd[] = "In the menus";
const char kRider[] = "Your rider";
int g_boost, g_speed; // of the port's own cheats, for a race's rules
// The game's own button codes (fe/fe3dcharselscreen.cpp's toggleCheat), but for the ones that do nothing, after the port's.
tCheat g_cheats[] = {
    {{"unlimited_boost", "Unlimited boost", "The boost bar stays full.", SSX_CHEAT_TOGGLE, nullptr, kRider}, -1},
    {{"no_speed_limit", "Uncapped speed", "Your rider can go as fast as the slopes and boosts take them.", SSX_CHEAT_TOGGLE,
      nullptr, kRider}, -1},
    {{"unlock_all", "Unlock everything", "Every course, rider, board and outfit. From the next menu; nothing is saved as won.",
      SSX_CHEAT_TOGGLE, nullptr, kFrontEnd}, -1},
    {{"max_stats", "Full rider attributes", "All riders at their best. From the next event.", SSX_CHEAT_TOGGLE, nullptr,
      kFrontEnd}, -1},
    {{"hidden_board", "Hidden board", "For the players' riders, from the next event.", SSX_CHEAT_TOGGLE, nullptr, kFrontEnd},
     -1},
    {{"riders_run", "Running man", "The players' riders run instead of riding their boards, from the next event.", SSX_CHEAT_TOGGLE, nullptr,
      kFrontEnd}, -1},
    {{"track_tips", "Show all loading tips", "Loading a course waits until all 70 were shown, or this is turned off.",
      SSX_CHEAT_TOGGLE, nullptr, kFrontEnd}, -1},
};

int cheat_value(const char* key)
{
    if (strcmp(key, "unlimited_boost") == 0) return g_boost;
    if (strcmp(key, "no_speed_limit") == 0) return g_speed;
    if (strcmp(key, "unlock_all") == 0) return gCheatUnlockAll;
    if (strcmp(key, "max_stats") == 0) return gMaxStats;
    if (strcmp(key, "hidden_board") == 0) return gCheatBoard;
    if (strcmp(key, "riders_run") == 0) return gRidersWalk;
    if (strcmp(key, "track_tips") == 0) return gShowTrackTips;
    return 0;
}

void set_cheat(const char* key, int on)
{
    if (strcmp(key, "unlimited_boost") == 0) g_boost = on;
    if (strcmp(key, "no_speed_limit") == 0) g_speed = on;
    if (strcmp(key, "unlock_all") == 0) gCheatUnlockAll = on;
    if (strcmp(key, "max_stats") == 0) gMaxStats = on ? kTrue : kFalse;
    if (strcmp(key, "hidden_board") == 0) gCheatBoard = on;
    if (strcmp(key, "riders_run") == 0) gRidersWalk = on;
    if (strcmp(key, "track_tips") == 0) gShowTrackTips = on;
}

void update_cheats()
{
    for (tCheat& c : g_cheats) {
        const int wanted = c.wanted.exchange(-1);
        if (wanted >= 0) set_cheat(c.shown.key, wanted);
    }
}

// The game's strings that say Options: under the menus, and in the pause menu.
constexpr int kMenuOptions = 0x11F, kPauseOptions = 0x1D5;

} // namespace

int port::race_rules()
{
    static const char* const kDifficulties[] = {"easy", "medium", "hard"};
    int rules = (g_boost ? kRule_Boost : 0) | (g_speed ? kRule_Speed : 0);
    if (option_is("racers_catch_up", "false")) rules |= kRule_NoCatchUp;
    for (int i = 0; i < 3; i++) {
        if (option_is("racer_difficulty", kDifficulties[i])) rules |= (i + 1) << kRule_DifficultyShift;
    }
    // A test run's cheats, as there is no menu to turn them on in (--game-option=test_rules=<tRaceRule>).
    return rules | (atoi(option_text("test_rules").c_str()) & kRule_All);
}

bool port_wait_for_tips()
{
    update_cheats(); // the game's own thread waits, so nothing else would
    port::film_wait();
    return gShowTrackTips != 0;
}

void port_update_options()
{
    for (tRow& row : g_rows) {
        if (row.can > 0 && --row.can == 0) row.chosen = false; // the screen for it has gone
    }
    update_values();
    update_volumes();
    port::update_vibration();
    update_cheats();
}

void port_open_options()
{
    port::open_menu();
}

const unsigned short* port_option_text(const void* table, int id, const unsigned short* own)
{
    static const char16_t kLauncher[] = u"Launcher";
    if ((id != kMenuOptions && id != kPauseOptions) || table != gApplication.TextTable) return own;
    return reinterpret_cast<const unsigned short*>(kLauncher);
}

bool port_front_end_options_chosen()
{
    return take_row(g_rows[0]);
}

bool port_pause_options_chosen()
{
    return take_row(g_rows[1]);
}

int port_controls_of(int player)
{
    return wanted_controls(player);
}

const SsxCheat* port::cheats::list(uint32_t* count)
{
    constexpr uint32_t kCount = kRows + sizeof(g_cheats) / sizeof(g_cheats[0]);
    static SsxCheat shown[kCount];
    for (uint32_t i = 0; i < kCount; i++) shown[i] = i < kRows ? g_rows[i].shown : g_cheats[i - kRows].shown;
    *count = kCount;
    return shown;
}

int32_t port::cheats::get(const char* key)
{
    if (const tRow* row = find_row(key)) return row->can > 0;
    for (tCheat& c : g_cheats) {
        if (strcmp(c.shown.key, key) != 0) continue;
        const int wanted = c.wanted;
        return wanted >= 0 ? wanted : cheat_value(key);
    }
    return 0;
}

void port::cheats::set(const char* key, int32_t value)
{
    tRow* row = find_row(key);
    if (row && row->can > 0) row->chosen = true;
    for (tCheat& c : g_cheats) {
        if (strcmp(c.shown.key, key) == 0) c.wanted = value != 0;
    }
}
