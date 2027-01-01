#include "threads.h"

#include <atomic>
#include <setjmp.h>

#if defined(_WIN32)
#include <process.h>
#else
#include <pthread.h>
#if defined(__GLIBC__)
#include <sys/syscall.h>
#include <unistd.h>

#include <mutex>

#include "sys_alloc.h"
#endif
#endif

namespace port {

bool quit_requested(); // game/port_game.h (host/module.cpp)

namespace {

std::atomic<int> g_running{0}; // threads started and not ended, less the game thread
std::atomic<bool> g_stopped{false};
jmp_buf g_game_exit;
std::thread::id g_game_thread;
thread_local bool t_ended = false; // counted out of g_running; it may still be cleaning up after itself

#if defined(__GLIBC__)
// The threads counted out of g_running. They still run the library's code for a moment, and unlike on Windows nothing
// keeps it loaded for them.
std::mutex g_ended_lock;
sys_vector<pid_t> g_ended;
#endif

void count_out()
{
#if defined(__GLIBC__)
    {
        const std::lock_guard<std::mutex> guard(g_ended_lock);
        g_ended.push_back(static_cast<pid_t>(syscall(SYS_gettid)));
    }
#endif
    t_ended = true;
    g_running--;
}

// Whether every thread is gone from the process that has been counted out.
bool ended_are_gone()
{
#if defined(__GLIBC__)
    const std::lock_guard<std::mutex> guard(g_ended_lock);
    while (!g_ended.empty()) {
        if (syscall(SYS_tgkill, getpid(), g_ended.back(), 0) == 0) {
            return false;
        }
        g_ended.pop_back();
    }
#endif
    return true;
}

} // namespace

bool leaving()
{
    return !g_stopped.load(std::memory_order_relaxed) && quit_requested();
}

bool threads_stopped()
{
    return g_stopped.load(std::memory_order_relaxed);
}

void thread_started() { g_running++; }
void thread_ended()
{
    if (leaving()) {
        leave_thread(); // at once: what the thread would still clean up is in the game's heap, which is going
    }
    count_out();
}

void leave_thread()
{
    if (std::this_thread::get_id() == g_game_thread) {
        longjmp(g_game_exit, 1);
    }
    if (!t_ended) {
        count_out();
    }
#if defined(_WIN32)
    // Not ExitThread: this also lets go of the thread's hold on the library, which would otherwise never unload.
    _endthreadex(0);
#elif defined(__GLIBC__)
    // Not pthread_exit: glibc's unwinds the thread first, and what std::thread then frees is in the game's heap, whose
    // lock would have the thread leave a second time. A join still returns; a
    // detached thread's stack is never given back.
    syscall(SYS_exit, 0);
#else
    pthread_exit(nullptr);
#endif
    for (;;) {
    }
}

int run_until_left(int (*game)(int argc, char** argv), int argc, char** argv)
{
    g_game_thread = std::this_thread::get_id();
    if (setjmp(g_game_exit) == 0) {
        return game(argc, argv);
    }
    return 0;
}

bool stop_threads(std::chrono::milliseconds timeout)
{
    const auto end = std::chrono::steady_clock::now() + timeout;
    while (g_running > 0 || !ended_are_gone()) {
        if (std::chrono::steady_clock::now() >= end) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    g_stopped = true;
    return true;
}

} // namespace port
