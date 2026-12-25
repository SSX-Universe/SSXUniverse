// Copied from SSX 3's port (port/core/arena.h): changed only to run in SSX Online (// ONLINE:).
// The game's arena: the port's allocator for everything the game owns (its heap, file buffers, IOP memory), over
// address space the host reserves. The game's 32-bit references to its memory are offsets into it (ps2/ptr32.h).
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ssx::online::tricky::game::port {

// ONLINE: reserves the space itself, through the platform layer, the first time it is asked to. Before that,
// allocations come from malloc. Only what the copies keep 32-bit references into is allocated here (a course's
// files); the program's own new and delete are left alone.
bool arena_reserve(size_t size);

void* arena_alloc(size_t size, size_t align = 16);
void* arena_calloc(size_t count, size_t size);
void* arena_realloc(void* p, size_t size);
void arena_free(void* p);
size_t arena_block_size(const void* p);

bool arena_contains(const void* p);
size_t arena_bytes_in_use();

} // namespace ssx::online::tricky::game::port
