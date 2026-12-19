// The port's execution manager: the native counterpart of cPS2ExecutionMan (game/src/bx/ps2main.cpp, left out
// of the build). It implements the game's own cExecutionMan interface, so cAppMan drives it unchanged.
//
// On the PS2 a vblank-rate timer interrupt signalled a timer thread that ran cAppMan's timer function, and a
// load thread ran a module's load() in the background. Here both are std::threads: the timer thread sleeps to
// a steady clock at the game's update rate, the load thread waits for work on a condition variable. There is no VU0 state to save
// around pauses (the VU0 code is C++ now) and no interrupt handler.
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stdlib.h>
#include <thread>

#include "bx/appman.h"
#include "bx/appmodule.h"
#include "filesys_native.h"
#include "port_game.h"
#include "../core/threads.h"

namespace {

// A counting semaphore (std::counting_semaphore is C++20; the game code builds as C++17).
class Semaphore {
public:
    void signal()
    {
        std::lock_guard<std::mutex> lock(mMutex);
        mCount++;
        mCond.notify_one();
    }
    void wait()
    {
        std::unique_lock<std::mutex> lock(mMutex);
        port::wait_or_leave(mCond, lock, [this] { return mCount > 0; });
        mCount--;
    }
    // As wait, but gives up after a while: returns whether it got one.
    bool wait_for(std::chrono::milliseconds time)
    {
        std::unique_lock<std::mutex> lock(mMutex);
        if (!mCond.wait_for(lock, time, [this] { return mCount > 0; })) return false;
        mCount--;
        return true;
    }
    // Takes every pending signal without waiting.
    void drain()
    {
        std::lock_guard<std::mutex> lock(mMutex);
        mCount = 0;
    }

private:
    std::mutex mMutex;
    std::condition_variable mCond;
    int mCount = 0;
};

class cNativeExecutionMan : public cExecutionMan {
public:
    void init(int hz) override
    {
        mHz = hz > 0 ? hz : 60;
        mQuit = false;
        mMainThread = std::this_thread::get_id();
        mLoadThread = port::start_thread([this] { loadThread(); });
        mTimerThread = port::start_thread([this] { timerThread(); });
    }

    void purge() override
    {
        mQuit = true;
        mLoadSema.signal();
        if (mTimerThread.joinable()) mTimerThread.join();
        if (mLoadThread.joinable()) mLoadThread.join();
    }

    // Sleeps the main thread until wakeup() (the timer thread's tick, or a finished load). While files are being
    // read it keeps the file queue moving meanwhile: that otherwise happens once per pass of the main loop, which
    // made loading slower the lower the update rate.
    void wait() override
    {
        mWaiting = true;
        prepause();
        while (port::filesys::busy()) {
            if (mWakeupSema.wait_for(std::chrono::milliseconds(port::filesys::pump_idle() ? 0 : 1))) {
                mWakeupSema.signal();
                break;
            }
            port::check_leaving();
        }
        mWakeupSema.wait();
        mWaiting = false;
        mWakeupSema.drain();
        postpause();
    }

    void wakeup() override
    {
        if (mWaiting) mWakeupSema.signal();
    }

    unsigned int getCurrentThreadId() override
    {
        return (unsigned int)std::hash<std::thread::id>{}(std::this_thread::get_id());
    }

    void setTimerHz(int hz) override
    {
        // The PS2 version ignored this (its timer was tied to the video mode); here races may update faster.
        if (hz > 0) mHz = hz;
    }

    int getTimerHz() override { return mHz; }

    void load(cAppModule* module) override
    {
        mLoadModule = module;
        mLoadSema.signal();
    }

    bool isLoadDone() override { return mLoadModule == nullptr; }

    void halt() override
    {
        mHalting = true;
        if (std::this_thread::get_id() == mMainThread) {
            checkHalt(false);
        } else {
            wakeup();
            mHaltSema.wait();
        }
    }

    // Called on the main thread once the halt callback has run: releases the thread waiting in halt(), then
    // parks this one for good, as the PS2 version did (the app is ending).
    void signalHalt() override
    {
        mHaltSema.signal();
        for (;;) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            port::check_leaving();
        }
    }

private:
    void timerThread()
    {
        using clock = std::chrono::steady_clock;
        // Test runs (the launcher's --game-option=test_speed=<n>): the same updates, n times as many a second.
        const char* text = getenv("SSX3AR_TEST_SPEED");
        const int speed = text && atoi(text) > 1 ? atoi(text) : 1;
        auto next = clock::now() + std::chrono::nanoseconds(1000000000LL / mHz / speed);
        while (!mQuit) {
            const auto period = std::chrono::nanoseconds(1000000000LL / mHz / speed);
            std::this_thread::sleep_until(next);
            if (port::leaving()) break;
            next += period;
            if (clock::now() > next + period * 4) {
                next = clock::now() + period; // fell far behind (debugger, suspend): don't burst
            }
            if (!mHalting) {
                timerFunction();
            }
        }
    }

    void loadThread()
    {
        for (;;) {
            mLoadSema.wait();
            if (mQuit) break;
            cAppModule* module = mLoadModule;
            if (module) module->load();
            mLoadModule = nullptr;
        }
    }

    std::atomic<int> mHz{60};
    std::atomic<bool> mQuit{false};
    std::atomic<bool> mWaiting{false};
    std::atomic<bool> mHalting{false};
    std::atomic<cAppModule*> mLoadModule{nullptr};
    std::thread::id mMainThread;
    std::thread mTimerThread;
    std::thread mLoadThread;
    Semaphore mWakeupSema;
    Semaphore mLoadSema;
    Semaphore mHaltSema;
};

} // namespace

namespace port {

cExecutionMan* create_execution_man()
{
    return new cNativeExecutionMan;
}

} // namespace port
