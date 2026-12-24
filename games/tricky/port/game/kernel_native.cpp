// The port's EE kernel: the thread and semaphore calls of Sony's libkernel that Tricky's code makes, on the OS's
// threads. Semaphores and thread ids are SSX 3's port's (games/ssx3/port/game/system_native.cpp). Tricky's realcore
// thread unit (realcore/system/ps2/threads.cpp) stays as it is and calls these, where SSX 3's port replaced its
// newer THREAD_* layer instead.
//
// The EE kernel's strict priority scheduling isn't reproduced: a thread runs alongside the others whatever its
// priority. Interrupt handlers (AddIntcHandler2 and the DMA ones) are only recorded; the port's frame loop and timer
// drive what they did.
#include <stdio.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

#include "../core/log.h"
#include "../core/threads.h"

extern "C" {
// As the game's eekernel.h has them (that header is the game's, so not included here).
struct SemaParam {
    int currentCount;
    int maxCount;
    int initCount;
    int numWaitThreads;
    unsigned int attr;
    unsigned int option;
};
struct ThreadParam {
    int status;
    void (*entry)(void* arg);
    void* stack;
    int stackSize;
    void* gpReg;
    int initPriority;
    int currentPriority;
    unsigned int attr;
    unsigned int option;
    int waitType;
    int waitId;
    int wakeupCount;
};
}

// ==== Thread ids and semaphores (SSX 3's port) ===============================================================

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
// re-enter itself. Tricky's mutexes index a 256-entry table by semaphore id (gSemaOwners), so ids stay below 256.
constexpr int MAX_SEMAS = 255;

struct Semaphore {
    std::mutex lock;
    std::condition_variable cond;
    int count = 0;
    int max = 0;
    std::atomic<bool> used{false};
};

std::mutex g_semas_lock; // held only while a slot is claimed
Semaphore g_semas[MAX_SEMAS];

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
constexpr int KE_UNKNOWN_THID = -406;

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
    // The table's size is the game's (gSemaOwners): log it and fail as the kernel would.
    PORT_LOGE("CreateSema: all %d semaphores are in use", MAX_SEMAS);
    return -1;
}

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
        return KE_UNKNOWN_SEMID;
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

// ==== Threads ==================================================================================================

namespace {

// A kernel thread: made by CreateThread, run by StartThread. Ids are the port's own (this_thread_id), the same
// numbers GetThreadId gives the thread itself.
struct KThread {
    ThreadParam param{};
    std::mutex lock;
    std::condition_variable cond;
    int wakeups = 0; // WakeupThread calls not yet taken by SleepThread
    std::atomic<bool> started{false};
    std::atomic<bool> ended{false};
};

std::mutex g_threads_lock;
// By id. Grows as threads are made (AGENTS.md 8b); a slot is freed by DeleteThread.
std::unique_ptr<std::shared_ptr<KThread>[]> g_threads;
int g_thread_slots = 0;

std::shared_ptr<KThread> find_thread(int id)
{
    std::lock_guard<std::mutex> guard(g_threads_lock);
    if (id < 1 || id >= g_thread_slots) return nullptr;
    return g_threads[id];
}

void put_thread(int id, std::shared_ptr<KThread> t)
{
    std::lock_guard<std::mutex> guard(g_threads_lock);
    if (id >= g_thread_slots) {
        int slots = g_thread_slots ? g_thread_slots : 16;
        while (slots <= id) slots *= 2;
        auto grown = std::make_unique<std::shared_ptr<KThread>[]>(slots);
        for (int i = 0; i < g_thread_slots; i++) grown[i] = std::move(g_threads[i]);
        g_threads = std::move(grown);
        g_thread_slots = slots;
    }
    g_threads[id] = std::move(t);
}

// The record of the calling thread, made when a thread the kernel didn't start (the game thread) first asks.
std::shared_ptr<KThread> self_thread()
{
    int id = this_thread_id();
    auto t = find_thread(id);
    if (!t) {
        t = std::make_shared<KThread>();
        t->param.currentPriority = t->param.initPriority = 1;
        t->started = true;
        put_thread(id, t);
    }
    return t;
}

} // namespace

extern "C" {

// The thread's id is the one GetThreadId will give it: it is claimed now, and the thread takes it when it starts.
int CreateThread(ThreadParam* param)
{
    auto t = std::make_shared<KThread>();
    t->param = *param;
    t->param.currentPriority = param->initPriority;
    int id = g_next_thread_id++;
    put_thread(id, t);
    return id;
}

int StartThread(int threadId, void* arg)
{
    auto t = find_thread(threadId);
    if (!t || t->started.exchange(true)) return KE_UNKNOWN_THID;
    port::start_thread([t, threadId, arg] {
        t_thread_id = threadId;
        t->param.entry(arg);
        t->ended = true;
    }).detach();
    return threadId;
}

// Another thread can't be stopped from outside here; the game's threads end on a flag before they are deleted.
int TerminateThread(int threadId)
{
    return find_thread(threadId) ? threadId : KE_UNKNOWN_THID;
}

int DeleteThread(int threadId)
{
    if (!find_thread(threadId)) return KE_UNKNOWN_THID;
    put_thread(threadId, nullptr);
    return threadId;
}

// Ends the calling thread.
void ExitDeleteThread(void)
{
    int id = this_thread_id();
    if (auto t = find_thread(id)) t->ended = true;
    put_thread(id, nullptr);
    port::leave_thread();
}

int ChangeThreadPriority(int threadId, int priority)
{
    auto t = threadId == 0 ? self_thread() : find_thread(threadId);
    if (!t) return KE_UNKNOWN_THID;
    int old = t->param.currentPriority;
    t->param.currentPriority = priority;
    return old;
}

int RotateThreadReadyQueue(int priority)
{
    (void)priority;
    std::this_thread::yield();
    port::check_leaving();
    return 0;
}

int ReferThreadStatus(int threadId, ThreadParam* status)
{
    auto t = threadId == 0 || threadId == this_thread_id() ? self_thread() : find_thread(threadId);
    if (!t) return KE_UNKNOWN_THID;
    *status = t->param;
    status->status = t->ended ? 0x10 : 1; // dormant once ended, running otherwise
    return threadId;
}

// Sleeps until a WakeupThread, or takes one already made.
int SleepThread(void)
{
    auto t = self_thread();
    std::unique_lock<std::mutex> guard(t->lock);
    port::wait_or_leave(t->cond, guard, [&] { return t->wakeups > 0; });
    t->wakeups--;
    return this_thread_id();
}

int WakeupThread(int threadId)
{
    auto t = find_thread(threadId);
    if (!t) return KE_UNKNOWN_THID;
    std::lock_guard<std::mutex> guard(t->lock);
    t->wakeups++;
    t->cond.notify_one();
    return threadId;
}

int iWakeupThread(int threadId) { return WakeupThread(threadId); }

// ==== Interrupts and DMA: recorded only ==========================================================================

int AddIntcHandler2(int cause, int (*handler)(int, void*, void*), int next, void* arg)
{
    (void)cause;
    (void)handler;
    (void)next;
    (void)arg;
    return 1;
}
int AddIntcHandler(int cause, int (*handler)(int), int next)
{
    (void)cause;
    (void)handler;
    (void)next;
    return 1;
}
int RemoveIntcHandler(int cause, int id)
{
    (void)cause;
    return id;
}
int AddDmacHandler_00306500(int channel, int (*handler)(int, void*, void*), int next, void* arg)
{
    (void)channel;
    (void)handler;
    (void)next;
    (void)arg;
    return 1;
}
int RemoveDmacHandler(int channel, int id)
{
    (void)channel;
    return id;
}
int EnableIntc(int cause) { return cause; }
int DisableIntc(int cause) { return cause; }
int EnableDmac(int channel) { return channel; }
int DisableDmac(int channel) { return channel; }
int EIntr(void) { return 1; }
int DIntr(void) { return 1; }
void FlushCache(int mode) { (void)mode; }

// The linker's $gp value, which the game only stores in ThreadParam.gpReg.
int _gp = 0;

} // extern "C"
