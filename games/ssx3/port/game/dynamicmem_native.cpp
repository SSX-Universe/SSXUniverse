// The game's dynamic heap (replaces bx/dynamicmem.cpp).
//
// Retail's cDynamicMemMan is Doug Lea's malloc 2.7 compiled for the EE: chunk headers are two 32-bit words,
// free chunks carry 4-byte fd/bk links, the minimum chunk is 16 bytes, and the allocator state (malloc_state, 0x378
// bytes on the PS2) sits in the first 0x380 bytes of the heap. With 64-bit pointers none of that holds: the state
// alone is about 0x6A0 bytes, and a free 16-byte chunk's bk link would overwrite the next chunk's header. So the heap
// is replaced here with a native allocator over the same memory, behind the same class and the six calls
// bx/memman.cpp makes (init, allocAlign, allocAlignHdr, free, dlmalloc_usable_size, dlmallinfo).
//
// It is a boundary-tag, first-fit allocator with coalescing: the game's small allocations (up to 0x200 bytes) come
// from cMemBlockMan's pools, so this heap sees comparatively few, larger blocks. Every block starts with an 80-byte
// header; the word just below each returned pointer holds that pointer's distance from its block's start, so
// aligned and header-offset allocations free and report their size the same way as plain ones. A used block's
// header also records the size asked for and where the allocation came from; with SSX3AR_HEAPCHECK set in the
// environment every call checks the whole heap and stops at the first damaged block, naming the block below it
// (the one that was overrun). With SSX3AR_HEAPCHECK=2 freed blocks are also kept out of use with their payloads
// poisoned, and a write to one is reported with where it was allocated and freed.
#include <stddef.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "../core/log.h"
#include "bx/dynamicmem.h"

#ifdef _WIN32
extern "C" __declspec(dllimport) unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long, unsigned long, void**,
                                                                                    unsigned long*);
#endif

namespace {

constexpr size_t HEADER = 80;       // block header; payloads start at least this far into a block
constexpr int TRACE = 3;            // return addresses recorded per used block
constexpr size_t MIN_FREE = 64;     // the smallest block worth keeping as a free block
constexpr size_t IN_USE = 1;
constexpr size_t QUARANTINED = 2; // SSX3AR_HEAPCHECK=2: a freed block kept out of use, its payload poisoned
constexpr unsigned char POISON = 0xDD;

struct Block {
    size_t prev_size; // size of the block below (0 for the first)
    size_t size;      // this block's size, a multiple of 16, | IN_USE
    Block* next;      // free list links, while free
    Block* prev;
    size_t asked;     // while used: the size asked for
    void* trace[TRACE]; // while used: where it was allocated from
};
static_assert(sizeof(Block) <= HEADER - sizeof(size_t), "the header ends with the back-offset word");

struct State {
    char* base = nullptr; // first block
    char* end = nullptr;
    Block* free_list = nullptr;
    size_t in_use = 0;    // bytes in used blocks, headers included
};

State g;
int g_check = -1; // SSX3AR_HEAPCHECK, read on first use
// SSX3AR_HEAPCHECK=2: freed blocks held back, oldest first (a fixed ring: allocating here would re-enter the heap).
constexpr size_t QRING = 1u << 20;
Block* g_quarantine[QRING];
size_t g_qhead = 0, g_qcount = 0;
size_t g_quarantine_bytes = 0;
void free_block(Block* b);

inline size_t bsize(const Block* b) { return b->size & ~(IN_USE | QUARANTINED); }
inline bool used(const Block* b) { return (b->size & IN_USE) != 0; }
inline Block* next_block(Block* b) { return (Block*)((char*)b + bsize(b)); }
inline Block* prev_block(Block* b) { return (Block*)((char*)b - b->prev_size); }
inline bool is_last(Block* b) { return (char*)b + bsize(b) >= g.end; }

void unlink_free(Block* b)
{
    if (b->prev) b->prev->next = b->next;
    else g.free_list = b->next;
    if (b->next) b->next->prev = b->prev;
}

void link_free(Block* b)
{
    b->prev = nullptr;
    b->next = g.free_list;
    if (g.free_list) g.free_list->prev = b;
    g.free_list = b;
}

// Sets b's size (keeping it free or used) and the next block's prev_size.
void set_size(Block* b, size_t size, bool in_use)
{
    b->size = size | (in_use ? IN_USE : 0);
    if ((char*)b + size < g.end) {
        ((Block*)((char*)b + size))->prev_size = size;
    }
}

// Splits the tail of used block b beyond `keep` bytes off as a free block, if it is big enough, merging it with a
// free block after it.
void trim_tail(Block* b, size_t keep)
{
    size_t have = bsize(b);
    if (have - keep < MIN_FREE) return;
    set_size(b, keep, true);
    Block* rest = (Block*)((char*)b + keep);
    rest->prev_size = keep;
    size_t rest_size = have - keep;
    if ((char*)rest + rest_size < g.end) {
        Block* after = (Block*)((char*)rest + rest_size);
        if (!used(after)) {
            unlink_free(after);
            rest_size += bsize(after);
        }
    }
    set_size(rest, rest_size, false);
    link_free(rest);
}

// A quarantined block's payload must still be all POISON.
void check_quarantined(Block* b)
{
    const unsigned char* q = (const unsigned char*)b + HEADER;
    size_t n = bsize(b) - HEADER;
    for (size_t i = 0; i < n; i++) {
        if (q[i] != POISON) {
            PORT_LOGE("dynamic heap: freed block %p (asked %zu bytes, payload from %p) written after its free, at +0x%zx "
                      "(%02x); allocated from %p %p %p, freed from %p %p",
                      (void*)b, b->asked, (void*)q, i, q[i], b->trace[0], b->trace[1], b->trace[2], (void*)b->next,
                      (void*)b->prev);
            __builtin_trap();
        }
    }
}

// Checks every block's header: sizes are multiples of 16, in range, and agree with the next block's prev_size.
// Stops at the first damaged one, naming the block below it, which is usually the one written past its end.
void check_heap(const char* when)
{
    if (g_check < 0) g_check = getenv("SSX3AR_HEAPCHECK") ? atoi(getenv("SSX3AR_HEAPCHECK")) : 0;
    if (!g_check) return;
    // The poisoned payloads are scanned every 512th check (scanning them all on every call is far too slow).
    static unsigned calls = 0;
    bool scan_quarantine = g_check >= 2 && (++calls & 511) == 0;
    Block* prev = nullptr;
    for (char* p = g.base; p < g.end;) {
        Block* b = (Block*)p;
        size_t sz = bsize(b);
        bool bad = sz < MIN_FREE || (sz & 15) || p + sz > g.end || (prev && b->prev_size != bsize(prev));
        if (bad) {
            PORT_LOGE("dynamic heap: damaged block at %p (size field %zx, prev_size %zx) found %s", (void*)b, b->size,
                      b->prev_size, when);
            if (prev) {
                PORT_LOGE("  the block below: %p, size %zx, %s, asked %zu bytes, payload from %p; allocated from "
                          "%p %p %p",
                          (void*)prev, prev->size, used(prev) ? "used" : "free", prev->asked,
                          (void*)((char*)prev + HEADER), prev->trace[0], prev->trace[1], prev->trace[2]);
            }
            __builtin_trap();
        }
        if (scan_quarantine && (b->size & QUARANTINED)) {
            check_quarantined(b);
        }
        prev = b;
        p += sz;
    }
}

// Allocates `size` bytes, returning r with (r + offset) a multiple of align (a power of two, at least 16).
void* allocate(size_t size, size_t align, size_t offset)
{
    if (!g.base) {
        PORT_LOGE("dynamic heap: allocation before init");
        return nullptr;
    }
    check_heap("before an allocation");
    if (align < 16) align = 16;
    if (size == 0) size = 1;
    // Worst case: the header, up to align-1 bytes to reach the alignment, the request, rounded to 16.
    size_t worst = (HEADER + offset + align + size + 15) & ~size_t(15);

    for (Block* f = g.free_list; f; f = f->next) {
        if (bsize(f) < worst) continue;
        unlink_free(f);
        set_size(f, bsize(f), true);
        Block* b = f;

        // Where the returned pointer goes in this block.
        uintptr_t start = (uintptr_t)b;
        uintptr_t r = ((start + HEADER + offset + align - 1) & ~(uintptr_t)(align - 1)) - offset;
        // If there is room in front for a free block, split it off so the header sits just below r.
        uintptr_t moved = (r - HEADER) & ~(uintptr_t)15;
        if (moved - start >= MIN_FREE) {
            size_t lead = moved - start;
            size_t total = bsize(b);
            Block* nb = (Block*)moved;
            nb->prev_size = lead;
            set_size(nb, total - lead, true);
            set_size(b, lead, false);
            // The block in front of b is used (free blocks are always merged), so b stays a separate free block.
            link_free(b);
            b = nb;
            start = moved;
        }
        size_t need = ((r - start) + size + 15) & ~size_t(15);
        trim_tail(b, need);
        ((size_t*)r)[-1] = r - start; // the distance back to the block header
        g.in_use += bsize(b);
        b->asked = size;
        memset(b->trace, 0, sizeof(b->trace));
#ifdef _WIN32
        RtlCaptureStackBackTrace(3, TRACE, b->trace, nullptr);
#else
        b->trace[0] = __builtin_return_address(0);
#endif
        check_heap("after an allocation");
        return (void*)r;
    }
    size_t nfree = 0, largest = 0, free_bytes = 0;
    for (Block* f = g.free_list; f && nfree < 100000; f = f->next) {
        nfree++;
        free_bytes += bsize(f);
        if (bsize(f) > largest) largest = bsize(f);
    }
    PORT_LOGE("dynamic heap: out of memory (%zu bytes, align %zu; %zu of %zu bytes in use; %zu free blocks, %zu bytes, "
              "largest %zu)",
              size, align, g.in_use, (size_t)(g.end - g.base), nfree, free_bytes, largest);
    return nullptr;
}

Block* block_of(void* ptr)
{
    size_t back = ((size_t*)ptr)[-1];
    return (Block*)((char*)ptr - back);
}

void release(void* ptr)
{
    Block* b = block_of(ptr);
    if ((char*)b < g.base || (char*)b >= g.end || !used(b)) {
        PORT_LOGE("dynamic heap: bad free of %p", ptr);
        return;
    }
    if (g_check >= 2 && bsize(b) <= 1024 + HEADER) {
        // Quarantine (small blocks only, or the heap fills up): the block stays used (never merged or reused); its payload is poisoned and checked.
        if (b->size & QUARANTINED) {
            PORT_LOGE("dynamic heap: %p freed twice", ptr);
            __builtin_trap();
        }
        b->size |= QUARANTINED;
        memset((char*)b + HEADER, POISON, bsize(b) - HEADER);
#ifdef _WIN32
        void* t[4] = {};
        RtlCaptureStackBackTrace(2, 2, t, nullptr);
        b->next = (Block*)t[0];
        b->prev = (Block*)t[1];
#endif
        check_quarantined(b);
        g_quarantine[(g_qhead + g_qcount++) % QRING] = b;
        g_quarantine_bytes += bsize(b);
        // Kept to a budget: the oldest blocks are checked once more and freed for real.
        while (g_quarantine_bytes > (48u << 20) || g_qcount == QRING) {
            Block* old = g_quarantine[g_qhead];
            g_qhead = (g_qhead + 1) % QRING;
            g_qcount--;
            g_quarantine_bytes -= bsize(old);
            check_quarantined(old);
            old->size &= ~QUARANTINED;
            free_block(old);
        }
        check_heap("after a free");
        return;
    }
    free_block(b);
    check_heap("after a free");
}

void free_block(Block* b)
{
    g.in_use -= bsize(b);
    size_t size = bsize(b);
    // Merge with the free block after it, then the one before it.
    if (!is_last(b)) {
        Block* after = next_block(b);
        if (!used(after)) {
            unlink_free(after);
            size += bsize(after);
        }
    }
    if ((char*)b > g.base) {
        Block* before = prev_block(b);
        if (!used(before)) {
            unlink_free(before);
            size += bsize(before);
            b = before;
        }
    }
    set_size(b, size, false);
    link_free(b);
}

} // namespace

cDynamicMemMan::cDynamicMemMan()
{
    Heap = 0;
    CoreTop = 0;
    HeapSize = 0;
    MallocState = 0;
}

cDynamicMemMan::~cDynamicMemMan() {}

// The whole of [heap, heap + size) becomes one free block.
void cDynamicMemMan::init(void* heap, unsigned int size)
{
    char* base = (char*)(((uintptr_t)heap + 15) & ~(uintptr_t)15);
    size_t usable = (size - (size_t)(base - (char*)heap)) & ~size_t(15);
    Heap = base;
    HeapSize = (unsigned int)usable;
    CoreTop = base + usable; // nothing grows: the whole heap is in use by the allocator from the start
    MallocState = &g;
    g.base = base;
    g.end = base + usable;
    g.in_use = 0;
    Block* b = (Block*)base;
    b->prev_size = 0;
    b->size = usable;
    g.free_list = nullptr;
    link_free(b);
}

void* cDynamicMemMan::alloc(unsigned int size)
{
    return allocate(size, 16, 0);
}

void* cDynamicMemMan::allocAlign(unsigned int alignment, unsigned int size)
{
    return allocate(size, alignment, 0);
}

// As retail: the returned pointer plus headerSize is aligned, and the block has room for size + headerSize bytes.
void* cDynamicMemMan::allocAlignHdr(unsigned int alignment, unsigned int size, unsigned int headerSize)
{
    return allocate((size_t)size + headerSize, alignment, headerSize);
}

void cDynamicMemMan::free(void* ptr)
{
    if (ptr) release(ptr);
}

bool cDynamicMemMan::isBlock(void* ptr)
{
    return (char*)ptr > Heap && (char*)ptr < Heap + HeapSize;
}

// The bytes from ptr to the end of its block.
unsigned int cDynamicMemMan::dlmalloc_usable_size(void* ptr)
{
    if (!ptr) return 0;
    Block* b = block_of(ptr);
    return (unsigned int)(bsize(b) - ((char*)ptr - (char*)b));
}

// The usage summary, with dlmalloc's meanings: arena is the heap's size, uordblks the bytes in use, fordblks the
// free bytes, ordblks the number of free blocks, keepcost the largest free block.
struct tMallinfo cDynamicMemMan::dlmallinfo()
{
    struct tMallinfo mi;
    memset(&mi, 0, sizeof(mi));
    size_t free_bytes = 0, largest = 0;
    int count = 0;
    for (Block* f = g.free_list; f; f = f->next) {
        free_bytes += bsize(f);
        if (bsize(f) > largest) largest = bsize(f);
        count++;
    }
    mi.arena = (int)(g.end - g.base);
    mi.ordblks = count;
    mi.uordblks = (int)g.in_use;
    mi.fordblks = (int)free_bytes;
    mi.keepcost = (int)largest;
    mi.usmblks = (int)g.in_use;
    return mi;
}

// Retail data that sits at the end of bx/dynamicmem.cpp's .rodata: cRandom's initial seed (used by bx/bxutil.cpp).
extern const unsigned int InitSeed[6] = {0xF22D0E56, 0x883126E9, 0xC624DD2F, 0x702C49C, 0x9E353F7D, 0x6FDF3B64};
