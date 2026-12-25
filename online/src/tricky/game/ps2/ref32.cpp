// Copied from SSX 3's port (port/core/ref32.cpp): changed only to run in SSX Online (// ONLINE:).
// The 4-byte reference codec's slow paths: image and table references (see port/include/ps2/ptr32.h).
//
// The table only grows. It holds the addresses outside the arena and the image the game has kept in 32 bits: a few
// thread stacks and C runtime blocks, so it stays small. It allocates with malloc, never through the game's heap
// (whose code encodes pointers itself), and readers take no lock: chunks never move once published.
#include "ps2/ptr32.h"

#include <atomic>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ssx/core/log.h"

namespace ssx::online::tricky::game::ps2 {

uintptr_t g_ref_arena_base = 0;
uintptr_t g_ref_arena_span = 0;

namespace {

constexpr uint32_t kImageBegin = 0xE0000000u;
constexpr uint32_t kImageCentre = 0xE8000000u;
constexpr intptr_t kImageReach = 0x08000000; // 128 MB either side of the anchor
constexpr uint32_t kTableBegin = 0xF0000000u;
constexpr uint32_t kRawHigh = 0xFFFF0000u;

// In the module's static data; aligned so image references keep the alignment of what they name.
alignas(4096) const char g_image_anchor[1] = {0};

constexpr uint32_t kChunkBits = 16;
constexpr uint32_t kChunkSize = 1u << kChunkBits;
constexpr uint32_t kMaxChunks = (kRawHigh - kTableBegin) >> kChunkBits;

std::atomic<uintptr_t*> g_chunks[kMaxChunks];
std::atomic<uint32_t> g_count{0};
std::mutex g_lock;

// address -> index + 1, open addressing (0 = empty).
struct Slot {
    uintptr_t address;
    uint32_t index;
};
Slot* g_slots = nullptr;
size_t g_slot_count = 0; // a power of two
size_t g_used = 0;

size_t hash(uintptr_t a)
{
    a ^= a >> 33;
    a *= 0xFF51AFD7ED558CCDull;
    a ^= a >> 33;
    return (size_t)a;
}

void grow_locked()
{
    size_t count = g_slot_count ? g_slot_count * 2 : 1024;
    Slot* slots = (Slot*)calloc(count, sizeof(Slot));
    if (!slots) {
        ssx::log::Error("ref32: out of memory for the reference table");
        std::abort();  // ONLINE
    }
    for (size_t i = 0; i < g_slot_count; i++) {
        if (g_slots[i].index) {
            size_t j = hash(g_slots[i].address) & (count - 1);
            while (slots[j].index) j = (j + 1) & (count - 1);
            slots[j] = g_slots[i];
        }
    }
    free(g_slots);
    g_slots = slots;
    g_slot_count = count;
}

uint32_t table_ref(uintptr_t a)
{
    std::lock_guard<std::mutex> lock(g_lock);
    if ((g_used + 1) * 2 > g_slot_count) grow_locked();
    size_t j = hash(a) & (g_slot_count - 1);
    while (g_slots[j].index) {
        if (g_slots[j].address == a) return kTableBegin + g_slots[j].index - 1;
        j = (j + 1) & (g_slot_count - 1);
    }
    uint32_t index = g_count.load(std::memory_order_relaxed);
    uint32_t chunk = index >> kChunkBits;
    if (chunk >= kMaxChunks) {
        ssx::log::Error("ref32: the reference table is full");
        std::abort();  // ONLINE
    }
    uintptr_t* c = g_chunks[chunk].load(std::memory_order_relaxed);
    if (!c) {
        c = (uintptr_t*)calloc(kChunkSize, sizeof(uintptr_t));
        if (!c) {
            ssx::log::Error("ref32: out of memory for the reference table");
            std::abort();  // ONLINE
        }
        g_chunks[chunk].store(c, std::memory_order_release);
    }
    c[index & (kChunkSize - 1)] = a;
    g_count.store(index + 1, std::memory_order_release);
    g_slots[j].address = a;
    g_slots[j].index = index + 1;
    g_used++;
    return kTableBegin + index;
}

} // namespace

uint32_t encode_slow(const void* p)
{
    uintptr_t a = (uintptr_t)p;
    if (a < kRefRawLow) return (uint32_t)a;
    if ((intptr_t)a < 0 && (intptr_t)a >= -(intptr_t)(0x100000000ull - kRawHigh)) return (uint32_t)a;
    intptr_t d = (intptr_t)(a - (uintptr_t)g_image_anchor);
    if (d >= -kImageReach && d < kImageReach) return (uint32_t)(kImageCentre + d);
    return table_ref(a);
}

void* decode_slow(uint32_t ref)
{
    if (ref < kRefRawLow) return (void*)(uintptr_t)ref;
    if (ref >= kRawHigh) return (void*)(intptr_t)(int32_t)ref;
    if (ref >= kTableBegin) {
        uint32_t index = ref - kTableBegin;
        if (index < g_count.load(std::memory_order_acquire)) {
            return (void*)g_chunks[index >> kChunkBits].load(std::memory_order_relaxed)[index & (kChunkSize - 1)];
        }
    } else if (ref >= kImageBegin) {
        return (void*)((uintptr_t)g_image_anchor + (intptr_t)(int32_t)(ref - kImageCentre));
    }
    ssx::log::Error("ref32: {:08X} is not a reference (a 64-bit address cut to 32 bits?)", ref);
    std::abort();  // ONLINE
}

void set_ref_arena(void* base)
{
    g_ref_arena_base = (uintptr_t)base - kRefRawLow;
    g_ref_arena_span = kRefArenaEnd - kRefRawLow;
}

} // namespace ssx::online::tricky::game::ps2

