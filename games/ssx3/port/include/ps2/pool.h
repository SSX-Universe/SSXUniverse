// A pool that sizes itself: where the PS2 had a fixed array (and went without once it was full), this grows by a
// block when it runs out and gives the last block back once it has gone unused for a while. Elements never move, so
// pointers and indices to ones in use stay good.
#ifndef PS2_POOL_H
#define PS2_POOL_H

#include "bx/memman.h" // the game's operator new (<atomic> would bring in the standard one, which clashes)

namespace port {
void log(int level, const char* format, ...); // core/log.h
}

// The caller serialises grow and trim; other threads may index the pool meanwhile, up to a size() they have read.
template <class T, int BLOCK>
class PortPool {
public:
    explicit PortPool(const char* name = "PortPool") : mName(name), mBlocks(0), mIdle(0) { grow(); }
    ~PortPool()
    {
        for (int i = mBlocks - 1; i >= 0; i--) {
            delete[] mBlock[i];
        }
    }

    T& operator[](int i) { return mBlock[i / BLOCK][i % BLOCK]; }
    int size() const { return __atomic_load_n(&mBlocks, __ATOMIC_ACQUIRE) * BLOCK; }

    // Adds a block; false at the far-off limit of the block table.
    bool grow()
    {
        int n = mBlocks;
        if (n == kMaxBlocks) {
            return false;
        }
        mBlock[n] = new (mName, 0, 0) T[BLOCK]();
        mIdle = 0;
        __atomic_store_n(&mBlocks, n + 1, __ATOMIC_RELEASE);
        if (n > 0) {
            port::log(0, "pool %s: grew to %d", mName, size());
        }
        return true;
    }

    // Called once per update: gives the last block back when inUse was false for all of it for kIdleUpdates updates.
    template <class InUse>
    void trim(InUse inUse)
    {
        int n = mBlocks;
        if (n == 1) {
            return;
        }
        for (int i = 0; i < BLOCK; i++) {
            if (inUse(mBlock[n - 1][i])) {
                mIdle = 0;
                return;
            }
        }
        if (++mIdle >= kIdleUpdates) {
            mIdle = 0;
            __atomic_store_n(&mBlocks, n - 1, __ATOMIC_RELEASE);
            delete[] mBlock[n - 1];
            port::log(0, "pool %s: back to %d", mName, size());
        }
    }

private:
    enum { kMaxBlocks = 1024, kIdleUpdates = 600 };
    PortPool(const PortPool&);
    PortPool& operator=(const PortPool&);

    const char* mName;
    T* mBlock[kMaxBlocks];
    int mBlocks;
    int mIdle;
};

#endif
