#include "sys_alloc.h"

#if defined(_WIN32)
#include <windows.h>
#endif

namespace port {

#if defined(_WIN32)

// A heap of the module's own, so that all of it goes when the module is unloaded: the game never frees everything it
// allocated, and the rest of the process lives on (docs/adr/0005-decomp-integration.md).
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

void* sys_malloc(size_t size) { return malloc(size); }
void* sys_calloc(size_t count, size_t size) { return calloc(count, size); }
void sys_free(void* p) { free(p); }

#endif

} // namespace port
