// The launcher's settings and its Cheats page for SSX (options_native.h). They work through what the game has for them
// itself: its volumes and the settings its option menus change, which the launcher's stand in for.
#include <stdint.h>
#include <string.h>

#include <atomic>

#include "common.h"
#include "bx/appman.h"
#include "main/gametable.h"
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
    gGameData.Unknown0714 = gGameData.Unknown0718 = gGameData.Unknown071C = gGameData.Unknown0724 = kOwnVolume;
    const float music = kOwnVolume * port::sound_volume(SSX_SOUND_MUSIC);
    const float effects = kOwnVolume * port::sound_volume(SSX_SOUND_EFFECTS);
    const float voice = kOwnVolume * port::sound_volume(SSX_SOUND_VOICE);
    if (audio.Unknown8B6D8 != kOwnVolume) audio.SetMasterVolume(kOwnVolume);
    if (audio.Unknown8B6DC != music) audio.SetMusicVolume(music);
    if (audio.Unknown8B6E0 != voice) audio.SetSpeechVolume(voice);
    if (audio.Unknown8B6E4 != effects) audio.SetSpeechAmount(effects);
}

int wanted_controls(int player)
{
    return port::option_is(player == 0 ? "controls" : "controls_2", "pro") ? 1 : 0;
}

// The game's options that are plain values, also over what a loaded save brings.
void update_values()
{
    gGameData.Unknown0730 = gGameData.Unknown0734 = 1; // vibration: port::rumble looks at the launcher's own switches
    gGameData.Unknown0738 = !port::option_is("speed_units", "mph");
    gGameData.Unknown0760 = port::option_is("hud_detail", "medium") ? 1 : port::option_is("hud_detail", "low") ? 2 : 0;
    gGameData.Unknown076C = port::option_on("replay_controls");
    gGameData.Unknown0768 = 6;
    for (int i = 2; i < 6; i++) {
        const char riders[] = {static_cast<char>('0' + i), 0};
        if (port::option_is("race_riders", riders)) gGameData.Unknown0768 = i;
    }
    for (int i = 0; i < 2; i++) gGameData.Unknown0744[i] = wanted_controls(i); // a race starts with these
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

// The game's strings that say Options: under the menus, and in the pause menu.
constexpr int kMenuOptions = 0x11F, kPauseOptions = 0x1D5;

} // namespace

void port_update_options()
{
    for (tRow& row : g_rows) {
        if (row.can > 0 && --row.can == 0) row.chosen = false; // the screen for it has gone
    }
    update_values();
    update_volumes();
    port::update_vibration();
}

void port_open_options()
{
    port::open_menu();
}

const unsigned short* port_option_text(const void* table, int id, const unsigned short* own)
{
    static const char16_t kLauncher[] = u"Launcher";
    if ((id != kMenuOptions && id != kPauseOptions) || table != D_002852F8.TextTable) return own;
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
    static SsxCheat shown[kRows];
    for (int i = 0; i < kRows; i++) shown[i] = g_rows[i].shown;
    *count = kRows;
    return shown;
}

int32_t port::cheats::get(const char* key)
{
    const tRow* row = find_row(key);
    return row && row->can > 0;
}

void port::cheats::set(const char* key, int32_t)
{
    tRow* row = find_row(key);
    if (row && row->can > 0) row->chosen = true;
}
