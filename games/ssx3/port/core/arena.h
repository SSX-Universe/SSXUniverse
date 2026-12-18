// The low-memory arena: every allocation the game can see comes from here, so its address fits
// in 32 bits (see port/include/ps2/compat.h and port/launcher/launcher.c).
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace port {

// Called once with the window the host reserved (unusable until committed).
void arena_init(void* base, size_t size);
// How pages past the ones the host committed before loading are committed (the host's commit_memory).
void arena_set_committer(bool (*commit)(void* address, size_t size));

void* arena_alloc(size_t size, size_t align = 16);
void* arena_calloc(size_t count, size_t size);
void* arena_realloc(void* p, size_t size);
void arena_free(void* p);
size_t arena_block_size(const void* p);

bool arena_contains(const void* p);
size_t arena_bytes_in_use();

} // namespace port
