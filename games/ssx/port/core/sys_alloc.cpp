#include "sys_alloc.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include <stdint.h>
#include <string.h>

#include <mutex>
#endif

namespace port {

// A heap of the module's own, so that all of it goes when the module is unloaded: the game never frees everything it
// allocated, and the rest of the process lives on (docs/adr/0005-decomp-integration.md).
#if defined(_WIN32)

namespace {

HANDLE g_heap = nullptr; // set before any constructor of the module's runs

struct Heap {
    Heap() { g_heap = HeapCreate(0, 0, 0); }
    ~Heap() { HeapDestroy(g_heap); } // after every other destructor of the module's
};
Heap g_owner __attribute__((init_priority(101)));

} // namespace

void* sys_malloc(size_t size) { return HeapAlloc(g_heap, 0, size); }
void* sys_calloc(size_t count, size_t size) { return HeapAlloc(g_heap, HEAP_ZERO_MEMORY, count * size); }
void sys_free(void* p)
{
    if (p) HeapFree(g_heap, 0, p);
}

#else

// malloc has no heaps to make and destroy, so each block is kept in a list and what is left is freed at the end.
namespace {

struct alignas(16) Block { // a block's bytes come after it, aligned as malloc's
    Block* prev;
    Block* next;
};

struct Heap {
    std::mutex lock;
    Block blocks = {&blocks, &blocks}; // the list's two ends

    ~Heap() // after every other destructor of the module's, so nobody else is using it
    {
        for (Block* b = blocks.next; b != &blocks;) {
            Block* const next = b->next;
            free(b);
            b = next;
        }
    }
};
Heap g_heap __attribute__((init_priority(101))); // before any constructor of the module's runs

} // namespace

void* sys_malloc(size_t size)
{
    if (size > SIZE_MAX - sizeof(Block)) return nullptr;
    Block* b = static_cast<Block*>(malloc(sizeof(Block) + size));
    if (!b) return nullptr;
    const std::lock_guard<std::mutex> guard(g_heap.lock);
    b->prev = &g_heap.blocks;
    b->next = g_heap.blocks.next;
    b->next->prev = b;
    g_heap.blocks.next = b;
    return b + 1;
}
void* sys_calloc(size_t count, size_t size)
{
    if (size && count > SIZE_MAX / size) return nullptr;
    void* p = sys_malloc(count * size);
    return p ? memset(p, 0, count * size) : nullptr;
}
void sys_free(void* p)
{
    if (!p) return;
    Block* b = static_cast<Block*>(p) - 1;
    {
        const std::lock_guard<std::mutex> guard(g_heap.lock);
        if (b->prev->next != b || b->next->prev != b) abort(); // freed twice, or written over
        b->prev->next = b->next;
        b->next->prev = b->prev;
    }
    free(b);
}

#endif

} // namespace port
