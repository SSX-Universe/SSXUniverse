// The launcher's settings and its Cheats page for SSX Tricky (options_native.h). They work through what the game has
// for them itself: the scale of each kind of sound, and the switches that its cheat codes flip.
#include <stdlib.h>
#include <string.h>

#include <atomic>

#include "common.h"
#include "ai/ai.h"
#include "ai/player.h"
#include "bx/appman.h"
#include "camera/bxcamera.h"
#include "main/game.h"
#include "main/gamedata.h"
#include "main/riderstats.h"
#include "main/textids.h"
#include "sound/bxaudio.h"

#include "ps2/options.h"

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

// The game's own volumes, which only its sound menu changed, stay as it starts with them (cBXAudio::SetPreset): the
// launcher's are on top, and a save made with others must not leave the player without music.
constexpr float kOwnVolume = 10.0f / 11.0f;

void keep_volume(int control, float* setting)
{
    *setting = kOwnVolume;
    if (gpBXAudio->GetCurrSetVolume(control) != kOwnVolume) gpBXAudio->SetCurrVolume(control, kOwnVolume);
}

void update_volumes()
{
    if (!gpBXAudio) return;
    tGameSettings& own = gGameData.getOptions()->Settings;
    keep_volume(keVolumeControl_Master, &own.MasterVolume);
    keep_volume(keVolumeControl_Music, &own.MusicVolume);
    keep_volume(keVolumeControl_PA, &own.PAVolume);
    keep_volume(keVolumeControl_Character, &own.CharVolume);
    keep_volume(keVolumeControl_SFX, &own.SFXVolume);
    own.SpeechAmount = kOwnVolume;
    if (gpBXAudio->SpeechAmount != kOwnVolume) gpBXAudio->SetSpeechAmount(kOwnVolume);
    own.UseArcadeSFX = port::option_on("arcade_sounds");
    if (gpBXAudio->GetArcadeSFX() != own.UseArcadeSFX) gpBXAudio->SetArcadeSFX(own.UseArcadeSFX);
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

int wanted_view(int view)
{
    const char* key = view == 0 ? "camera" : "camera_2";
    return port::option_is(key, "board")      ? kCameraView_Board
           : port::option_is(key, "far")      ? kCameraView_ChaseFar
           : port::option_is(key, "overhead") ? kCameraView_ChaseOverHead
                                              : kCameraView_ChaseNear;
}

int wanted_controls(int player)
{
    return port::option_is(player == 0 ? "controls" : "controls_2", "pro") ? 1 : 0;
}

// The game's options that are plain values, also over what a loaded save brings.
void update_values()
{
    tGameSettings& own = gGameData.getOptions()->Settings;
    own.UseMph = !port::option_is("speed_units", "kmh");
    own.HUDDetail = port::option_is("hud_detail", "medium") ? 1 : port::option_is("hud_detail", "low") ? 2 : 0;
    own.FullReplayControls = port::option_on("replay_controls");
    own.MaxBoarders = 6;
    for (int i = 2; i < 6; i++) {
        const char riders[] = {static_cast<char>('0' + i), 0};
        if (port::option_is("race_riders", riders)) own.MaxBoarders = i;
    }
    for (int i = 0; i < 2; i++) { // a race starts with these
        own.PadConfigs[i] = wanted_controls(i);
        own.Cameras[i] = wanted_view(i);
    }
}

// The rows on the launcher's in-game menu, read by the host's thread while the game waits in present.
struct tRow {
    SsxCheat shown;
    std::atomic<int> can;     // updates for which it still can be used: a race's menus aren't updated in each
    std::atomic<bool> chosen; // until the game has done it
};
constexpr int kRowUpdates = 8; // of a race's, at up to 240 a second, against its menus' 60
tRow g_rows[] = {
    {{"game_screen", "Save, load and credits", nullptr, SSX_CHEAT_MENU_ROW, nullptr, nullptr}, 0, false},
    {{"pause_screen", "Brightness and song", nullptr, SSX_CHEAT_MENU_ROW, nullptr, nullptr}, 0, false},
};

bool take_row(tRow& row)
{
    row.can = kRowUpdates;
    return row.chosen.exchange(false);
}

struct tCheat {
    SsxCheat shown;
    std::atomic<int> wanted; // -1: as it is
};
const char kFrontEnd[] = "In the menus";
const char kRider[] = "Your rider";
int g_boost, g_speed; // of the port's own cheats, for a race's rules
tCheat g_cheats[] = {
    {{"unlimited_boost", "Unlimited boost", "The boost bar stays full, and uber tricks are always there.", SSX_CHEAT_TOGGLE,
      nullptr, kRider}, -1},
    {{"no_speed_limit", "Uncapped speed", "Your rider can go as fast as the slopes and boosts take them.", SSX_CHEAT_TOGGLE,
      nullptr, kRider}, -1},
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
    if (strcmp(key, "unlimited_boost") == 0) return &g_boost;
    if (strcmp(key, "no_speed_limit") == 0) return &g_speed;
    if (strcmp(key, "unlock_all") == 0) return &gCheatUnlockAll;
    if (strcmp(key, "max_stats") == 0) return &gCheatMaxAttrib;
    if (strcmp(key, "mallora_board") == 0) return &gCheatMallora;
    if (strcmp(key, "hidden_rider") == 0) return &gCheatCharacters[0];
    return nullptr;
}

} // namespace

int port::race_rules()
{
    static const char* const kDifficulties[] = {"easy", "medium", "hard", "expert"};
    int rules = (g_boost ? kRule_Boost : 0) | (g_speed ? kRule_Speed : 0);
    if (option_is("racers_catch_up", "false")) rules |= kRule_NoCatchUp;
    for (int i = 0; i < 4; i++) {
        if (option_is("racer_difficulty", kDifficulties[i])) rules |= (i + 1) << kRule_DifficultyShift;
    }
    // A test run's cheats, as there is no menu to turn them on in (--game-option=test_rules=<tRaceRule>).
    const char* test = option_text("test_rules");
    return test ? rules | (atoi(test) & kRule_All) : rules;
}

void port_open_options()
{
    port::open_menu();
}

const unsigned short* port_option_text(const void* table, int id, const unsigned short* own)
{
    static const char16_t kLauncher[] = u"launcher";
    if ((id != kSTROptions && id != kPauseMainOptions) || !cAppMan::TheAppMan || table != cAppMan::TheAppMan->TextTable) {
        return own;
    }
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

void port_update_race_options(cGame* game)
{
    static int views[2] = {-1, -1}; // as last given to each camera
    for (int i = 0; i < 2 && i < game->NumViews; i++) {
        cBxCamera* camera = game->Views[i].Camera;
        const int view = wanted_view(i);
        if (!camera || views[i] == view) continue;
        // Not while the race's own cameras are on, such as at the start and the finish: tried again after them.
        const int mode = camera->getMode();
        if (mode != kCameraMode_Board && mode != kCameraMode_ChaseNear && mode != kCameraMode_ChaseFar &&
            mode != kCameraMode_ChaseOverHead) {
            continue;
        }
        if (camera->getViewNumber() != view) camera->setView(view);
        views[i] = view;
    }
    // The lessons have buttons of their own in place of these.
    if (game->LessonMan || !game->AI) return;
    for (int i = 0; i < 2 && i < game->AI->NumberOfPlayersAllocated; i++) {
        cPlayer* player = game->AI->Players[i];
        if (!player || !player->Entry || !player->Input || player->Entry->PadConfig < 0) continue;
        const int controls = wanted_controls(i);
        if (player->Entry->PadConfig == controls) continue;
        player->Entry->PadConfig = controls;
        player->setInput(player->Input);
    }
}

void port_update_options()
{
    for (tRow& row : g_rows) {
        if (row.can > 0 && --row.can == 0) row.chosen = false; // the screen for it has gone
    }
    update_values();
    update_volumes();
    port::update_vibration();
    for (tCheat& c : g_cheats) {
        const int wanted = c.wanted.exchange(-1);
        if (wanted >= 0) *cheat_switch(c.shown.key) = wanted;
    }
}

const SsxCheat* port::cheats::list(uint32_t* count)
{
    constexpr uint32_t kRows = sizeof(g_rows) / sizeof(g_rows[0]);
    constexpr uint32_t kCount = kRows + sizeof(g_cheats) / sizeof(g_cheats[0]);
    static SsxCheat shown[kCount];
    for (uint32_t i = 0; i < kCount; i++) shown[i] = i < kRows ? g_rows[i].shown : g_cheats[i - kRows].shown;
    *count = kCount;
    return shown;
}

int32_t port::cheats::get(const char* key)
{
    for (const tRow& row : g_rows) {
        if (strcmp(row.shown.key, key) == 0) return row.can > 0;
    }
    for (tCheat& c : g_cheats) {
        if (strcmp(c.shown.key, key) != 0) continue;
        const int wanted = c.wanted;
        return wanted >= 0 ? wanted : *cheat_switch(key);
    }
    return 0;
}

void port::cheats::set(const char* key, int32_t value)
{
    for (tRow& row : g_rows) {
        if (strcmp(row.shown.key, key) == 0) row.chosen = true;
    }
    for (tCheat& c : g_cheats) {
        if (strcmp(c.shown.key, key) == 0) c.wanted = value != 0;
    }
}
