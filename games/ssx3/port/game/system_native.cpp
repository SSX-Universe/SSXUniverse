// The port's system layer: what the PS2's EE kernel and the excluded system units provided, done natively.
//
// - Kernel semaphores and thread ids (CreateSema, WaitSema, GetThreadId, ...), for realcore's MUTEX code
//   (realcore/system/cmn/mutex2.cpp), which stays as it is. They are OS primitives here: the EE kernel's
//   scheduler isn't reproduced.
// - realcore's THREAD_* API (realcore/system/ps2/threads.cpp, left out of the build), on std::thread.
// - realcore's timer (realcore/system/ps2/inittmr.cpp, left out): EE timer 1's interrupt is a thread that ticks
//   at TIMERhz and runs the timer clients.
// - The IOP loader (bx/ioploader.cpp, left out): there is no IOP and no modules to load.
// - The boot sequence (bx/ps2main.cpp's systemInit and main, left out): port::run_game.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#include "memory_watch.h"
#include "../core/arena.h"
#include "../core/log.h"
#include "../core/threads.h"
#include "abortmsg.h"
#include "asyncfile.h"
#include "bx/appman.h"
#include "bx/bxutil.h"
#include "bx/memman.h"
#include "bx/ps2main.h"
#include "eekernel.h"
#include "fe/fereal.h"
#include "filesys.h"
#include "port_game.h"
#include "graphics_native.h"
#include "realexit.h"
#include "realmem.h"
#include "realtimer.h"
#include "synctask.h"
#include "thread.h"

// ==== EE kernel: thread ids and semaphores ===================================================================

namespace {

std::atomic<int> g_next_thread_id{1};
thread_local int t_thread_id = 0;

int this_thread_id()
{
    if (t_thread_id == 0) {
        t_thread_id = g_next_thread_id++;
    }
    return t_thread_id;
}

// The semaphores live in a fixed table, as in the EE kernel (which has 256). Nothing here allocates: the game's
// own mutexes are semaphores, and the game's operator new takes one, so a semaphore call that allocated would
// re-enter itself.
constexpr int MAX_SEMAS = 1024;

struct Semaphore {
    std::mutex lock;
    std::condition_variable cond;
    int count = 0;
    int max = 0;
    std::atomic<bool> used{false};
};

std::mutex g_semas_lock; // held only while a slot is claimed
Semaphore g_semas[MAX_SEMAS];

// The semaphore for an id (its slot + 1), or null.
Semaphore* sema(int id)
{
    if (id < 1 || id > MAX_SEMAS) {
        return nullptr;
    }
    Semaphore* s = &g_semas[id - 1];
    return s->used.load(std::memory_order_acquire) ? s : nullptr;
}

// The EE kernel's error codes.
constexpr int KE_UNKNOWN_SEMID = -408;
constexpr int KE_SEMA_ZERO = -419;
constexpr int KE_SEMA_OVF = -420;

int signal(int id)
{
    auto s = sema(id);
    if (!s) {
        return KE_UNKNOWN_SEMID;
    }
    std::lock_guard<std::mutex> guard(s->lock);
    if (s->max > 0 && s->count >= s->max) {
        return KE_SEMA_OVF;
    }
    s->count++;
    s->cond.notify_one();
    return id;
}

} // namespace

extern "C" {

// The calling thread's id: a small number of the port's own (the first thread to ask gets 1). This also keeps
// the game's GetThreadId from binding to Windows' function of the same name.
int GetThreadId(void)
{
    return this_thread_id();
}

int CreateSema(SemaParam* param)
{
    std::lock_guard<std::mutex> guard(g_semas_lock);
    for (int i = 0; i < MAX_SEMAS; i++) {
        Semaphore& s = g_semas[i];
        if (!s.used.load(std::memory_order_relaxed)) {
            {
                std::lock_guard<std::mutex> sguard(s.lock);
                s.count = param->initCount;
                s.max = param->maxCount;
            }
            s.used.store(true, std::memory_order_release);
            return i + 1;
        }
    }
    PORT_LOGE("CreateSema: all %d semaphores are in use", MAX_SEMAS);
    return -1;
}

// Deleting a semaphore releases any thread still waiting on it (as the EE kernel does; their WaitSema fails).
int DeleteSema(int semaId)
{
    Semaphore* s = sema(semaId);
    if (!s) {
        return KE_UNKNOWN_SEMID;
    }
    std::lock_guard<std::mutex> guard(g_semas_lock);
    {
        std::lock_guard<std::mutex> sguard(s->lock);
        s->used.store(false, std::memory_order_release);
    }
    s->cond.notify_all();
    return semaId;
}

int SignalSema(int semaId) { return signal(semaId); }
int iSignalSema(int semaId) { return signal(semaId); }

int WaitSema(int semaId)
{
    auto s = sema(semaId);
    if (!s) {
        return KE_UNKNOWN_SEMID;
    }
    std::unique_lock<std::mutex> guard(s->lock);
    port::wait_or_leave(s->cond, guard, [&] { return s->count > 0 || !s->used.load(std::memory_order_relaxed); });
    if (!s->used.load(std::memory_order_relaxed)) {
        return KE_UNKNOWN_SEMID; // deleted while waiting
    }
    s->count--;
    return semaId;
}

int PollSema(int semaId)
{
    auto s = sema(semaId);
    if (!s) {
        return KE_UNKNOWN_SEMID;
    }
    std::lock_guard<std::mutex> guard(s->lock);
    if (s->count == 0) {
        return KE_SEMA_ZERO;
    }
    s->count--;
    return semaId;
}

} // extern "C"

// ==== realcore threads (replaces realcore/system/ps2/threads.cpp) ==========================================

namespace {

// 'PS2T' in THREAD.reserved[0] marks a set-up thread, as on the PS2; reserved[1] is the port's thread id.
constexpr int THREAD_MAGIC = 0x50533254;

struct NativeThread {
    std::atomic<bool> done{false};
    int priority = 100;
};

std::mutex g_threads_lock;
std::map<int, std::shared_ptr<NativeThread>> g_threads;
int g_main_thread_id = 0;
int g_main_priority = 100;

std::shared_ptr<NativeThread> native_thread(const THREAD* thread)
{
    if (thread == nullptr || thread->reserved[0] != THREAD_MAGIC) {
        return nullptr;
    }
    std::lock_guard<std::mutex> guard(g_threads_lock);
    auto it = g_threads.find(thread->reserved[1]);
    return it == g_threads.end() ? nullptr : it->second;
}

int timer_hz()
{
    return TIMERhz > 0 ? TIMERhz : 60;
}

// Sleeps for a duration, a little at a time so that the player can leave meanwhile.
void sleep_or_leave(std::chrono::microseconds duration)
{
    const auto end = std::chrono::steady_clock::now() + duration;
    for (;;) {
        port::check_leaving();
        const auto now = std::chrono::steady_clock::now();
        if (now >= end) return;
        std::this_thread::sleep_until(std::min(end, now + std::chrono::milliseconds(20)));
    }
}

} // namespace

extern "C" {

// The PS2 main thread (the PSP build's s_PspMainThread): set up by THREAD_init.
THREAD s_Ps2MainThread = {{0, 0}};

void THREAD_init(void)
{
    g_main_thread_id = this_thread_id();
    s_Ps2MainThread.reserved[0] = THREAD_MAGIC;
    s_Ps2MainThread.reserved[1] = g_main_thread_id;
}

void THREAD_restore(void)
{
    memset(&s_Ps2MainThread, 0, sizeof(s_Ps2MainThread));
}

// Creates and starts a thread running entry(arg). The stack the caller provides isn't needed (the OS gives each
// thread its own) and the priority is only recorded: the PS2 kernel's strict priority scheduling isn't
// reproduced, so callers that relied on it must not share data with the game thread unguarded.
int THREAD_createparam(THREAD* thread, void (*entry)(void* arg), void* arg, void* stack, int stackSize, int priority)
{
    (void)stack;
    (void)stackSize;
    auto t = std::make_shared<NativeThread>();
    t->priority = (priority >= 97 && priority <= 103) ? priority : 100;
    int id = g_next_thread_id++;
    {
        std::lock_guard<std::mutex> guard(g_threads_lock);
        g_threads[id] = t;
    }
    thread->reserved[0] = THREAD_MAGIC;
    thread->reserved[1] = id;
    port::start_thread([t, id, entry, arg] {
        t_thread_id = id;
        entry(arg);
        t->done = true;
    }).detach();
    return 1;
}

int THREAD_create(THREAD* thread, void (*entry)(void* arg), void* stack, int stackSize, int priority)
{
    return THREAD_createparam(thread, entry, nullptr, stack, stackSize, priority);
}

// The PS2 kernel could terminate another thread outright; an OS thread can't be, so a thread destroyed from
// outside is left to finish by itself (the game's threads end on a flag before they are destroyed).
int THREAD_destroy(THREAD* thread)
{
    if (thread == nullptr || thread->reserved[0] != THREAD_MAGIC) {
        return 0;
    }
    auto t = native_thread(thread);
    if (t && !t->done && thread->reserved[1] != this_thread_id()) {
        PORT_LOGW("THREAD_destroy: thread %d still running; left to finish", thread->reserved[1]);
    }
    {
        std::lock_guard<std::mutex> guard(g_threads_lock);
        g_threads.erase(thread->reserved[1]);
    }
    memset(thread, 0, sizeof(*thread));
    return 1;
}

// Destroys the thread's record and, when it is the calling thread, ends it.
int THREAD_release(THREAD* thread)
{
    bool self = thread != nullptr && thread->reserved[0] == THREAD_MAGIC && thread->reserved[1] == this_thread_id();
    auto t = native_thread(thread);
    THREAD_destroy(thread);
    if (self) {
        if (t) {
            t->done = true;
        }
        port::leave_thread();
    }
    return 1;
}

void THREAD_exit(void)
{
    int id = this_thread_id();
    std::shared_ptr<NativeThread> t;
    {
        std::lock_guard<std::mutex> guard(g_threads_lock);
        auto it = g_threads.find(id);
        if (it != g_threads.end()) {
            t = it->second;
        }
    }
    if (t) {
        t->done = true;
    }
    port::leave_thread();
}

// Sleeps for a number of timer ticks (1/TIMERhz s each).
void THREAD_yieldticks(int ticks)
{
    if (ticks <= 0) {
        std::this_thread::yield();
        return;
    }
    sleep_or_leave(std::chrono::microseconds((long long)ticks * 1000000 / timer_hz()));
}

// Sleeps ms milliseconds; 0 just lets other threads run.
void THREAD_yield(int ms)
{
    if (ms <= 0) {
        std::this_thread::yield();
    } else {
        sleep_or_leave(std::chrono::milliseconds(ms));
    }
}

int THREAD_iscurrent(THREAD* thread)
{
    if (thread == (THREAD*)-1) {
        return 1;
    }
    if (thread == nullptr) {
        return this_thread_id() == g_main_thread_id;
    }
    return thread->reserved[0] == THREAD_MAGIC && thread->reserved[1] == this_thread_id();
}

int THREAD_getpriority(THREAD* thread)
{
    if (thread == nullptr) {
        return g_main_priority;
    }
    auto t = native_thread(thread);
    return t ? t->priority : 100;
}

int THREAD_setpriority(THREAD* thread, int priority)
{
    if (thread == nullptr) {
        g_main_priority = priority;
        return 1;
    }
    if (thread == (THREAD*)-1) {
        return 1;
    }
    auto t = native_thread(thread);
    if (t) {
        t->priority = priority;
    }
    return 1;
}

int THREAD_testexit(THREAD* thread)
{
    auto t = native_thread(thread);
    return t == nullptr || t->done;
}

int THREAD_waitexit(THREAD* thread, int ticks)
{
    auto t = native_thread(thread);
    if (t == nullptr) {
        return 1;
    }
    auto end = std::chrono::steady_clock::now() + std::chrono::microseconds((long long)ticks * 1000000 / timer_hz());
    while (!t->done) {
        if (ticks != 0 && std::chrono::steady_clock::now() >= end) {
            return 0;
        }
        sleep_or_leave(std::chrono::milliseconds(1));
    }
    return 1;
}

} // extern "C"

// ==== realcore timer (replaces realcore/system/ps2/inittmr.cpp) ============================================

extern "C" {

// inittmr.cpp's data, with the same meanings: the timer clients, the rate, the tick counts, the abort flag and
// handler, and the timer's state.
void (*tmrsub[8])(void) = {0};
int TIMERhz = 0;
volatile int ticks = 0;
volatile int libticks = 0;
int REALabortflag = 0;
void (*REALabortmessage)(const char* format, ...) = SYSTEM_abortmessage;
int hTimerId = 0;
unsigned short uSecTime = 0;
int bInTimerSubroutine = 0;

} // extern "C"

namespace {

// Never destroyed: the host may end the process with the thread still running, and Windows runs the library's
// static destructors then (a joinable std::thread's destructor aborts).
std::thread& g_timer_thread = *new std::thread;
std::atomic<bool> g_timer_stop{false};

} // namespace

extern "C" {

// One timer tick: what EE timer 1's interrupt did (tmrint), minus the timer registers.
int tmrint(int cause)
{
    (void)cause;
    ticks++;
    libticks++;
    for (int i = 0; i < 8; i++) {
        if (tmrsub[i] != 0) {
            bInTimerSubroutine = 1;
            tmrsub[i]();
            bInTimerSubroutine = 0;
        }
    }
    return 0;
}

// Starts the tick thread at hz ticks a second (0 means 100) and returns the rate it got, computed as the PS2 did
// from the bus clock divider so TIMERhz has the same value (60 for 60). The PS2 also measured the TV line rate the
// first time; natively the video mode is NTSC (TIMER_setvideomode(1)).
int TIMER_init(int hz)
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
    if (timerlinerate == 0) {
        TIMER_setvideomode(1);
    }
    hTimerId = 1;
    g_timer_stop = false;
    int rate = TIMERhz;
    g_timer_thread = port::start_thread([rate] {
        auto period = std::chrono::nanoseconds(1000000000LL / rate);
        auto next = std::chrono::steady_clock::now() + period;
        while (!g_timer_stop && !port::leaving()) {
            std::this_thread::sleep_until(next);
            next += period;
            if (port::host_holding()) {
                next = std::chrono::steady_clock::now() + period; // the in-game menu is open: the time waits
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

// ==== The IOP loader (replaces bx/ioploader.cpp) ===========================================================

// There is no IOP: modules (sound, pad, memory card, USB, network drivers) are all native parts of the port.
tIopLoader* gpIopLoader = 0; // set by tIopLoader's constructor (bx/dynamicmem_tail's gIopLoader)
void tIopLoader::init() {}

void tIopLoader::getModuleFolder(char* path)
{
    strcpy(path, "cdrom0:\\DATA\\MODULES\\");
}

void tIopLoader::getModulePath(char* path, const char* name)
{
    getModuleFolder(path);
    strcat(path, name);
}

int tIopLoader::loadModule(const char* name, int retry, int argLength, const char* args)
{
    (void)name;
    (void)retry;
    (void)argLength;
    (void)args;
    return 1; // a module id
}

void tIopLoader::unloadModule(int moduleId) { (void)moduleId; }
void tIopLoader::loadMsifRpc() {}
void tIopLoader::exitMsifRpc() {}
void tIopLoader::startPowerOffThread() {}

void ResetIopAndLoadModules(tIopLoader* loader) { (void)loader; }

// ==== The boot sequence (replaces bx/ps2main.cpp) ===========================================================

// The main thread's priority (EE kernel priorities don't apply).
void raiseMainThreadPriority() {}

// Starting another executable from the disc (the PS2's LoadExecPS2) isn't possible; the game only does it to
// leave (the demo disc's return to its menu, for one).
void loadExec(const char* file, int argc, char** argv)
{
    (void)argc;
    (void)argv;
    PORT_LOGE("loadExec(\"%s\"): another executable can't be started; stopping", file ? file : "");
    cAppMan::TheAppMan->loadexecpurge();
    exit(0);
}

namespace {

// The game heap: cMemMan manages one block, as on the PS2 (where it was all the memory after the program, about
// 26 MB). The port's structures are larger (64-bit pointers), so it gets more.
constexpr unsigned int GAME_HEAP_SIZE = 1200u << 20;

// systemInit without the IOP: the random seed from the clock, the main thread, the game heap, the timer, and the
// file system (with the game's own allocators), current directory "cd:".
void system_init()
{
    BXsrand((unsigned int)time(nullptr));
    THREAD_init();

    void* heap = port::arena_alloc(GAME_HEAP_SIZE, 64);
    if (heap == nullptr) {
        PORT_LOGE("could not allocate the %u MB game heap", GAME_HEAP_SIZE >> 20);
        exit(1);
    }
    cMemMan::initialize(heap, GAME_HEAP_SIZE);
    port::memory_watch_start();

    TIMER_setvideomode(1);
    TIMER_init(0x3C);

    // The PS2 passed size 0x24; natively the struct is larger (it holds two function pointers), and getopts/setopts
    // copy by the size field, so it must be the native size.
    FILESYSOPTS opts = {};
    opts.size = sizeof(opts);
    FILESYS_getopts(&opts);
    opts.malloc = (char* (*)(const char*, int, int))MEM_alloc;
    opts.free = MEM_free;
    opts.Unknown0C = 2;
    FILESYS_setopts(&opts);
    FILESYS_init(0x30, 0x1F4, 0x20);
    ASYNCFILE_init(0x10, 0);
    // The PS2 replaced the drive's read-check task with one that watches the disc tray; there is no tray.
    SYNCTASK_del((void*)CDVD_checkread);
    FILESYS_setcurrentpath("cd:");
}

} // namespace

int port::run_game(int argc, char** argv)
{
    system_init();
    // Settings > Games > Skip intro videos (SSX3AR_SKIP_INTROS, set by the module from the option): the front end
    // starts with no movies queued instead of the EA, THX and intro movies (bits 1, 2 and 4). Set both ways, as the
    // static outlives a launch while the module stays loaded.
    const char* skip = getenv("SSX3AR_SKIP_INTROS");
    cRealFE::mMovieList = skip && strcmp(skip, "1") == 0 ? 0 : 7;
    PORT_LOGI("system initialised; starting the game");
    return cAppMan::getAppMan()->run(port::create_execution_man(), argc, argv);
}
