// SSX3AR_POOLCHECK: checks of cMemBlockMan's small-block pools (bx/memblockman.cpp calls these when it is set).
//
// The pools keep their free list in each free block's first bytes. Natively that is where an object's vtable
// pointer is (the PS2's g++ put it at the end), so a write to a block after it was freed, or a block freed twice,
// shows up as a broken free list some time later. With the check on, every block's state and where it was last
// allocated and freed are recorded, a freed block's bytes past the link are poisoned, and the first misuse stops the
// game with the block and those call sites: a free of a block that is already free or isn't at a block boundary,
// and a free block whose link or poison changed (checked when the block comes up for reuse, and every 256 calls for
// all free blocks of the pool).
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../core/log.h"

#ifdef _WIN32
extern "C" __declspec(dllimport) unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long, unsigned long, void**,
                                                                                    unsigned long*);
#endif

namespace {

constexpr int kMaxBlocks = 3200;
constexpr int kPools = 8;
constexpr int kFrames = 4;
constexpr unsigned char kPoison = 0xDB;

struct Pool {
    const char* base = nullptr;
    size_t blockSize = 0;
    int count = 0;
    bool isFree[kMaxBlocks];
    void* allocBy[kMaxBlocks][kFrames];
    void* freeBy[kMaxBlocks][kFrames];
};

Pool g_pools[kPools];
unsigned g_calls = 0;

Pool* pool_for(const void* base, size_t blockSize, int count)
{
    for (Pool& p : g_pools) {
        if (p.base == base) return &p;
    }
    for (Pool& p : g_pools) {
        if (!p.base) {
            // A new pool starts with every block free (its constructor linked them all).
            p.base = (const char*)base;
            p.blockSize = blockSize;
            p.count = count < kMaxBlocks ? count : kMaxBlocks;
            for (int i = 0; i < p.count; i++) p.isFree[i] = true;
            memset(p.allocBy, 0, sizeof(p.allocBy));
            memset(p.freeBy, 0, sizeof(p.freeBy));
            return &p;
        }
    }
    return nullptr;
}

void trace(void** out)
{
    memset(out, 0, sizeof(void*) * kFrames);
#ifdef _WIN32
    RtlCaptureStackBackTrace(3, kFrames, out, nullptr);
#endif
}

[[noreturn]] void report(const Pool& p, int index, const char* what, size_t offset)
{
    const void* const* a = p.allocBy[index];
    const void* const* f = p.freeBy[index];
    PORT_LOGE("pool check: %zu-byte block %d at %p: %s (at +0x%zx); last allocated from %p %p %p %p, last freed from "
              "%p %p %p %p",
              p.blockSize, index, (const void*)(p.base + index * p.blockSize), what, offset, a[0], a[1], a[2], a[3], f[0],
              f[1], f[2], f[3]);
    void* now[kFrames];
    trace(now);
    PORT_LOGE("pool check: found from %p %p %p %p", now[0], now[1], now[2], now[3]);
    __builtin_trap();
}

// A free block's link must be null or another block of the pool, and its poison intact.
void check_free_block(const Pool& p, int index)
{
    const char* b = p.base + index * p.blockSize;
    const char* link = *(const char* const*)b;
    if (link && (link < p.base || link >= p.base + p.count * p.blockSize || (link - p.base) % p.blockSize)) {
        report(p, index, "free block's link overwritten", 0);
    }
    for (size_t i = sizeof(void*); i < p.blockSize; i++) {
        if ((unsigned char)b[i] != kPoison) {
            // A block never freed since the pool was made has no poison yet.
            bool everFreed = p.freeBy[index][0] != nullptr;
            if (everFreed) report(p, index, "free block written after its free", i);
            return;
        }
    }
}

void scan_all(const Pool& p)
{
    for (int i = 0; i < p.count; i++) {
        if (p.isFree[i]) check_free_block(p, i);
    }
}

} // namespace

namespace port {

bool pool_check_enabled()
{
    static const bool on = getenv("SSX3AR_POOLCHECK") != nullptr;
    return on;
}

// Before an allocation from the pool: the block that is about to be handed out.
void pool_before_alloc(const void* base, size_t blockSize, int count, const void* head)
{
    Pool* p = pool_for(base, blockSize, count);
    if (!p || !head) return;
    const char* h = (const char*)head;
    if (h < p->base || h >= p->base + p->count * p->blockSize || (h - p->base) % p->blockSize) {
        PORT_LOGE("pool check: %zu-byte pool's free list head %p is not one of its blocks", blockSize, head);
        __builtin_trap();
    }
    int index = (int)((h - p->base) / p->blockSize);
    if (!p->isFree[index]) report(*p, index, "free list holds a block in use", 0);
    check_free_block(*p, index);
    if ((++g_calls & 255) == 0) scan_all(*p);
}

// The free list's head must be a free block of the pool (or null).
void check_head(const Pool& p, const void* head, const char* when)
{
    if (!head) return;
    const char* h = (const char*)head;
    if (h < p.base || h >= p.base + p.count * p.blockSize || (h - p.base) % p.blockSize) {
        PORT_LOGE("pool check: %zu-byte pool's free list head %p is not one of its blocks (%s)", p.blockSize, head, when);
        __builtin_trap();
    }
    int index = (int)((h - p.base) / p.blockSize);
    if (!p.isFree[index]) report(p, index, when, 0);
}

void pool_after_alloc(const void* base, const void* block, const void* head)
{
    Pool* p = pool_for(base, 0, 0);
    if (!p) return;
    int index = (int)(((const char*)block - p->base) / p->blockSize);
    p->isFree[index] = false;
    trace(p->allocBy[index]);
    check_head(*p, head, "after an allocation the free list's next block is in use");
}

// Before a block goes back to the pool.
void pool_before_free(const void* base, size_t blockSize, int count, const void* block)
{
    Pool* p = pool_for(base, blockSize, count);
    if (!p) return;
    size_t off = (size_t)((const char*)block - p->base);
    int index = (int)(off / p->blockSize);
    if (off % p->blockSize) report(*p, index, "free of a pointer inside the block", off % p->blockSize);
    if (p->isFree[index]) report(*p, index, "freed twice", 0);
}

void pool_before_free_head(const void* base, const void* head)
{
    Pool* p = pool_for(base, 0, 0);
    if (p) check_head(*p, head, "before a free the free list's head is in use");
}

// After the pool wrote its link: poison the rest of the block.
void pool_after_free(const void* base, const void* block)
{
    Pool* p = pool_for(base, 0, 0);
    if (!p) return;
    int index = (int)(((const char*)block - p->base) / p->blockSize);
    p->isFree[index] = true;
    trace(p->freeBy[index]);
    memset((char*)block + sizeof(void*), kPoison, p->blockSize - sizeof(void*));
    if ((++g_calls & 255) == 0) scan_all(*p);
}

} // namespace port
