// The launcher's settings and its Cheats page for SSX Tricky (options_native.h). They work through what the game has
// for them itself: the scale of each kind of sound, and the switches that its cheat codes flip.
#include <string.h>

#include <atomic>

#include "common.h"
#include "main/gamedata.h"
#include "main/riderstats.h"
#include "sound/bxaudio.h"

#include "options_native.h"
#include "port_game.h"
#include "ssx/host/host_api.h"

// sound/bxaudio.cpp's; SetPreset gives them their values.
extern float gSFXScaling, gMusicScaling, gCharSpchScaling, gPASpchScaling, gJukeboxScaling, gUberScaling;
extern int gCheatCharacters[1]; // main/riderstats.cpp's

namespace {

// A kind of volume of the game's, and the launcher's that goes on top of what the game's own sound menu says.
struct tScale {
    float* scale;
    int control;
    int kind;
    float own;  // the game's scale
    float with; // that with the launcher's volume, as last written: anything else there is a new one of the game's
};
tScale g_scales[] = {
    {&gMusicScaling, keVolumeControl_Music, SSX_SOUND_MUSIC, 1.0f, -1.0f},
    {&gJukeboxScaling, keVolumeControl_Jukebox, SSX_SOUND_MUSIC, 1.0f, -1.0f},
    {&gUberScaling, keVolumeControl_Uber, SSX_SOUND_MUSIC, 1.0f, -1.0f},
    {&gSFXScaling, keVolumeControl_SFX, SSX_SOUND_EFFECTS, 1.0f, -1.0f},
    {&gCharSpchScaling, keVolumeControl_Character, SSX_SOUND_VOICE, 1.0f, -1.0f},
    {&gPASpchScaling, keVolumeControl_PA, SSX_SOUND_VOICE, 1.0f, -1.0f},
};

void update_volumes()
{
    if (!gpBXAudio) return;
    for (tScale& s : g_scales) {
        if (*s.scale != s.with) s.own = *s.scale;
        const float with = s.own * port::sound_volume(s.kind);
        if (with == *s.scale) {
            s.with = with;
            continue;
        }
        *s.scale = s.with = with;
        gpBXAudio->SetCurrVolume(s.control, gpBXAudio->GetCurrSetVolume(s.control)); // works it out anew
    }
}

struct tCheat {
    SsxCheat shown;
    std::atomic<int> wanted; // -1: as it is
};
const char kFrontEnd[] = "In the menus";
tCheat g_cheats[] = {
    {{"unlock_all", "Unlock everything", "Every course, rider, board and outfit. From the next menu; nothing is saved as won.",
      SSX_CHEAT_TOGGLE, nullptr, kFrontEnd}, -1},
    {{"max_stats", "Full rider attributes", "All riders at their best. From the next event.", SSX_CHEAT_TOGGLE, nullptr,
      kFrontEnd}, -1},
    {{"mallora_board", "Mallora board", "For Elise, from the next event.", SSX_CHEAT_TOGGLE, nullptr, kFrontEnd}, -1},
    {{"hidden_rider", "Ride as Mix Master Mike", "Whoever is chosen, from the next event.", SSX_CHEAT_TOGGLE, nullptr,
      kFrontEnd}, -1},
};

int* cheat_switch(const char* key)
{
    if (strcmp(key, "unlock_all") == 0) return &gCheatUnlockAll;
    if (strcmp(key, "max_stats") == 0) return &gCheatMaxAttrib;
    if (strcmp(key, "mallora_board") == 0) return &gCheatMallora;
    if (strcmp(key, "hidden_rider") == 0) return &gCheatCharacters[0];
    return nullptr;
}

} // namespace

void port_update_options()
{
    update_volumes();
    port::update_vibration();
    for (tCheat& c : g_cheats) {
        const int wanted = c.wanted.exchange(-1);
        if (wanted >= 0) *cheat_switch(c.shown.key) = wanted;
    }
}

const SsxCheat* port::cheats::list(uint32_t* count)
{
    constexpr uint32_t kCount = sizeof(g_cheats) / sizeof(g_cheats[0]);
    static SsxCheat shown[kCount];
    for (uint32_t i = 0; i < kCount; i++) shown[i] = g_cheats[i].shown;
    *count = kCount;
    return shown;
}

int32_t port::cheats::get(const char* key)
{
    for (tCheat& c : g_cheats) {
        if (strcmp(c.shown.key, key) != 0) continue;
        const int wanted = c.wanted;
        return wanted >= 0 ? wanted : *cheat_switch(key);
    }
    return 0;
}

void port::cheats::set(const char* key, int32_t value)
{
    for (tCheat& c : g_cheats) {
        if (strcmp(c.shown.key, key) == 0) c.wanted = value != 0;
    }
}
