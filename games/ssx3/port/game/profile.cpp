// The benchmark mode (Settings > Games > Uncapped, ps2/tick.h): draws race frames again and again between updates, and
// logs where the game thread's time goes.
#include <chrono>

#include "../core/log.h"
#include "bx/appman.h"
#include "main/game.h"
#include "main/ssxapp.h"
#include "port_game.h"

namespace {

using Clock = std::chrono::steady_clock;

bool g_on = false;
int g_stage = kProfileIdle;
double g_spent[kProfileStages] = {};
double g_worst = 0.0;  // the longest update and frame together, in seconds
double g_busy = 0.0;   // this update and frame so far
int g_updates = 0, g_frames = 0;
Clock::time_point g_since, g_start;

double seconds(Clock::time_point from, Clock::time_point to)
{
    return std::chrono::duration<double>(to - from).count();
}

} // namespace

int port_profile_stage(int stage)
{
    const int previous = g_stage;
    if (!g_on) {
        g_stage = stage;
        return previous;
    }
    const Clock::time_point now = Clock::now();
    const double spent = seconds(g_since, now);
    g_spent[g_stage] += spent;
    if (g_stage != kProfileIdle) g_busy += spent;
    g_since = now;
    if (stage == kProfileUpdate && previous != stage) g_updates++;
    g_stage = stage;
    return previous;
}

void port_profile_frame()
{
    static int recheck = 0;
    if (!(recheck++ & 31)) {
        const bool on = port::option_on("uncapped", false);
        if (on != g_on) {
            g_on = on;
            g_since = g_start = Clock::now();
            g_worst = g_busy = 0.0;
            g_updates = g_frames = 0;
            for (double& s : g_spent) s = 0.0;
        }
    }
    if (!g_on) return;
    port_profile_stage(g_stage);
    g_frames++;
    if (g_busy > g_worst) g_worst = g_busy;
    g_busy = 0.0;
    const double span = seconds(g_start, g_since);
    if (span < 5.0) return;
    const double frame = 1000.0 / g_frames;
    PORT_LOGI("benchmark: %.0f frames, %.0f updates a second; per frame: draw %.2f ms, build %.2f, host %.2f; "
              "per update %.2f; idle %.0f%%; longest frame %.1f ms",
              g_frames / span, g_updates / span, g_spent[kProfileDraw] * frame, g_spent[kProfileBuild] * frame,
              g_spent[kProfileHost] * frame, g_updates ? g_spent[kProfileUpdate] * 1000.0 / g_updates : 0.0,
              g_spent[kProfileIdle] * 100.0 / span, g_worst * 1000.0);
    g_start = g_since;
    g_worst = 0.0;
    g_updates = g_frames = 0;
    for (double& s : g_spent) s = 0.0;
}

bool port_uncapped()
{
    return g_on && SSXApp && SSXApp->Game && cAppMan::getAppMan()->ActiveModule == (cAppModule*)SSXApp->Game;
}
