// The game's update rate (ps2/tick.h): 60 in the front end, the Frame rate setting's in a race.
#include <stdlib.h>
#include <string.h>

#include "../core/log.h"
#include "bx/appman.h"
#include "input/inputpad.h"
#include "main/ssxapp.h"
#include "port_game.h"

int port_tick_hz = 60;
float port_tick_dt = 1.0f / 60.0f;
float port_tick_scale = 1.0f;
bool port_tick_frame60 = true;

namespace {

tTickGate g_frame60;
bool g_newFrame60 = true;

struct tPadEdges {
    bool pressed[24], released[24], repeated[24];
};
tPadEdges g_seen[2];  // since the last 60 Hz frame
tPadEdges g_saved[2]; // this update's, while the pads show g_seen
bool g_clearSeen = false;

void collect_pads()
{
    for (int i = 0; i < 2; i++) {
        if (g_clearSeen) {
            memset(&g_seen[i], 0, sizeof(g_seen[i]));
        }
        const cInputPad* pad = SSXApp ? SSXApp->InputPads[i] : 0;
        for (int b = 0; pad && b < pad->NumButtons && b < 24; b++) {
            g_seen[i].pressed[b] |= pad->Buttons[b].IsPressed;
            g_seen[i].released[b] |= pad->Buttons[b].IsReleased;
            g_seen[i].repeated[b] |= pad->Buttons[b].IsRepeated;
        }
    }
    g_clearSeen = port_tick_frame60;
}

} // namespace

void port_tick_begin_update()
{
    port_tick_frame60 = g_frame60.due();
    g_newFrame60 |= port_tick_frame60;
    if (port_tick_hz != 60) {
        collect_pads();
    }
}

bool port_tick_new_frame60()
{
    bool frame = g_newFrame60;
    g_newFrame60 = false;
    return frame;
}

void port_tick_align()
{
    if (port_tick_hz != 60 && !port_tick_frame60) {
        g_frame60 = tTickGate();
        port_tick_frame60 = g_frame60.due();
    }
}

void port_tick_pads_begin()
{
    for (int i = 0; port_tick_hz != 60 && i < 2; i++) {
        cInputPad* pad = SSXApp->InputPads[i];
        for (int b = 0; b < pad->NumButtons && b < 24; b++) {
            tButton& button = pad->Buttons[b];
            g_saved[i].pressed[b] = button.IsPressed;
            g_saved[i].released[b] = button.IsReleased;
            g_saved[i].repeated[b] = button.IsRepeated;
            button.IsPressed = g_seen[i].pressed[b];
            button.IsReleased = g_seen[i].released[b];
            button.IsRepeated = g_seen[i].repeated[b];
        }
    }
}

void port_tick_pads_end()
{
    for (int i = 0; port_tick_hz != 60 && i < 2; i++) {
        cInputPad* pad = SSXApp->InputPads[i];
        for (int b = 0; b < pad->NumButtons && b < 24; b++) {
            tButton& button = pad->Buttons[b];
            button.IsPressed = g_saved[i].pressed[b];
            button.IsReleased = g_saved[i].released[b];
            button.IsRepeated = g_saved[i].repeated[b];
        }
    }
}

void port_tick_race(bool race)
{
    int hz = race ? port::option_int("frame_rate", 60) : 60;
    hz = hz < 60 ? 60 : hz > 240 ? 240 : hz;
    if (hz == port_tick_hz) {
        return;
    }
    port_tick_hz = hz;
    port_tick_dt = hz == 60 ? 1.0f / 60.0f : 1.0f / (float)hz;
    port_tick_scale = 60.0f / (float)hz;
    g_frame60 = tTickGate();
    g_clearSeen = true;
    cAppMan* app = cAppMan::getAppMan();
    app->TimerHz = hz;
    app->TimerPeriod = port_tick_dt;
    app->MaxUpdateSteps = ps2_min(tickFrames(12), 24); // the pad cache holds 30
    app->ExecutionMan->setTimerHz(hz);
    PORT_LOGI("the game updates %d times a second", hz);
}
