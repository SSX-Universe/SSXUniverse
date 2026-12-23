// The launcher's settings in place of the game's own options (ps2/options.h).
#include <string.h>

#include <atomic>
#include <initializer_list>

#include "common.h"
#include "ai/ai.h"
#include "ai/player.h"
#include "be/beintoption.h"
#include "be/beintplayer.h"
#include "be/belibrary.h"
#include "camera/camera.h"
#include "camera/cameraalgorithms.h"
#include "camera/cameracontroller.h"
#include "fe/festateoptions.h"
#include "input/input.h"
#include "main/game.h"
#include "main/ssxapp.h"
#include "sound/audiointerface.h"
#include "sound/ssxaudio.h"
#include "ps2/options.h"
#include "ui/uiengine.h"
#include "ui/uistatestack.h"

#include "options_native.h"
#include "port_game.h"

namespace {

const char kGameScreen[] = "game_screen";
const char kSave[] = "save_progress";

// Whether the last update could take each of these; read by the host's thread while the game waits in present.
std::atomic<bool> g_canOpenScreen{false}, g_canSave{false};
std::atomic<bool> g_openScreen{false}, g_save{false}; // chosen, until the game has done it
bool g_opened = false;

float g_volumes[3] = {-1.0f, -1.0f, -1.0f}; // as last put into the sound system
// The setting each player's camera last took.
eCamAlgoType g_cameras[2] = {CAMERA_ALGORITHM_CHASE_DEFAULT_3, CAMERA_ALGORITHM_CHASE_DEFAULT_3};

eCamAlgoType wanted_camera(int view)
{
    const char* key = view == 0 ? "camera" : "camera_2";
    return port::option_is(key, "near") ? CAMERA_ALGORITHM_CHASE_DEFAULT_2
           : port::option_is(key, "far") ? CAMERA_ALGORITHM_CHASE_DEFAULT_4
                                         : CAMERA_ALGORITHM_CHASE_DEFAULT_3;
}

} // namespace

bool port::menu_rows::get(const char* key, int32_t* value)
{
    if (strcmp(key, kGameScreen) == 0) *value = g_canOpenScreen;
    else if (strcmp(key, kSave) == 0) *value = g_canSave;
    else return false;
    return true;
}

bool port::menu_rows::set(const char* key)
{
    if (strcmp(key, kGameScreen) == 0) g_openScreen = true;
    else if (strcmp(key, kSave) == 0) g_save = true;
    else return false;
    return true;
}

void port_open_options()
{
    g_opened = true;
    port::open_menu();
}

bool port_options_opened()
{
    const bool opened = g_opened;
    g_opened = false;
    return opened;
}

unsigned short* port_option_text(unsigned int hash, unsigned short* own)
{
    static char16_t button[] = u"Launcher";
    static char16_t help[] = u"Open the launcher's menu.";
    // Tips that send the player to "the Options screen" to save, here with that name replaced. Kept apart, as the
    // loading screen looks strings up while the loading thread does; writing the same again does no harm.
    static unsigned short tips[2][400];
    switch (hash) {
    case 0x073C39F3: return reinterpret_cast<unsigned short*>(button); // kT_BTNOptions
    case 0x016159D3: return reinterpret_cast<unsigned short*>(help);   // kT_OVRHELPOptions
    case 0x02763B31:
    case 0x02726225: {
        static const char16_t was[] = u"Options screen", now[] = u"Launcher menu";
        const int wasLength = sizeof(was) / 2 - 1, nowLength = sizeof(now) / 2 - 1;
        unsigned short* text = tips[hash == 0x02726225];
        int out = 0;
        for (int i = 0; own[i] != 0;) {
            if (out + nowLength >= 400) return own; // longer than any: another version's
            int same = 0;
            while (same < wasLength && own[i + same] == was[same]) same++;
            if (same == wasLength) {
                for (int c = 0; c < nowLength; c++) text[out++] = now[c];
                i += wasLength;
            } else {
                text[out++] = own[i++];
            }
        }
        text[out] = 0;
        return text;
    }
    default: return own;
    }
}

void port_update_options()
{
    g_canOpenScreen = false; // until the front end or a pause menu says otherwise, later in this update
    g_canSave = false;

    const bool metric = port::option_is("speed_units", "kmh");
    const int hud = port::option_is("hud_detail", "minimal") ? 1 : port::option_is("hud_detail", "none") ? 2 : 0;
    const bool dj = port::option_on("dj_speech", true);
    const bool arcade = port::option_on("arcade_sounds", true);
    // Both the options in use and the saved ones, which a loaded save and backing out of a screen bring back.
    tBEOptionDB& now = cBEOptionInterface::mOption;
    const bool djChanged = now.iUseDJSpeech != (unsigned int)dj;
    const bool arcadeChanged = now.iUseArcadeSFX != (unsigned int)arcade;
    for (tBEOptionDB* o : {&now, &cBELibrary::optionDB}) {
        o->iUseMetricUnits = metric;
        o->iHUDDetail = hud;
        o->iUseDJSpeech = dj;
        o->iUseArcadeSFX = arcade;
    }

    if (cSSXAudio* audio = cAudioInterface::bxAudio()) {
        const auto changed = [](ePortSound kind) {
            const float volume = port_sound_volume(kind);
            const bool differs = volume != g_volumes[kind];
            g_volumes[kind] = volume;
            return differs;
        };
        // The numbers don't matter: these ask port_sound_volume.
        if (changed(kPortSoundMusic)) audio->SetMusicVolume(0);
        if (changed(kPortSoundEffects)) audio->SetSFXVolume(0);
        if (changed(kPortSoundVoice)) audio->SetCharacterVolume(0);
        if (djChanged) audio->SetUseDJSpeech(dj);
        if (arcadeChanged) audio->SetArcadeSFX(arcade);
    }

    // A race starts with these.
    for (int view = 0; view < 2; view++) {
        cChaseCameraController::persistentPlayerChoiceType[view] = wanted_camera(view);
    }
}

void port_update_race_options(cAI* ai)
{
    cGameViewMan* views = SSXApp->getGame()->ViewMan;
    for (int i = 0; i < 2; i++) {
        const eCamAlgoType camera = wanted_camera(i);
        cChaseCameraController* chase =
            views && i < (int)views->getNumView() ? views->getView(i)->getChaseController() : 0;
        // Not taken as done until there is a camera to tell: this isn't called while the race is paused, which is when
        // the setting is mostly changed.
        if (chase && chase->getTarget() && g_cameras[i] != camera) {
            g_cameras[i] = camera;
            if (chase->CamSwitchRecord.PlayerChoiceType != camera) chase->switchCamera_UserChange(camera); // else begun with it
        }
        cPlayer* player = ai && i < ai->getNumPlayers() ? ai->getPlayer(i) : 0;
        if (player && player->Input && !player->isComputer()) {
            player->Input->Map = static_cast<cInputMap*>(SSXApp->InputMaps[port_controls(i, 0)]);
            static_cast<cBENewPlayerInterface*>(cBE::getBE()->getInterface(kInt_Newplayer))
                ->setUseDualShock(player->getAIIndex(), port::option_on(i == 0 ? "vibration" : "vibration_2", true));
        }
    }
}

void port_front_end_updated(cUIEngine* ui)
{
    // The screens whose Options button led there: the main menu, character setup, rider details and the event's rules.
    // Character select has a button of its own for loading.
    cUIState* state = ui->getStateStack()->getCurrentState();
    const unsigned int name = state ? state->getHashName() : 0;
    const bool here = state && !state->isPopup() && state->getMode() == cUIState::kUPDATE &&
                      (name == 0x02 || name == 0x0C || name == 0x0D || name == 0x14);
    g_canOpenScreen = here;
    if (g_openScreen.exchange(false) && here) {
        // As those screens did it.
        cFEStateOptions* options = new ("FEOptions", 0x100, 0) cFEStateOptions(ui, true);
        options->setMode(cUIState::kPENDINGNEXT);
        ui->getStateStack()->pushSpecial(options, false, false);
    }
}

bool port_save_chosen()
{
    g_canSave = true;
    return g_save.exchange(false);
}

int port_controls(int player, int own)
{
    if (player < 0 || player > 1) return own;
    return port::option_is(player == 0 ? "controls" : "controls_2", "pro") ? 1 : 0;
}

float port_sound_volume(ePortSound kind)
{
    return port::sound_volume(kind);
}
