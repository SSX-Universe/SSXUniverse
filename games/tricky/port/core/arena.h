// The game's arena: the port's allocator for everything the game owns (its heap, file buffers, IOP memory), over
// address space the host reserves. The game's 32-bit references to its memory are offsets into it (ps2/ptr32.h).
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace port {

// Called once with the space the host reserved (unusable until committed), after arena_set_committer. Before
// it, allocations come from malloc.
void arena_init(void* base, size_t size);
// How pages are committed (the host's commit_memory).
void arena_set_committer(bool (*commit)(void* address, size_t size));

void* arena_alloc(size_t size, size_t align = 16);
void* arena_calloc(size_t count, size_t size);
void* arena_realloc(void* p, size_t size);
void arena_free(void* p);
size_t arena_block_size(const void* p);

bool arena_contains(const void* p);
size_t arena_bytes_in_use();

} // namespace port
