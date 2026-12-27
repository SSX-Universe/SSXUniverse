// The game's memory: one modern allocator (port/core/arena.cpp) and the C library, in place of the PS2 code for it.
//
// The game had a heap of one fixed size that it carved up itself (EA's REAL library: src/mem), two pools of fixed-size
// blocks on top of that for what comes and goes during a race (src/bx/blockman.cpp), and copy and fill routines
// written for the PS2's registers (src/realcore/system/cmn). None of them is compiled here: a block is as large as it
// was asked to be, nothing runs out while the arena has room, and every way to free a block does the same. All the
// port keeps is the functions the game calls, and what it wants to know about a block: its size and its name.
#include "common.h"
#include "bx/blockman.h"
#include "realmem.h"

#include <string.h>

#include <new>

#include "../core/arena.h"
#include "../core/log.h"

namespace {

// In front of every block.
struct alignas(16) BlockHeader {
    const char* name; // the game's name for it, or 0
    int size;         // as asked for: the game reads files' sizes from it
    uint32_t magic;
};
static_assert(sizeof(BlockHeader) == 16, "blocks have to stay aligned for vectors");

constexpr uint32_t kBlock = 0x4B4C4247;        // the header is where the arena's block begins
constexpr uint32_t kAlignedBlock = 0x41424247; // it is at the end of the block's first kAlign bytes
constexpr size_t kAlign = 128;                 // what a block with kAlignFlag gets (the alignment of the PS2 heap's class)
constexpr int kAlignFlag = 0x40;

void* allocate(size_t size, const char* name, int flags)
{
    const bool aligned = (flags & kAlignFlag) != 0;
    const size_t before = aligned ? kAlign : sizeof(BlockHeader);
    char* memory = static_cast<char*>(port::arena_alloc(size + before, aligned ? kAlign : 16));
    if (memory == nullptr) {
        PORT_LOGE("no memory for %zu bytes (\"%s\")", size, name ? name : "");
        return nullptr;
    }
    BlockHeader* header = reinterpret_cast<BlockHeader*>(memory + before) - 1;
    header->name = name;
    header->size = static_cast<int>(size);
    header->magic = aligned ? kAlignedBlock : kBlock;
    return header + 1;
}

BlockHeader* header_of(void* block)
{
    BlockHeader* header = static_cast<BlockHeader*>(block) - 1;
    return header->magic == kBlock || header->magic == kAlignedBlock ? header : nullptr;
}

void release(void* block)
{
    if (block == nullptr) return;
    BlockHeader* header = header_of(block);
    if (header == nullptr) {
        PORT_LOGE("freeing %p, which is no block of the game's (or was freed before)", block);
        return;
    }
    const bool aligned = header->magic == kAlignedBlock;
    header->magic = 0;
    port::arena_free(aligned ? static_cast<char*>(block) - kAlign : static_cast<void*>(header));
}

} // namespace

void* operator new(size_t size) { return allocate(size, nullptr, 0); }
void* operator new[](size_t size) { return allocate(size, nullptr, 0); }
void operator delete(void* block) noexcept { release(block); }
void operator delete[](void* block) noexcept { release(block); }
void operator delete(void* block, size_t) noexcept { release(block); }
void operator delete[](void* block, size_t) noexcept { release(block); }
// Classes with a larger alignment are deleted through these, also when they came from the game's named operator new. Without
// them the C library would free a block that isn't its own.
void* operator new(size_t size, std::align_val_t) { return allocate(size, nullptr, kAlignFlag); }
void* operator new[](size_t size, std::align_val_t) { return allocate(size, nullptr, kAlignFlag); }
void operator delete(void* block, std::align_val_t) noexcept { release(block); }
void operator delete[](void* block, std::align_val_t) noexcept { release(block); }
void operator delete(void* block, size_t, std::align_val_t) noexcept { release(block); }
void operator delete[](void* block, size_t, std::align_val_t) noexcept { release(block); }

// The block pools have no memory of their own any more.
extern "C" {
tMemPool gMemPool = {};
}

cBlockMan::cBlockMan()
{
    Start = 0;
    Size = 0;
    Groups = 0;
    NumGroups = 0;
}
void cBlockMan::init(int, const tBlockPoolDesc*) {}
void cBlockMan::purge() {}

extern "C" {

void* REAL__MEM_alloc(const char* name, int size, int flags)
{
    return size > 0 ? allocate(static_cast<size_t>(size), name, flags) : nullptr;
}

int REAL__MEM_free(void* block)
{
    release(block);
    return 1;
}

int MEM_gfree(void* block) { return REAL__MEM_free(block); }

// The pools' flags have other meanings than the heap's.
void* MemPool_Alloc(tMemPool*, int size, int, const char* name, int, int) { return REAL__MEM_alloc(name, size, 0); }
void* blockManAlloc(tMemPool*, int size, int, const char* name, int, int) { return REAL__MEM_alloc(name, size, 0); }
void MemPool_Free(tMemPool*, void* block) { release(block); }

int MEM_size(void* block)
{
    const BlockHeader* header = block ? header_of(block) : nullptr;
    return header ? header->size : 0;
}

const char* MEM_name(void* block)
{
    const BlockHeader* header = block ? header_of(block) : nullptr;
    return header ? header->name : nullptr;
}

// Only the game's debug messages ask, and nothing is ever short.
int MEM_totalunused() { return 0; }

void MEM_copy(void* dest, const void* src, unsigned int size)
{
    if (static_cast<int>(size) > 0) memmove(dest, src, size); // some callers give a signed size
}

void MEM_move(void* dest, const void* src, int size)
{
    if (size > 0) memmove(dest, src, static_cast<size_t>(size));
}

void MEM_clear(void* dest, int size)
{
    if (size > 0) memset(dest, 0, static_cast<size_t>(size));
}

// Fills with the value's four bytes, over and over.
void MEM_fill(void* dest, unsigned int value, int size)
{
    if (size <= 0) return;
    const unsigned int byte = value & 0xFF;
    if (value == byte * 0x01010101u) {
        memset(dest, static_cast<int>(byte), static_cast<size_t>(size));
        return;
    }
    char* out = static_cast<char*>(dest);
    for (; size >= 4; size -= 4, out += 4) memcpy(out, &value, 4);
    memcpy(out, &value, static_cast<size_t>(size));
}

} // extern "C"

int MEM_largestunused() { return 0; }
