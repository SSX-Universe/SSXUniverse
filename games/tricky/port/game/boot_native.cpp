// The port's boot: the native counterpart of bx/ps2main.cpp (left out of the build). bxInit there rebooted the IOP,
// loaded its modules and read the drive's clock before setting up the heap, the timer and the file system; here only
// the last three are left. cPS2ExecutionMan's timer interrupt and halt semaphore become a thread and a semaphore, as
// in SSX 3's port (games/ssx3/port/game/execman.cpp and system_native.cpp).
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
#include "bx/ps2main.h"
#include "cdvd_internal.h"
#include "filesys_internal.h"
#include "realmem.h"
#include "realthread.h"
#include "realtimer.h"

#include "port_game.h"
#include "../core/arena.h"
#include "../core/log.h"
#include "../core/threads.h"

namespace {

// A counting semaphore (std::counting_semaphore is C++20; the game code builds as C++17). SSX 3's port's.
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

// cPS2ExecutionMan natively: the vblank interrupt is a thread at 60 a second that runs cAppMan's vblank function, and
// wait() sleeps the main thread until wakeup().
class cNativeExecutionMan : public cExecutionMan {
public:
    void init() override
    {
        mQuit = false;
        mTimerThread = port::start_thread([this] { timerThread(); });
    }

    void purge() override
    {
        mQuit = true;
        if (mTimerThread.joinable()) mTimerThread.join();
    }

    void wait() override
    {
        mWaiting = true;
        mWakeupSema.wait();
        mWaiting = false;
        mWakeupSema.drain();
    }

    void wakeup() override
    {
        if (mWaiting) mWakeupSema.signal();
    }

private:
    void timerThread()
    {
        using clock = std::chrono::steady_clock;
        auto next = clock::now();
        while (!mQuit) {
            const int speed = port_uncapped() ? 1 : port::test_speed(); // an Unlimited race is there to be timed
            // 60 a second, or a race's own rate (ps2/tick.h).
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
            if (!port::host_holding()) cAppMan::TheAppMan->OnVBlankEnd();
        }
    }

    std::atomic<bool> mQuit{false};
    std::atomic<bool> mWaiting{false};
    std::thread mTimerThread;
    Semaphore mWakeupSema;
};

// The game heap. On the PS2 it was all the memory after the program (about 26 MB); the port's structures are larger
// (64-bit pointers), so it gets more, as SSX 3's does.
constexpr unsigned int kGameHeapSize = 512u << 20;

char* g_game_heap = nullptr;

} // namespace

bool port::in_game_heap(const void* block)
{
    return g_game_heap != nullptr && (const char*)block >= g_game_heap && (const char*)block < g_game_heap + kGameHeapSize;
}

// bxInit without the IOP: the random seed from the clock, the main thread, the game heap, the timer and the file system,
// current directory "cd:".
void bxInit()
{
    BXsrand((unsigned int)time(nullptr));
    THREAD_init(0);
    void* heap = port::arena_alloc(kGameHeapSize, 64);
    if (heap == nullptr) {
        PORT_LOGE("could not allocate the %u MB game heap", kGameHeapSize >> 20);
        exit(1);
    }
    g_game_heap = (char*)heap;
    MEM_initadr(heap, (int)kGameHeapSize);
    REAL__inittimer(0x3C);
    cdoptions.MediaMode = 2;
    FILESYS_init(0x30, 0x1F4, 0x20);
    ASYNCFILE_init(0x10, 0);
    FILESYS_setcurrentpath("cd:");
}

cExecutionMan* bxInitExecution()
{
    bxInit();
    return new ("PS2ExecutionMan", 0) cNativeExecutionMan;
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

int main(int argc, char** argv);

int port::run_game(int argc, char** argv)
{
    PORT_LOGI("starting the game");
    return main(argc, argv);
}
