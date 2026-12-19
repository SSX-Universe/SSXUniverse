// Global operator new/delete for the game library.
//
// The game defines plain new/delete itself (bx/bx.cpp): everything goes to its memory manager, cMemMan, in
// the "default" bin. The port keeps that, but the library also allocates before the game has set its heap up
// (the index of the game's files, SDL, the port's own objects), and the PS2 version never had to. So:
//   - before cMemMan::initialize, new takes from the port's arena (port/core/arena);
//   - after it, new does exactly what bx/bx.cpp did;
//   - delete gives each block back to whichever of the two it came from, by address.
// bx/bx.cpp's four plain operators are compiled out in the port (#ifndef SSX3_PORT) in favour of these.
#include <new>

#include "../core/arena.h"
#include "bx/memman.h"

extern int newmbdefault; // bx/bx.cpp: the default flags for new

namespace {

bool in_game_heap(const void* p)
{
    if (!cMemMan::m_initialized || p == nullptr) return false;
    const char* heap = static_cast<const char*>(cMemMan::m_heap);
    const char* c = static_cast<const char*>(p);
    return c >= heap && c < heap + cMemMan::m_heapSize;
}

void release(void* p)
{
    if (p == nullptr) return;
    if (in_game_heap(p)) {
        cMemMan::free(p);
    } else {
        port::arena_free(p);
    }
}

} // namespace

void* operator new(size_t size)
{
    if (cMemMan::m_initialized) return operator new(size, "default", newmbdefault, 0);
    return port::arena_alloc(size);
}

void* operator new[](size_t size)
{
    if (cMemMan::m_initialized) return operator new(size, D_004A3E88, newmbdefault, 0);
    return port::arena_alloc(size);
}

void operator delete(void* p) noexcept { release(p); }
void operator delete[](void* p) noexcept { release(p); }
void operator delete(void* p, size_t) noexcept { release(p); }
void operator delete[](void* p, size_t) noexcept { release(p); }
