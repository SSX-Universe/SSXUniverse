// A boundary-tag, first-fit allocator over the low-memory window, with a lock. From SSX3AR's port/core/arena.cpp;
// pages are committed by the host (SsxHostApi::commit_memory), so there are no OS calls here.
//
// The game does most of its allocation through its own heaps (carved from one big block at boot,
// as on the PS2), so this sees a modest number of mostly large requests: simple beats clever.
// Memory is committed in 4 MB steps from the bottom of the window.
#include "arena.h"

#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "log.h"
#include "ssx/host/host_api.h"

namespace port {
namespace {

// Every block starts with a header; free blocks also carry list links. Sizes include the header
// and are multiples of 16, so the low bit of `size` can mark a block in use.
struct Block {
    size_t prev_size; // size of the block below, 0 for the first block
    size_t size;      // this block's size | IN_USE
};
struct FreeBlock : Block {
    FreeBlock* next;
    FreeBlock* prev;
};

constexpr size_t IN_USE = 1;
constexpr size_t HEADER = 16;
constexpr size_t MIN_BLOCK = 48;
constexpr size_t COMMIT_STEP = size_t(4) << 20;

std::mutex g_lock;
char* g_base = nullptr;
char* g_end = nullptr;       // end of the reserved window
char* g_committed = nullptr; // end of committed pages
char* g_top = nullptr;       // end of the carved blocks (the "wilderness" starts here)
char* g_precommitted = nullptr; // the host committed up to here before the library was loaded
bool (*g_committer)(void* address, size_t size) = nullptr;
size_t g_top_prev = 0;       // size of the block just below g_top
FreeBlock* g_free = nullptr;
size_t g_in_use = 0;

inline size_t block_size(const Block* b) { return b->size & ~IN_USE; }
inline Block* next_block(Block* b) { return (Block*)((char*)b + block_size(b)); }
inline Block* prev_block(Block* b) { return (Block*)((char*)b - b->prev_size); }

void unlink(FreeBlock* f)
{
    if (f->prev) f->prev->next = f->next; else g_free = f->next;
    if (f->next) f->next->prev = f->prev;
}

void link(FreeBlock* f)
{
    f->prev = nullptr;
    f->next = g_free;
    if (g_free) g_free->prev = f;
    g_free = f;
}

bool commit_to(char* end)
{
    if (end <= g_committed) return true;
    if (end > g_end) return false;
    size_t want = (size_t)(end - g_committed);
    want = (want + COMMIT_STEP - 1) & ~(COMMIT_STEP - 1);
    if (g_committed + want > g_end) want = (size_t)(g_end - g_committed);
    // The host committed the window's start before loading the library (SSX_LOW_MEMORY); the rest is committed
    // through the host once run() has its table (arena_set_committer).
    bool committed = g_committed + want <= g_precommitted || (g_committer && g_committer(g_committed, want));
    if (!committed) {
        PORT_LOGE("arena: failed committing %zu bytes", want);
        return false;
    }
    g_committed += want;
    return true;
}

void set_size(Block* b, size_t size, bool used)
{
    b->size = size | (used ? IN_USE : 0);
    if ((char*)b + size < g_top) next_block(b)->prev_size = size;
    else g_top_prev = size;
}

Block* carve_from_top(size_t size)
{
    if (!commit_to(g_top + size)) return nullptr;
    Block* b = (Block*)g_top;
    b->prev_size = g_top_prev;
    g_top += size;
    set_size(b, size, true);
    return b;
}

// Sets the arena up (the caller holds g_lock). The library's static constructors allocate while the library is
// still being loaded, before the host can call run, so the first allocation sets the arena up from the window's
// header (ensure_init_locked).
void init_locked(void* base, size_t size)
{
    g_base = (char*)(((uintptr_t)base + 4095) & ~(uintptr_t)4095);
    g_end = (char*)base + size;
    g_committed = g_base;
    g_top = g_base;
    // prev_size of the first block lives in its own header; start it at 0.
    commit_to(g_base + COMMIT_STEP);
    g_top_prev = 0;
    PORT_LOGI("arena: %p-%p (%zu MB)", g_base, g_end, (size_t)(g_end - g_base) >> 20);
}

void ensure_init_locked()
{
    if (g_base) return;
    // The host wrote the window's header before loading the library (SsxLowMemoryHeader, host_api.h): the window
    // follows the library's slot, at a fixed place since the library is linked at a fixed base.
    char* window = (char*)(uintptr_t)(SSX_LOW_MODULE_BASE + SSX_LOW_MODULE_SLOT);
    const SsxLowMemoryHeader* header = (const SsxLowMemoryHeader*)window;
    if (header->magic == SSX_LOW_MAGIC && header->size > SSX_LOW_HEADER_SIZE) {
        g_precommitted = window + header->committed;
        init_locked(window + SSX_LOW_HEADER_SIZE, (size_t)(header->size - SSX_LOW_HEADER_SIZE));
    }
}

} // namespace

void arena_init(void* base, size_t size)
{
    std::lock_guard<std::mutex> lock(g_lock);
    if (g_base) return; // already set up from the window's header (the same window)
    init_locked(base, size);
}

void arena_set_committer(bool (*commit)(void* address, size_t size))
{
    std::lock_guard<std::mutex> lock(g_lock);
    g_committer = commit;
}

void* arena_alloc(size_t size, size_t align)
{
    if (align < 16) align = 16;
    std::lock_guard<std::mutex> lock(g_lock);
    ensure_init_locked();
    // Room for the header, and for moving the payload up to the alignment.
    size_t need = (size + HEADER + 15) & ~size_t(15);
    if (align > 16) need += align;
    if (need < MIN_BLOCK) need = MIN_BLOCK;

    Block* b = nullptr;
    for (FreeBlock* f = g_free; f; f = f->next) {
        if (block_size(f) >= need) {
            unlink(f);
            b = f;
            size_t have = block_size(b);
            if (have - need >= MIN_BLOCK) {
                set_size(b, need, true);
                Block* rest = next_block(b);
                rest->prev_size = need;
                set_size(rest, have - need, false);
                link((FreeBlock*)rest);
            } else {
                set_size(b, have, true);
            }
            break;
        }
    }
    if (!b) {
        b = carve_from_top(need);
        if (!b) {
            PORT_LOGE("arena: out of memory (%zu bytes)", size);
            return nullptr;
        }
    }
    g_in_use += block_size(b);
    char* payload = (char*)b + HEADER;
    if (align > 16) {
        // Shift the payload up; a marker word just below it points back at the block header.
        char* aligned = (char*)(((uintptr_t)payload + sizeof(size_t) * 2 + align - 1) & ~(uintptr_t)(align - 1));
        ((size_t*)aligned)[-1] = (size_t)(aligned - (char*)b) | 2; // bit 1 = shifted payload
        ((size_t*)aligned)[-2] = 0x5352415341525341ull;            // magic
        return aligned;
    }
    return payload;
}

static Block* header_of(const void* p)
{
    const size_t* w = (const size_t*)p;
    if ((w[-1] & 2) && w[-2] == 0x5352415341525341ull) {
        return (Block*)((char*)p - (w[-1] & ~size_t(3)));
    }
    return (Block*)((char*)p - HEADER);
}

void arena_free(void* p)
{
    if (!p) return;
    std::lock_guard<std::mutex> lock(g_lock);
    Block* b = header_of(p);
    size_t size = block_size(b);
    g_in_use -= size;
    // Coalesce with the free neighbours.
    if ((char*)b + size < g_top) {
        Block* n = next_block(b);
        if (!(n->size & IN_USE)) {
            unlink((FreeBlock*)n);
            size += block_size(n);
        }
    }
    if ((char*)b > g_base) {
        Block* pv = prev_block(b);
        if (!(pv->size & IN_USE)) {
            unlink((FreeBlock*)pv);
            size += block_size(pv);
            b = pv;
        }
    }
    if ((char*)b + size == g_top) {
        g_top = (char*)b; // give it back to the wilderness
        g_top_prev = b->prev_size;
        return;
    }
    set_size(b, size, false);
    link((FreeBlock*)b);
}

size_t arena_block_size(const void* p)
{
    Block* b = header_of(p);
    return block_size(b) - (size_t)((const char*)p - (const char*)b);
}

void* arena_calloc(size_t count, size_t size)
{
    size_t total = count * size;
    void* p = arena_alloc(total);
    if (p) memset(p, 0, total);
    return p;
}

void* arena_realloc(void* p, size_t size)
{
    if (!p) return arena_alloc(size);
    size_t old = arena_block_size(p);
    if (size <= old) return p;
    void* n = arena_alloc(size);
    if (n) {
        memcpy(n, p, old);
        arena_free(p);
    }
    return n;
}

bool arena_contains(const void* p)
{
    return (const char*)p >= g_base && (const char*)p < g_end;
}

size_t arena_bytes_in_use()
{
    return g_in_use;
}

} // namespace port

// The whole game library allocates from the arena: C++ new/delete here, and the game units'
// malloc family through the macros in compat.h.
extern "C" {
void* ps2_malloc(size_t n) { return port::arena_alloc(n); }
void* ps2_calloc(size_t c, size_t n) { return port::arena_calloc(c, n); }
void* ps2_realloc(void* p, size_t n) { return port::arena_realloc(p, n); }
void ps2_free(void* p) { port::arena_free(p); }
void* ps2_memalign(size_t align, size_t n) { return port::arena_alloc(n, align); }
}

#ifndef SSX3AR_WITH_GAME
// With the game linked in, port/game/memory.cpp defines these (sharing with the game's own heap).
void* operator new(size_t n) { return port::arena_alloc(n); }
void* operator new[](size_t n) { return port::arena_alloc(n); }
void operator delete(void* p) noexcept { port::arena_free(p); }
void operator delete[](void* p) noexcept { port::arena_free(p); }
void operator delete(void* p, size_t) noexcept { port::arena_free(p); }
void operator delete[](void* p, size_t) noexcept { port::arena_free(p); }
#endif
