// The module's threads, and how they all stop when the player leaves the game (docs/adr/0005-decomp-integration.md).
//
// The PS2 game never ends, so nothing in it can be asked to return. Instead every thread, the game thread included,
// ends at the next place it waits once the host has asked to quit. All of the module's threads are started with
// start_thread and wait through wait_or_leave (or check leaving() in a loop that only sleeps), so that the library can
// be unloaded: its static data, the arena and the port's own heap (sys_alloc.h) go with it, and the next launch starts
// from nothing.
#pragma once

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>

namespace port {

// The player is leaving: threads must end. False again once they all have (the library's static destructors run then).
bool leaving();

// Ends the calling thread for good: the game thread returns to run_until_left's caller, any other exits. Nothing it
// held is released, so it must not hold a lock that a thread not waiting through wait_or_leave could want.
[[noreturn]] void leave_thread();

// If the player is leaving, ends the calling thread.
inline void check_leaving()
{
    if (leaving()) leave_thread();
}

// Runs the game on this thread (the game thread) until it returns or leaves. Returns its result, or 0 when it left.
int run_until_left(int (*game)(int argc, char** argv), int argc, char** argv);

// Ends the other threads, waiting up to timeout. False if one is still running: the library must stay loaded.
bool stop_threads(std::chrono::milliseconds timeout);

// All threads have stopped (after stop_threads).
bool threads_stopped();

void thread_started();
void thread_ended();

template <class F>
std::thread start_thread(F run)
{
    thread_started();
    return std::thread([run = std::move(run)]() mutable {
        run();
        thread_ended();
    });
}

// Waits on cond until pred holds, as cond.wait(guard, pred), and ends the thread if the player leaves meanwhile.
template <class Pred>
void wait_or_leave(std::condition_variable& cond, std::unique_lock<std::mutex>& guard, Pred pred)
{
    for (;;) {
        if (leaving()) {
            guard.unlock();
            leave_thread();
        }
        if (threads_stopped() || cond.wait_for(guard, std::chrono::milliseconds(20), pred)) return;
    }
}

} // namespace port
