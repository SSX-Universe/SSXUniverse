// A boundary-tag allocator with free lists by size (as in TLSF: Masmano et al., 2004), over address space the host reserved (SsxHostApi::reserve_memory, anywhere),
// with a lock. From SSX3AR's port/core/arena.cpp; pages are committed by the host (commit_memory), so there are no
// OS calls here. The game's 32-bit references to its memory are offsets into this space (ps2/ptr32.h).
//
// The library's static constructors allocate while it is being loaded, before run has the host's table: those
// blocks come from malloc, behind a small header that lets arena_free and arena_block_size tell them apart.
//
// Everything the game allocates comes from here, down to the smallest object of a race: finding a block takes the same
// short time however many there are.
// Memory is committed in 4 MB steps from the bottom of the window.
#include "arena.h"
#include "sys_alloc.h"

#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "log.h"
#include "ps2/ptr32.h"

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
bool (*g_committer)(void* address, size_t size) = nullptr;
size_t g_top_prev = 0;       // size of the block just below g_top
// The free blocks in classes: by the power of two of their size, each split in 16 by the next four bits. A bit for each
// class that has any.
constexpr int kSplitBits = 4;
constexpr int kSplits = 1 << kSplitBits;
constexpr int kPowers = 40;
FreeBlock* g_free[kPowers][kSplits] = {};
uint64_t g_powers = 0;
uint32_t g_splits[kPowers] = {};
size_t g_in_use = 0;

inline size_t block_size(const Block* b) { return b->size & ~IN_USE; }
inline Block* next_block(Block* b) { return (Block*)((char*)b + block_size(b)); }
inline Block* prev_block(Block* b) { return (Block*)((char*)b - b->prev_size); }

void class_of(size_t size, int* power, int* split)
{
    *power = 63 - __builtin_clzll(size);
    *split = (int)(size >> (*power - kSplitBits)) & (kSplits - 1);
}

void unlink(FreeBlock* f)
{
    if (f->next) f->next->prev = f->prev;
    if (f->prev) {
        f->prev->next = f->next;
        return;
    }
    int power, split;
    class_of(block_size(f), &power, &split);
    g_free[power][split] = f->next;
    if (!f->next) {
        g_splits[power] &= ~(1u << split);
        if (!g_splits[power]) g_powers &= ~(uint64_t(1) << power);
    }
}

void link(FreeBlock* f)
{
    int power, split;
    class_of(block_size(f), &power, &split);
    f->prev = nullptr;
    f->next = g_free[power][split];
    if (f->next) f->next->prev = f;
    g_free[power][split] = f;
    g_splits[power] |= 1u << split;
    g_powers |= uint64_t(1) << power;
}

// A free block of at least this size, out of the list, or none: the first of the smallest class whose blocks are all
// large enough.
FreeBlock* take_free(size_t size)
{
    int power, split;
    class_of(size + (size_t(1) << (63 - __builtin_clzll(size) - kSplitBits)) - 1, &power, &split);
    uint32_t splits = g_splits[power] & (~0u << split);
    if (!splits) {
        const uint64_t powers = g_powers & (~uint64_t(0) << (power + 1));
        if (!powers) return nullptr;
        power = __builtin_ctzll(powers);
        splits = g_splits[power];
    }
    FreeBlock* f = g_free[power][__builtin_ctz(splits)];
    unlink(f);
    return f;
}

bool commit_to(char* end)
{
    if (end <= g_committed) return true;
    if (end > g_end) return false;
    size_t want = (size_t)(end - g_committed);
    want = (want + COMMIT_STEP - 1) & ~(COMMIT_STEP - 1);
    if (g_committed + want > g_end) want = (size_t)(g_end - g_committed);
    bool committed = g_committer && g_committer(g_committed, want);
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

// Sets the arena up (the caller holds g_lock).
void init_locked(void* base, size_t size)
{
    g_base = (char*)(((uintptr_t)base + 0xFFFF) & ~(uintptr_t)0xFFFF);
    g_end = (char*)base + size;
    g_committed = g_base;
    g_top = g_base;
    commit_to(g_base + COMMIT_STEP);
    g_top_prev = 0;
    ps2::set_ref_arena(g_base);
    PORT_LOGI("arena: %p-%p (%zu MB)", g_base, g_end, (size_t)(g_end - g_base) >> 20);
}

// Blocks from before the arena exists: malloc'd, with this just below the payload.
struct EarlyHeader {
    uint64_t magic;
    void* original;
    size_t size;
    size_t pad;
};
constexpr uint64_t EARLY_MAGIC = 0x594C524145535241ull;

void* early_alloc(size_t size, size_t align)
{
    char* raw = (char*)sys_malloc(size + align + sizeof(EarlyHeader));
    if (!raw) return nullptr;
    char* payload = (char*)(((uintptr_t)raw + sizeof(EarlyHeader) + align - 1) & ~(uintptr_t)(align - 1));
    EarlyHeader* h = (EarlyHeader*)payload - 1;
    h->magic = EARLY_MAGIC;
    h->original = raw;
    h->size = size;
    return payload;
}

const EarlyHeader* early_header(const void* p)
{
    const EarlyHeader* h = (const EarlyHeader*)p - 1;
    return h->magic == EARLY_MAGIC ? h : nullptr;
}

} // namespace

void arena_init(void* base, size_t size)
{
    std::lock_guard<std::mutex> lock(g_lock);
    if (g_base) return;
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
    if (!g_base) return early_alloc(size, align);
    // Room for the header, and for moving the payload up to the alignment.
    size_t need = (size + HEADER + 15) & ~size_t(15);
    if (align > 16) need += align;
    if (need < MIN_BLOCK) need = MIN_BLOCK;

    Block* b = take_free(need);
    if (b) {
        const size_t have = block_size(b);
        if (have - need >= MIN_BLOCK) {
            set_size(b, need, true);
            Block* rest = next_block(b);
            rest->prev_size = need;
            set_size(rest, have - need, false);
            link((FreeBlock*)rest);
        } else {
            set_size(b, have, true);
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
    if (!arena_contains(p)) {
        if (const EarlyHeader* h = early_header(p)) {
            sys_free(h->original);
        } else {
            PORT_LOGE("arena: freeing %p, which is not an arena block", p);
        }
        return;
    }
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
    if (!arena_contains(p)) {
        const EarlyHeader* h = early_header(p);
        return h ? h->size : 0;
    }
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

#ifndef SSX1_WITH_GAME
// With the game linked in, port/game/memory_native.cpp defines these (sharing with the game's own heap).
void* operator new(size_t n) { return port::arena_alloc(n); }
void* operator new[](size_t n) { return port::arena_alloc(n); }
void operator delete(void* p) noexcept { port::arena_free(p); }
void operator delete[](void* p) noexcept { port::arena_free(p); }
void operator delete(void* p, size_t) noexcept { port::arena_free(p); }
void operator delete[](void* p, size_t) noexcept { port::arena_free(p); }
#endif
