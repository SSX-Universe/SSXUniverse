// SSX 3's cheats and test tools (cheats.h).
#include "cheats.h"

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

#include "../core/log.h"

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

const SsxCheat kCheats[] = {
    {"freeze", "Freeze rider", "Holds your rider where they are; everything else carries on.", SSX_CHEAT_TOGGLE},
    {"save_spot", "Save this spot", "Remembers where your rider is and which way they face.", SSX_CHEAT_ACTION},
    {"go_spot", "Go to saved spot", "Puts your rider back at the saved spot.", SSX_CHEAT_ACTION},
    {"hide_glow", "Hide light glow", nullptr, SSX_CHEAT_TOGGLE},
    {"hide_reflections", "Hide course reflections", nullptr, SSX_CHEAT_TOGGLE},
    {"hide_rider_shine", "Hide rider shine", nullptr, SSX_CHEAT_TOGGLE},
    {"hide_sparkles", "Hide snow sparkles", nullptr, SSX_CHEAT_TOGGLE},
    {"hide_shadows", "Hide shadows", nullptr, SSX_CHEAT_TOGGLE},
    {"hide_lightmaps", "Hide light maps", nullptr, SSX_CHEAT_TOGGLE},
};

// Set by the host's thread while the game waits in present; read by the game's after its next update.
std::atomic<bool> g_freeze{false};
std::atomic<bool> g_saveSpot{false};
std::atomic<bool> g_goSpot{false};

// The game thread's own.
bool g_frozen = false;
t4Vector g_frozenPos;
t4Vector g_frozenQ;
bool g_haveSpot = false;
t4Vector g_spotPos;
t4Vector g_spotFront;
// Where the rider was on its AI path: a rider far from the path it tracks is reset onto it (cResetControl).
cAIPath* g_spotPath = nullptr;
float g_spotPathParam = 0.0f;
float g_spotPrevPathParam = 0.0f;
t4Vector g_spotPathPos;

} // namespace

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
    if (strcmp(key, "freeze") == 0) return g_freeze ? 1 : 0;
    for (const RenderSwitch& s : kRenderSwitches) {
        if (strcmp(key, s.key) == 0) return port::debug_switch(s.env) ? 1 : 0;
    }
    return 0;
}

void port::cheats::set(const char* key, int32_t value)
{
    if (!key) return;
    if (strcmp(key, "freeze") == 0) {
        g_freeze = value != 0;
    } else if (strcmp(key, "save_spot") == 0) {
        g_saveSpot = true;
    } else if (strcmp(key, "go_spot") == 0) {
        g_goSpot = true;
    } else {
        for (const RenderSwitch& s : kRenderSwitches) {
            if (strcmp(key, s.key) == 0) port::debug_switch(s.env) = value != 0;
        }
    }
}

// After the AI's update (cGame::update): the rider tools act on player 1's rider.
void port_cheats_after_update(cAI* ai)
{
    if (!ai || ai->getNumRiders() <= 0) {
        g_frozen = false;
        return;
    }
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
            if (g_frozen) {
                g_frozenPos = rider->Orientation.P;
                g_frozenQ = rider->Orientation.Q;
            }
            PORT_LOGI("cheats: back to the saved spot");
        } else {
            PORT_LOGW("cheats: no spot saved yet");
        }
    }
    const bool freeze = g_freeze;
    if (freeze && !g_frozen) {
        g_frozenPos = rider->Orientation.P;
        g_frozenQ = rider->Orientation.Q;
    }
    g_frozen = freeze;
    if (g_frozen) {
        rider->Orientation.P = g_frozenPos;
        rider->Orientation.Q = g_frozenQ;
        rider->Velocity = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
        rider->GroundVelocity = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
        rider->updateOrientationImplicit();
    }
}
