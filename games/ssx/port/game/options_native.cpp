// The launcher's settings and its Cheats page for SSX (options_native.h). They work through what the game has for them
// itself: its volumes and the settings its option menus change, which the launcher's stand in for.
#include <stdint.h>
#include <string.h>

#include <atomic>

#include "common.h"
#include "main/gametable.h"
#include "sound/bxaudio.h"

#include "options_native.h"
#include "port_game.h"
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
tRow g_pauseRow = {{"pause_screen", "Brightness and song", nullptr, SSX_CHEAT_MENU_ROW, nullptr, nullptr}, 0, false};

} // namespace

void port_update_options()
{
    if (g_pauseRow.can > 0 && --g_pauseRow.can == 0) g_pauseRow.chosen = false; // the screen for it has gone
    update_values();
    update_volumes();
    port::update_vibration();
}

void port_open_options()
{
    port::open_menu();
}

bool port_pause_options_chosen()
{
    g_pauseRow.can = 8;
    return g_pauseRow.chosen.exchange(false);
}

int port_controls_of(int player)
{
    return wanted_controls(player);
}

const SsxCheat* port::cheats::list(uint32_t* count)
{
    *count = 1;
    return &g_pauseRow.shown;
}

int32_t port::cheats::get(const char* key)
{
    return strcmp(key, g_pauseRow.shown.key) == 0 && g_pauseRow.can > 0;
}

void port::cheats::set(const char* key, int32_t)
{
    if (strcmp(key, g_pauseRow.shown.key) == 0 && g_pauseRow.can > 0) g_pauseRow.chosen = true;
}
