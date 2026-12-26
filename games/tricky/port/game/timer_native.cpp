// realcore's timer, natively: the counterpart of realcore/system/ps2/inittmr.cpp (left out of the build), where EE
// timer 1 interrupted TIMERhz times a second. Here a thread ticks at that rate and runs the timer clients, as in SSX 3's
// port (games/ssx3/port/game/system_native.cpp). The functions that don't touch the hardware are inittmr.cpp's own.
#include <atomic>
#include <chrono>
#include <thread>

#include "common.h"
#include "eekernel.h"
#include "realthread.h"
#include "realtimer.h"

#include "port_game.h"
#include "ps2/tick.h"
#include "../core/threads.h"

extern "C" {

// inittmr.cpp's data, with the same meanings: the timer clients and the timer's state. The rate and the tick counts
// are the decomp's own (realtimer.h).
void (*tmrsub[8])(void) = {0};
int hTimerId = 0;
unsigned short uSecTime = 0;

// Releases one lock of a mutex createThreadLock made; the last one signals the semaphore (inittmr.cpp's).
void releaseThreadLock(int sema)
{
    if (--gSemaOwners[sema].count == 0) {
        gSemaOwners[sema].owner = 0;
        SignalSema(sema);
    }
}

// Adds a timer client, once (inittmr.cpp's).
void addTimerCallback(void (*callback)(void))
{
    int i;
    for (i = 0; i < 8; i++) {
        if (tmrsub[i] == callback) {
            return;
        }
    }
    for (i = 0; i < 8; i++) {
        if (!tmrsub[i]) {
            tmrsub[i] = callback;
            return;
        }
    }
}

// Removes a timer client (inittmr.cpp's).
void removeTimerCallback(void (*callback)(void))
{
    for (int i = 0; i < 8; i++) {
        if (tmrsub[i] == callback) {
            tmrsub[i] = 0;
            return;
        }
    }
}

// One tick: what timer 1's interrupt did, minus the timer registers.
int tmrint(int cause)
{
    (void)cause;
    ticks++;
    libticks++;
    for (int i = 0; i < 8; i++) {
        if (tmrsub[i] != 0) {
            tmrsub[i]();
        }
    }
    return 0;
}

} // extern "C"

namespace {

// Never destroyed: the host may end the process with the thread still running, and Windows runs the library's
// static destructors then (a joinable std::thread's destructor aborts).
std::thread& g_timer_thread = *new std::thread;
std::atomic<bool> g_timer_stop{false};

} // namespace

extern "C" {

// Starts the tick thread at hz ticks a second (0 means 100) and returns the rate it got, computed as the PS2 did from
// the bus clock divider, so that TIMERhz has the same value (60 for 60).
int REAL__inittimer(int hz)
{
    if (hTimerId != 0) {
        return TIMERhz;
    }
    if (hz == 0) {
        hz = 100;
    }
    if (hz < 196) {
        uSecTime = (unsigned short)((0x8CA00 + hz / 2) / hz);
        TIMERhz = 0x8CA00 / uSecTime;
    } else if (hz < 3150) {
        uSecTime = (unsigned short)((0x8CA000 + hz / 2) / hz);
        TIMERhz = 0x8CA000 / uSecTime;
    } else {
        uSecTime = (unsigned short)((0x8CA0000 + hz / 2) / hz);
        TIMERhz = 0x8CA0000 / uSecTime;
    }
    hTimerId = 1;
    g_timer_stop = false;
    int rate = TIMERhz;
    g_timer_thread = port::start_thread([rate] {
        auto next = std::chrono::steady_clock::now();
        std::chrono::nanoseconds period;
        while (!g_timer_stop && !port::leaving()) {
            period = std::chrono::nanoseconds(1000000000LL / rate / (port_uncapped() ? 1 : port::test_speed()));
            next += period;
            std::this_thread::sleep_until(next);
            if (port::host_holding()) {
                next = std::chrono::steady_clock::now(); // the in-game menu is open: the time waits
                continue;
            }
            tmrint(10);
        }
    });
    REAL_addexit(TIMER_restore);
    return TIMERhz;
}

void TIMER_restore(void)
{
    if (hTimerId != 0) {
        g_timer_stop = true;
        if (g_timer_thread.joinable()) {
            g_timer_thread.join();
        }
        hTimerId = 0;
    }
}

} // extern "C"
