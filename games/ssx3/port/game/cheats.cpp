// SSX 3's cheats and test tools (cheats.h).
#include "cheats.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <map>
#include <mutex>
#include <string>

#include "ssx/host/host_api.h"

#include "common.h"
#include "ai/ai.h"
#include "ai/player.h"
#include "ai/rider.h"
#include "ai/riderhandler.h"
#include "animation/animmodel.h"
#include "main/game.h"
#include "main/sectionman.h"
#include "main/ssxapp.h"
#include "object/skybox.h"
#include "ps2/cheats.h"
#include "ps2/options.h"
#include "ps2/riders.h"
#include "render/rendertoggles.h"

#include "../core/log.h"
#include "options_native.h"
#include "port_game.h"

namespace {

// The render switches the Cheats page can flip, with the environment names the port's code reads them by.
struct RenderSwitch {
    const char* key;
    const char* env;
};
const RenderSwitch kRenderSwitches[] = {
    {"hide_glow", "SSX3AR_NO_GLOW"},
    {"hide_reflections", "SSX3AR_NO_REFLECTIONS"},
    {"hide_rider_shine", "SSX3AR_NO_CHAR_SPECULAR"},
    {"hide_sparkles", "SSX3AR_NO_SPARKLES"},
    {"hide_shadows", "SSX3AR_NO_SHADOWS"},
    {"hide_lightmaps", "SSX3AR_NO_LIGHTMAPS"},
};

// The skies are the first sections' of each group of courses, named here after its race (cSectionMan::mLocationMap).
const char* const kSkies[] = {"The course's own", "Snow Jam", "Metro-City", "Ruthless Ridge", "Intimidator", "Gravitude", 0};
constexpr int kFirstSky = 44;

const char* const kSizes[] = {"Tiny", "Small", "Normal", "Big", "Giant", 0};
const float kSizeFactors[] = {0.5f, 0.75f, 1.0f, 1.5f, 2.5f};
constexpr int kNormalSize = 2;

// The headings they are listed under.
const char kCatRider[] = "Your rider";
const char kCatOthers[] = "Computer riders";
const char kCatPlaces[] = "Places";
const char kCatLooks[] = "Look";

const SsxCheat kCheats[] = {
    {"game_screen", "Save, load and cheat codes", nullptr, SSX_CHEAT_MENU_ROW, nullptr, nullptr},
    {"save_progress", "Save", nullptr, SSX_CHEAT_MENU_ROW, nullptr, nullptr},
    {"unlimited_boost", "Unlimited boost", nullptr, SSX_CHEAT_TOGGLE, nullptr, kCatRider},
    {"spectral", "Spectral mode", "Ultra Uber: a ghostly rider with endless, much faster boost.", SSX_CHEAT_TOGGLE, nullptr, kCatRider},
    {"max_stats", "Full rider stats", "Every stat of your rider at its highest.", SSX_CHEAT_TOGGLE, nullptr, kCatRider},
    {"quick_recovery", "Quick recovery from wipeouts", nullptr, SSX_CHEAT_TOGGLE, nullptr, kCatRider},
    {"rider_size", "Rider size", nullptr, SSX_CHEAT_CHOICE, kSizes, kCatRider},
    {"freeze", "Freeze rider", "Holds your rider where they are; everything else carries on.", SSX_CHEAT_TOGGLE, nullptr, kCatRider},
    {"others_size", "Computer riders' size", nullptr, SSX_CHEAT_CHOICE, kSizes, kCatOthers},
    {"freeze_others", "Freeze computer riders", nullptr, SSX_CHEAT_TOGGLE, nullptr, kCatOthers},
    {"save_spot", "Save this spot", "Remembers where your rider is and which way they face.", SSX_CHEAT_ACTION, nullptr, kCatPlaces},
    {"go_spot", "Go to saved spot", "Puts your rider back at the saved spot.", SSX_CHEAT_ACTION, nullptr, kCatPlaces},
    {"sky", "Sky", "Takes a moment to load.", SSX_CHEAT_CHOICE, kSkies, kCatLooks},
    {"hide_hud", "Hide race display", nullptr, SSX_CHEAT_TOGGLE, nullptr, kCatLooks},
    {"hide_sky", "Hide sky", nullptr, SSX_CHEAT_TOGGLE, nullptr, kCatLooks},
    {"hide_trails", "Hide board trails", nullptr, SSX_CHEAT_TOGGLE, nullptr, kCatLooks},
    {"hide_glow", "Hide light glow", nullptr, SSX_CHEAT_TOGGLE, nullptr, kCatLooks},
    {"hide_reflections", "Hide course reflections", nullptr, SSX_CHEAT_TOGGLE, nullptr, kCatLooks},
    {"hide_rider_shine", "Hide rider shine", nullptr, SSX_CHEAT_TOGGLE, nullptr, kCatLooks},
    {"hide_sparkles", "Hide snow sparkles", nullptr, SSX_CHEAT_TOGGLE, nullptr, kCatLooks},
    {"hide_shadows", "Hide shadows", nullptr, SSX_CHEAT_TOGGLE, nullptr, kCatLooks},
    {"hide_lightmaps", "Hide light maps", nullptr, SSX_CHEAT_TOGGLE, nullptr, kCatLooks},
};

// Set by the host's thread while the game waits in present; read by the game's after its next update.
struct Value {
    const char* key;
    std::atomic<int> value;
};
Value g_unlimitedBoost{"unlimited_boost", {0}};
Value g_spectral{"spectral", {0}};
Value g_maxStats{"max_stats", {0}};
Value g_quickRecovery{"quick_recovery", {0}};
Value g_riderSize{"rider_size", {kNormalSize}};
Value g_othersSize{"others_size", {kNormalSize}};
Value g_sky{"sky", {0}};
Value g_freeze{"freeze", {0}};
Value g_freezeOthers{"freeze_others", {0}};
Value g_hideHud{"hide_hud", {0}};
Value g_hideSky{"hide_sky", {0}};
Value g_hideTrails{"hide_trails", {0}};
Value* const kValues[] = {&g_unlimitedBoost, &g_spectral, &g_maxStats, &g_quickRecovery, &g_riderSize, &g_othersSize, &g_sky,
                          &g_freeze, &g_freezeOthers, &g_hideHud, &g_hideSky, &g_hideTrails};
std::atomic<bool> g_saveSpot{false};
std::atomic<bool> g_goSpot{false};

// The game thread's own.
struct Frozen {
    bool on = false;
    t4Vector pos;
    t4Vector q;

    void take(const cRider* rider)
    {
        pos = rider->Orientation.P;
        q = rider->Orientation.Q;
    }

    void update(cRider* rider, bool freeze)
    {
        if (freeze && !on) {
            take(rider);
        }
        on = freeze;
        if (on) {
            rider->Orientation.P = pos;
            rider->Orientation.Q = q;
            rider->Velocity = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
            rider->GroundVelocity = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
            rider->updateOrientationImplicit();
        }
    }
};
Frozen g_frozen[PORT_MAX_RIDERS];

// A value of a rider's that a cheat replaces while it is on. The game sets its own again for each race, which is seen
// by the value no longer being the cheat's.
template <typename T> struct Override {
    bool on = false;
    T own;
    T set;

    void update(T& value, bool want, T replacement)
    {
        if (on && value != set) {
            on = false; // the game has set it anew
        }
        if (want && (!on || set != replacement)) {
            if (!on) {
                own = value;
            }
            value = set = replacement;
            on = true;
        } else if (!want && on) {
            value = own;
            on = false;
        }
    }
};
Override<int> g_boostModes[PORT_MAX_RIDERS];
Override<int> g_statLevels[PORT_MAX_RIDERS];
Override<int> g_recoveries[PORT_MAX_RIDERS];

// The game's own hidden Ultra Uber, which a button code turned on: cCheatFX keeps it up while its state is 1.
struct Spectral {
    bool on = false;
    int boostMode = kBOOST_Normal; // the event's own

    void update(cRider* rider, bool want, const Override<int>& boost)
    {
        tCheatState& cheat = rider->RiderHandler->cCheatFX::m_cheatState;
        if (want && cheat.m_state != 1) { // also again for each race
            boostMode = boost.on ? boost.own : rider->mBoostMode;
            cheat.m_state = 1;
            on = true;
        } else if (!want && on) {
            cheat.m_state = 0;
            on = false;
            if (rider->UberState == eUS_UltraUber) {
                // As cCheatFX::update ends it, but back to the event's boost rather than always the normal one.
                rider->UberState = eUS_None;
                rider->mAllowNaturalAir = 1;
                rider->BoostPowerBar = 0.0f;
                rider->UberStateSec = 0.0f;
                rider->TrickBoostSec = 0.0f;
                rider->SpeedBoostSec = 0.0f;
                rider->mBoostMode = boostMode;
            }
        }
    }
};
Spectral g_spectrals[PORT_MAX_RIDERS];

// A rider's size: the scale the game gave the model, and the one set here (0 while it has the game's).
struct Size {
    float ownLength = 1.0f, ownWidth = 1.0f;
    float set = 0.0f;

    void update(cAnimModel* model, float factor)
    {
        if (set != 0.0f && model->ScaleVect.x != set) {
            set = 0.0f; // a new model
        }
        if (set == 0.0f) {
            if (factor == 1.0f) {
                return;
            }
            ownLength = model->ScaleVect.x;
            ownWidth = model->ScaleVect.y;
        }
        const float length = ownLength * factor;
        if (model->ScaleVect.x != length) {
            model->setScale(length, ownWidth * factor);
        }
        set = factor == 1.0f ? 0.0f : length;
    }
};
Size g_sizes[PORT_MAX_RIDERS];

int g_skyTaken = 0;        // the choice last acted on
bool g_skyPending = false; // the new one isn't up yet
bool g_haveSpot = false;
t4Vector g_spotPos;
t4Vector g_spotFront;
// Where the rider was on its AI path: a rider far from the path it tracks is reset onto it (cResetControl).
cAIPath* g_spotPath = nullptr;
float g_spotPathParam = 0.0f;
float g_spotPrevPathParam = 0.0f;
t4Vector g_spotPathPos;

float size_factor(const Value& size)
{
    const int i = size.value;
    return i >= 0 && i < (int)(sizeof(kSizeFactors) / sizeof(kSizeFactors[0])) ? kSizeFactors[i] : 1.0f;
}

// Brings a newly chosen sky in during play, the way the game changes it between peaks: load it beside the old one,
// swap, unload the old one. Later loads get it from port_choose_sky.
void update_sky()
{
    if (g_sky.value != g_skyTaken) {
        g_skyTaken = g_sky.value;
        g_skyPending = true;
    }
    if (!g_skyPending) {
        return;
    }
    cSectionMan* sections = SSXApp->getGame()->getSectionMan();
    const int sky = port_choose_sky(cSectionMan::mLocationMap[sections->mBELocationID].iBESkySectionID);
    const int world = sky >= 0 ? sections->getWorldSectionIDFromBESectionID((eBESectionID)sky) : -1;
    if (world < 0 || (SSXApp->getGame()->getSkyBox()->getSection() == world && !sections->m_bSkySwapPending)) {
        g_skyPending = false;
        return;
    }
    if (cSectionMan::mSectionMap[sky].State == 2) {
        sections->skyLoadComplete((eBESectionID)sky); // already in
    } else {
        sections->activateSection((eBESectionID)sky);
    }
    sections->tiggerskyswap();
}

} // namespace

int port_choose_sky(int sky)
{
    const int choice = g_sky.value;
    return sky >= 0 && choice >= 1 && choice <= 5 ? kFirstSky + choice - 1 : sky;
}

bool port_time_milliseconds()
{
    return port::option_on("time_milliseconds", false);
}

char* port_time_text(int ticks)
{
    static char text[32];
    const int seconds = ticks / 60;
    const int hours = seconds / 3600;
    const int milliseconds = ticks % 60 * 1000 / 60;
    if (hours > 0) {
        snprintf(text, sizeof(text), "%02d:%02d:%02d.%03d", hours, seconds / 60 % 60, seconds % 60, milliseconds);
    } else {
        snprintf(text, sizeof(text), "%02d:%02d.%03d", seconds / 60, seconds % 60, milliseconds);
    }
    return text;
}

bool port_hud_hidden()
{
    return g_hideHud.value != 0;
}

bool& port::debug_switch(const char* name)
{
    static std::mutex lock;
    static std::map<std::string, bool> switches; // nodes never move
    std::lock_guard<std::mutex> guard(lock);
    auto it = switches.find(name);
    if (it == switches.end()) {
        it = switches.emplace(name, getenv(name) != 0).first;
    }
    return it->second;
}

const SsxCheat* port::cheats::list(uint32_t* count)
{
    *count = (uint32_t)(sizeof(kCheats) / sizeof(kCheats[0]));
    return kCheats;
}

int32_t port::cheats::get(const char* key)
{
    if (!key) return 0;
    int32_t row = 0;
    if (menu_rows::get(key, &row)) return row;
    for (const Value* v : kValues) {
        if (strcmp(key, v->key) == 0) return v->value;
    }
    for (const RenderSwitch& s : kRenderSwitches) {
        if (strcmp(key, s.key) == 0) return port::debug_switch(s.env) ? 1 : 0;
    }
    return 0;
}

void port::cheats::set(const char* key, int32_t value)
{
    if (!key || menu_rows::set(key)) return;
    for (Value* v : kValues) {
        if (strcmp(key, v->key) == 0) {
            v->value = value;
            return;
        }
    }
    if (strcmp(key, "save_spot") == 0) {
        g_saveSpot = true;
    } else if (strcmp(key, "go_spot") == 0) {
        g_goSpot = true;
    } else {
        for (const RenderSwitch& s : kRenderSwitches) {
            if (strcmp(key, s.key) == 0) port::debug_switch(s.env) = value != 0;
        }
    }
}

// After the AI's update (cGame::update). The saved spot and Freeze rider act on player 1's rider; the other rider
// cheats on every player's, or every computer rider's.
void port_cheats_after_update(cAI* ai)
{
    port_update_race_options(ai);
    cRenderToggles::m_DisableSkyBox = g_hideSky.value;
    cRenderToggles::m_DisableBoardTrail = g_hideTrails.value;
    if (!ai || ai->getNumRiders() <= 0) {
        for (Frozen& f : g_frozen) f.on = false;
        return;
    }
    update_sky();
    cRider* rider = ai->getPlayer(0);
    if (!rider) {
        return;
    }
    if (g_saveSpot.exchange(false)) {
        g_spotPos = rider->Orientation.P;
        g_spotFront = rider->Transform.getYAxis();
        g_spotPath = rider->getAIPath();
        g_spotPathParam = rider->PathParam;
        g_spotPrevPathParam = rider->PrevPathParam;
        g_spotPathPos = rider->PathPos;
        g_haveSpot = true;
        PORT_LOGI("cheats: saved the spot %.0f %.0f %.0f", g_spotPos.x, g_spotPos.y, g_spotPos.z);
    }
    if (g_goSpot.exchange(false)) {
        if (g_haveSpot) {
            // As cResetControl puts a rider back: on its path where it was, then riding on through the air.
            rider->setAIPath(g_spotPath);
            rider->PathParam = g_spotPathParam;
            rider->PrevPathParam = g_spotPrevPathParam;
            rider->PathPos = g_spotPathPos;
            rider->putAt(g_spotPos, g_spotFront, -1.0f, kAID_CruiseFwd);
            rider->cleanupAfterPutAt(true);
            rider->setControlState(CS_NaturalAir);
            rider->setMotionState(MS_Air);
            g_frozen[rider->getAIIndex()].take(rider);
            PORT_LOGI("cheats: back to the saved spot");
        } else {
            PORT_LOGW("cheats: no spot saved yet");
        }
    }
    for (int i = 0; i < ai->getNumRiders() && i < PORT_MAX_RIDERS; i++) {
        cRider* r = ai->getRider(i);
        if (!r) {
            continue;
        }
        const bool computer = r->isComputer();
        g_frozen[i].update(r, computer ? g_freezeOthers.value != 0 : r == rider && g_freeze.value != 0);
        g_spectrals[i].update(r, !computer && g_spectral.value, g_boostModes[i]);
        g_boostModes[i].update(r->mBoostMode, !computer && g_unlimitedBoost.value, kBOOST_Unlimited);
        g_statLevels[i].update(r->mForcedAttribLevel, !computer && g_maxStats.value, 11); // the most a stat can be
        g_recoveries[i].update(r->mWipeoutRecoveryMode, !computer && g_quickRecovery.value, kWRM_Faster);
        if (r->getAnimModel()) {
            g_sizes[i].update(r->getAnimModel(), size_factor(computer ? g_othersSize : g_riderSize));
        }
    }
}
