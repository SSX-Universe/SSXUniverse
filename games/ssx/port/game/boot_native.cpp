// The port's boot: the native counterpart of bx/ps2main.cpp (left out of the build). bxInit there rebooted the IOP,
// loaded its modules and read the drive's clock, and initLibraries set up the heap, the timer, the file system, the
// renderer and the sound; here only those are left. The vertical blank's interrupt, which drives the game's clock and its
// reading of the pads (bx/appman.cpp), is a thread that runs the handler the game installed 60 times a second.
#include <stdlib.h>
#include <time.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#include "common.h"
#include "bx/appman.h"
#include "bx/bxutil.h"
#include "filesys_internal.h"
#include "realmem.h"
#include "realthread.h"
#include "realtimer.h"
#include "render/unknown295e90.h"
#include "_Unknown/tu_00256188.h"

#include "port_game.h"
#include "../core/arena.h"
#include "../core/log.h"
#include "../core/threads.h"

void BXsrand(unsigned int seed);
void SSXAUDIO_Init();
void SSXAUDIO_DeInit();
void ASYNCFILE_restore();
void ASYNCFILE_init(int a, int b);
extern int gNoDiscFileSystem;
extern "C" {
void func_001BD2F8(cUnknown295E90* graphics); // the renderer's start
void func_001BD318(cUnknown295E90* graphics); // and end
void FILE_setcurrentpath(const char* path);
int SYNCTASK_run(int value);
void MEM_initadr(void* start, int size);
}

namespace {

constexpr int kVBlankStart = 3; // the interrupt's cause

std::atomic<int (*)(int)> g_vblank{nullptr};
std::atomic<bool> g_quit_vblank{false};
std::thread g_vblank_thread;

// Pictures of the game's clock, for whoever waits for the next.
std::mutex g_tick_mutex;
std::condition_variable g_tick_cond;
unsigned int g_ticks = 0;

void vblank_thread()
{
    using clock = std::chrono::steady_clock;
    auto next = clock::now();
    while (!g_quit_vblank) {
        const int speed = port_uncapped() ? 1 : port::test_speed();
        const auto period = std::chrono::nanoseconds(1000000000LL / port::tick_clock_hz() / speed);
        if (speed > 1) {
            // Windows may round a hidden window's short waits up to 15.6 ms, and a sped-up test run's is hidden.
            while (clock::now() < next && !port::leaving()) std::this_thread::yield();
        } else {
            std::this_thread::sleep_until(next);
        }
        if (port::leaving()) break;
        next += period;
        if (clock::now() > next + period * 4) {
            next = clock::now() + period; // fell far behind (debugger, suspend): don't burst
        }
        if (port::host_holding()) continue;
        if (int (*handler)(int) = g_vblank) handler(kVBlankStart);
        {
            std::lock_guard<std::mutex> lock(g_tick_mutex);
            g_ticks++;
        }
        g_tick_cond.notify_all();
    }
}

// The game heap. On the PS2 it was all the memory after the program (about 26 MB); the port's structures are larger
// (64-bit pointers), so it gets more, as SSX 3's does.
constexpr unsigned int kGameHeapSize = 512u << 20;

char* g_game_heap = nullptr;

} // namespace

bool port::in_game_heap(const void* block)
{
    return g_game_heap != nullptr && (const char*)block >= g_game_heap && (const char*)block < g_game_heap + kGameHeapSize;
}

extern "C" {

int AddIntcHandler(int cause, int (*handler)(int), int)
{
    if (cause == kVBlankStart) g_vblank = handler;
    return cause + 1;
}

int RemoveIntcHandler(int cause, int id)
{
    if (cause == kVBlankStart) g_vblank = nullptr;
    return id;
}

} // extern "C"

// The game polls its pad cache for the next update's input and draws only once it had some, going round in between as fast
// as it can. A moment's rest there, until the clock has moved on, is all that is missing.
void port_wait_for_input()
{
    std::unique_lock<std::mutex> lock(g_tick_mutex);
    const unsigned int now = g_ticks;
    // At most a millisecond: a tick reaches the pads through another thread, just after this one is told.
    g_tick_cond.wait_for(lock, std::chrono::milliseconds(1), [now] { return g_ticks != now; });
    lock.unlock();
    port::check_leaving();
}

// Held while a loading screen's picture is drawn (main/loadmodules.cpp), on the thread that reads the pads.
static std::mutex g_load_module_mutex;
void port_lock_load_module() { g_load_module_mutex.lock(); }
void port_unlock_load_module() { g_load_module_mutex.unlock(); }

// What the game's own checks (bxassert.h) find. Its release build kept their tests but did nothing about them.
void port_assert_failed(const char* condition, const char* file, int line)
{
    PORT_LOGW("the game's check failed: %s (%s:%d)", condition, file, line);
}

// The PS2 measured how much of the memory around the heap was used; there is no such memory here.
void reportUsedMemory() {}

void port::film_wait()
{
    port::check_leaving();
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

void port::film_note(const char* name, int pictures, bool skipped)
{
    if (pictures < 0) {
        PORT_LOGI("film %s starts", name);
    } else {
        PORT_LOGI("film %s %s after %d pictures", name, skipped ? "skipped" : "ended", pictures);
    }
}

// main, bxInit and initLibraries without the IOP and the hardware.
int port::run_game(int, char**)
{
    PORT_LOGI("starting the game");
    BXsrand((unsigned int)time(nullptr));
    THREAD_init(0);
    void* heap = port::arena_alloc(kGameHeapSize, 64);
    if (heap == nullptr) {
        PORT_LOGE("could not allocate the %u MB game heap", kGameHeapSize >> 20);
        return 1;
    }
    g_game_heap = (char*)heap;
    MEM_initadr(heap, (int)kGameHeapSize);
    REAL__inittimer(0x3C);
    gNoDiscFileSystem = 0; // read by the disc's files (disc_native.cpp)
    FILESYS_init(0x30, 0, 0x20);
    FILE_setcurrentpath("cd:");
    ASYNCFILE_init(0x10, 0);
    func_001BD2F8(&D_00295E90);
    SYNCTASK_run(0);
    SSXAUDIO_Init();
    g_vblank_thread = port::start_thread(vblank_thread);
    static char path[] = "ssx";
    D_002852F8.Init(path);
    D_002852F8.Run();
    D_002852F8.Purge();
    g_quit_vblank = true;
    if (g_vblank_thread.joinable()) g_vblank_thread.join();
    ASYNCFILE_restore();
    func_001BD318(&D_00295E90);
    SSXAUDIO_DeInit();
    return 0;
}
