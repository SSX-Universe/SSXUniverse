// libpad (Sony's pad library) for the game's pad code (input/), copied from SSX 3's port (games/ssx3/port/game/sdk_pad.cpp), which stays as it is: the functions
// answer from the platform's controllers (port::read_pad) instead of the IOP's pad driver.
//
// cPS2PadDevice walks libpad's setup steps (open, find the pad, set analog mode, enter pressure mode, set the
// motors' alignment) and then reads 20 bytes of pad data a frame. A native pad is always a DualShock 2 that is
// already in analog/pressure mode, so every request succeeds at once and the data comes from read_pad.
#include <string.h>

#include "port_game.h"

namespace {

// libpad's pad states and request states.
constexpr int PAD_STATE_DISCONN = 0;
constexpr int PAD_STATE_STABLE = 6;
constexpr int PAD_RSTAT_COMPLETE = 0;
// Mode IDs: 7 = analog (DualShock).
constexpr int PAD_TYPE_ANALOG = 7;

bool read(int port, port::PadState* state)
{
    if (port < 0 || port >= 2) {
        return false;
    }
    if (port::read_pad(port, state)) {
        return true;
    }
    if (port == 1 && port::test_players() == 2) { // a test run's second player
        memset(state, 0, sizeof(*state));
        state->buttons = 0xFFFF;
        state->rx = state->ry = state->lx = state->ly = 128;
        port::test_ride_second(state);
        return true;
    }
    return false;
}

bool connected(int port)
{
    port::PadState state;
    return read(port, &state);
}

} // namespace

extern "C" {

// scePadPortOpen: 1 = opened.
int scePadPortOpen(int port, int slot, void* dmaBuffer)
{
    (void)slot;
    (void)dmaBuffer;
    return port >= 0 && port < 2 ? 1 : 0;
}

// scePadPortClose.
int scePadPortClose(int port, int slot)
{
    (void)port;
    (void)slot;
    return 1;
}

// scePadGetState: stable when a controller is there.
int scePadGetState(int port, int slot)
{
    (void)slot;
    return connected(port) ? PAD_STATE_STABLE : PAD_STATE_DISCONN;
}

// scePadInfoMode: term 1 = the current mode ID, 2 = the extended ID (both analog).
int scePadInfoMode(int port, int slot, int term, int offset)
{
    (void)port;
    (void)slot;
    (void)offset;
    return (term == 1 || term == 2) ? PAD_TYPE_ANALOG : 0;
}

// scePadSetMainMode: accepted.
int scePadSetMainMode(int port, int slot, int offset, int lock)
{
    (void)port;
    (void)slot;
    (void)offset;
    (void)lock;
    return 1;
}

// scePadInfoPressMode: pressure-sensitive buttons are available.
int scePadInfoPressMode(int port, int slot)
{
    (void)port;
    (void)slot;
    return 1;
}

// scePadEnterPressMode: accepted.
int scePadEnterPressMode(int port, int slot)
{
    (void)port;
    (void)slot;
    return 1;
}

// scePadGetReqState: every request has completed.
int scePadGetReqState(int port, int slot)
{
    (void)port;
    (void)slot;
    return PAD_RSTAT_COMPLETE;
}

// scePadInfoAct: with actuator -1, the number of motors (two).
int scePadInfoAct(int port, int slot, int actuator, int term)
{
    (void)port;
    (void)slot;
    (void)term;
    return actuator == -1 ? 2 : 0;
}

// scePadSetActAlign: accepted.
int scePadSetActAlign(int port, int slot, const unsigned char* align)
{
    (void)port;
    (void)slot;
    (void)align;
    return 1;
}

// scePadRead: the DualShock 2's 32-byte reply. data[0] = 0 (success), data[1] = 0x79 (pressure mode),
// data[2..3] = buttons (active low), data[4..7] = right x/y and left x/y, data[8..19] = button pressures.
// Returns the number of bytes, 0 when no pad is there.
int scePadRead(int port, int slot, unsigned char* data)
{
    (void)slot;
    port::PadState state;
    memset(data, 0, 32);
    if (!read(port, &state)) {
        data[0] = 0xFF;
        return 0;
    }
    if (port == 0) port::test_ride(&state);
    data[0] = 0;
    data[1] = 0x79;
    data[2] = (unsigned char)(state.buttons & 0xFF);
    data[3] = (unsigned char)(state.buttons >> 8);
    data[4] = state.rx;
    data[5] = state.ry;
    data[6] = state.lx;
    data[7] = state.ly;
    memcpy(&data[8], state.pressure, sizeof(state.pressure));
    return 32;
}

// scePadSetActDirect: data[0] switches the small motor on, data[1] is the large one's speed (the order that
// cPS2PadDevice's alignment asks for).
int scePadSetActDirect(int port, int slot, const unsigned char* data)
{
    (void)slot;
    port::rumble(port, data[1] / 255.0f, data[0] ? 1.0f : 0.0f);
    return 1;
}

} // extern "C"
