#include "threads.h"

#include <atomic>
#include <setjmp.h>

#if defined(_WIN32)
#include <process.h>
#else
#include <pthread.h>
#endif

namespace port {

bool quit_requested(); // game/port_game.h (host/module.cpp)

namespace {

std::atomic<int> g_running{0}; // threads started and not ended, less the game thread
std::atomic<bool> g_stopped{false};
jmp_buf g_game_exit;
std::thread::id g_game_thread;
thread_local bool t_ended = false; // counted out of g_running; it may still be cleaning up after itself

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
    t_ended = true;
    g_running--;
}

void leave_thread()
{
    if (std::this_thread::get_id() == g_game_thread) {
        longjmp(g_game_exit, 1);
    }
    if (!t_ended) {
        t_ended = true;
        g_running--;
    }
#if defined(_WIN32)
    // Not ExitThread: this also lets go of the thread's hold on the library, which would otherwise never unload.
    _endthreadex(0);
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
    while (g_running > 0) {
        if (std::chrono::steady_clock::now() >= end) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    g_stopped = true;
    return true;
}

} // namespace port
