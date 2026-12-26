// Global operator new and delete for the whole module, after SSX 3's port (games/ssx3/port/game/memory.cpp).
//
// The decomp has operator delete inline in a header (gamedelete.h, gamevecdelete.h), as retail had copies of it in
// many files. Natively every file that doesn't include that header, and every sized delete (Microsoft's C++ ABI uses
// them for classes), would reach the C runtime's delete instead, which frees the game's memory from the wrong heap.
// So the port's patch keeps those copies out and the forms are defined here, once: a block goes back to the game's
// block pool when it came from there (the decomp's own test), to the game heap (REAL) when it lies in it, and to the
// arena otherwise (what was allocated before the game heap existed, or by the port).
#include "common.h"
#include "realmem.h"

#include "port_game.h"
#include "../core/arena.h"
#include "../core/log.h"

namespace {

template <typename Pool>
bool in_pool(Pool& pool, void* block)
{
    // Size first: the block manager sets it last and clears it first, as another thread may be drawing meanwhile.
    const int size = __atomic_load_n(&pool.Size, __ATOMIC_ACQUIRE);
    const int offset = ps2_ptr_cast<int>(block) - pool.Start;
    return offset > 0 && offset < size;
}

void release(void* block)
{
    if (block == nullptr) return;
    if (in_pool(D_00298590, block)) {
        MemPool_Free(&D_00298590, block);
    } else if (in_pool(gBlockMan, block)) {
        MemPool_Free(&gBlockMan, block);
    } else if (port::in_game_heap(block)) {
        REAL__MEM_free(block);
    } else {
        port::arena_free(block);
    }
}

} // namespace

// Plain new (the game names nearly all of its allocations): from the arena, which release recognises.
void* operator new(size_t size) { return port::arena_alloc(size); }
void* operator new[](size_t size) { return port::arena_alloc(size); }
void operator delete(void* block) noexcept { release(block); }
void operator delete[](void* block) noexcept { release(block); }
void operator delete(void* block, size_t) noexcept { release(block); }
void operator delete[](void* block, size_t) noexcept { release(block); }

// The game's block pool (bx/blockman.cpp) had no block for an allocation, which then comes from the game heap. Said
// once a run: it is expected now and then (native objects are larger), and nothing goes wrong.
void port_note_pool_full(const char* name, int size)
{
    PORT_LOGI("the game's block pool is full or has no block of %d bytes (\"%s\"); using the game heap", size,
              name ? name : "");
}
