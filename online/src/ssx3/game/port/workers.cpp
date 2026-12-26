// Copied from games/ssx3/port/core/workers.cpp: changed only to run in SSX Online (// ONLINE:).
#include "port/workers.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace ssx::online::ssx3::game::port {
namespace {

struct Pool {
    std::mutex lock;
    std::condition_variable start, done;
    void (*run)(void*, int) = nullptr;
    void* context = nullptr;
    std::atomic<int> next{0};
    int count = 0;
    bool open = false;     // the loop may be joined
    int working = 0;       // the workers that joined it
    unsigned int loop = 0; // counts the loops, so that a worker joins each once
    int workers = 0;

    Pool()
    {
        // The launcher, the sound and the game's own threads need room too.
        const int cores = (int)std::thread::hardware_concurrency();
        workers = cores >= 8 ? 3 : cores >= 4 ? 1 : 0;
        for (int i = 0; i < workers; i++) {
            std::thread([this] { work(); }).detach(); // ONLINE: they wait for as long as the program runs
        }
    }

    void take()
    {
        for (int i = next.fetch_add(1); i < count; i = next.fetch_add(1)) {
            run(context, i);
        }
    }

    void work()
    {
        unsigned int seen = 0;
        std::unique_lock<std::mutex> guard(lock);
        for (;;) {
            start.wait(guard, [&] { return loop != seen; });
            seen = loop;
            if (!open) continue; // woke too late: the others did it all
            working++;
            guard.unlock();
            take();
            guard.lock();
            if (--working == 0) done.notify_one();
        }
    }
};

} // namespace

void run_parallel(int count, void (*run)(void* context, int index), void* context)
{
    static Pool& pool = *new Pool();
    if (count <= 1 || pool.workers == 0) {
        for (int i = 0; i < count; i++) run(context, i);
        return;
    }
    {
        std::lock_guard<std::mutex> guard(pool.lock);
        pool.run = run;
        pool.context = context;
        pool.count = count;
        pool.next = 0;
        pool.open = true;
        pool.loop++;
    }
    pool.start.notify_all();
    pool.take();
    // Only the workers that joined are waited for, so one that is slow to wake never holds the frame up.
    std::unique_lock<std::mutex> guard(pool.lock);
    pool.open = false;
    pool.done.wait(guard, [&] { return pool.working == 0; });
}

} // namespace ssx::online::ssx3::game::port
