#include "memory_watch.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <functional>
#include <map>
#include <type_traits>
#include <unordered_map>

#include "../core/arena.h"
#include "../core/log.h"
#include "../core/sys_alloc.h"
#include "bx/memman.h"
#include "port_game.h"
#include "ps2/tick.h"

#ifdef _WIN32
extern "C" __declspec(dllimport) unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long, unsigned long, void**,
                                                                                    unsigned long*);
extern "C" const char __ImageBase;
#endif

namespace {

constexpr double kMegabyte = 1024.0 * 1024.0;

bool in_game_heap(const void* p)
{
    const char* heap = static_cast<const char*>(cMemMan::m_heap);
    return static_cast<const char*>(p) >= heap && static_cast<const char*>(p) < heap + cMemMan::m_heapSize;
}

// --- Where blocks come from (memory_check) ---

constexpr int kDepth = 8;
struct Site {
    uintptr_t calls[kDepth];
    bool operator<(const Site& o) const { return memcmp(calls, o.calls, sizeof(calls)) < 0; }
};
struct Block {
    size_t size;
    Site site;
};
struct Total {
    long long bytes = 0, count = 0;
    long long lastBytes = 0; // at the last report
};
template <class K, class V>
using Pairs = port::SysAllocator<std::pair<const K, V>>;

// All of it is used with the heap's mutex held.
bool g_tracking = false;
std::unordered_map<void*, Block, std::hash<void*>, std::equal_to<void*>, Pairs<void*, Block>>* g_blocks;
std::map<Site, Total, std::less<Site>, Pairs<Site, Total>>* g_sites;

template <class T>
T* on_system_heap()
{
    return new (port::SysAllocator<T>().allocate(1)) T;
}

void report_sites(bool first)
{
    MUTEX_lock(&cMemMan::m_mutex);
    int listed = 0;
    for (auto& [site, total] : *g_sites) {
        const long long grown = total.bytes - total.lastBytes;
        total.lastBytes = total.bytes;
        if (first || grown < 4096 || listed++ >= 40) continue;
        char calls[kDepth * 20];
        int at = 0;
        for (uintptr_t c : site.calls) at += snprintf(calls + at, sizeof(calls) - at, " %llx", (unsigned long long)c);
        PORT_LOGI("memory check: +%lld bytes, now %lld in %lld blocks, from%s", grown, total.bytes, total.count, calls);
    }
    MUTEX_unlock(&cMemMan::m_mutex);
}

// --- The front end's needs ---

bool g_race = false;
int g_updates = 0;
unsigned int g_least = ~0u;     // in use, this visit to the front end
unsigned int g_previous = 0;    // the visit before
unsigned int g_settled = 0;     // the second visit (the first hasn't loaded everything yet)
int g_visits = 0;
int g_rises = 0;                // visits in a row that needed more
unsigned int g_fallbackBytes = 0;

unsigned int in_use()
{
    return cMemMan::m_heapSize - cMemMan::totalUnused();
}

} // namespace

// What cMemMan hands out, and what it gets back (bx/bx.cpp, bx/memman.cpp), with the heap's mutex held.
void* port_mem_allocated(void* block, size_t size, size_t align)
{
    if (!block && size > 0) {
        if (g_fallbackBytes == 0) {
            PORT_LOGE("the game's heap is full (%zu bytes asked for): something leaks; using the port's memory", size);
        }
        block = port::arena_alloc(size, align < 16 ? 16 : align);
        if (block) g_fallbackBytes += (unsigned int)size;
    }
    if (g_tracking && block) {
        Block b;
        b.size = size;
        port::call_stack(b.site.calls, kDepth, 2);
        Total& total = (*g_sites)[b.site];
        total.bytes += (long long)size;
        total.count++;
        (*g_blocks)[block] = b;
    }
    return block;
}

// Returns whether the block wasn't the heap's, and is dealt with.
bool port_mem_freed(void* block)
{
    if (!block) return false;
    if (g_tracking) {
        const auto it = g_blocks->find(block);
        if (it != g_blocks->end()) {
            Total& total = (*g_sites)[it->second.site];
            total.bytes -= (long long)it->second.size;
            total.count--;
            g_blocks->erase(it);
        }
    }
    if (in_game_heap(block)) return false;
    port::arena_free(block);
    return true;
}

// The size of a block that isn't the heap's, or 0.
unsigned int port_mem_size(const void* block)
{
    return block && !in_game_heap(block) ? (unsigned int)port::arena_block_size(block) : 0;
}

void port::call_stack(uintptr_t* calls, int count, int skip)
{
    memset(calls, 0, sizeof(*calls) * (size_t)count);
#ifdef _WIN32
    void* found[16] = {};
    RtlCaptureStackBackTrace((unsigned long)skip, (unsigned long)std::min(count, 16), found, nullptr);
    for (int i = 0; i < count && i < 16 && found[i]; i++) {
        const uintptr_t at = (uintptr_t)found[i] - (uintptr_t)&__ImageBase;
        calls[i] = at < 0x10000000 ? at : 0; // another module's
    }
#endif
}

void port::memory_watch_start()
{
    if (!port::option_on("memory_check", false)) return;
    g_blocks = on_system_heap<std::remove_pointer_t<decltype(g_blocks)>>();
    g_sites = on_system_heap<std::remove_pointer_t<decltype(g_sites)>>();
    g_tracking = true;
    PORT_LOGI("memory check: tracking every block of the game's heap");
}

void port::memory_watch_tick()
{
    if (g_updates++ % port_tick_hz == 0 && !g_race) g_least = std::min(g_least, in_use());
}

void port::memory_watch_stage(bool race)
{
    if (race == g_race) return;
    g_race = race;
    if (!race) {
        g_least = ~0u;
        return;
    }
    if (g_least == ~0u) g_least = in_use();
    g_visits++;
    PORT_LOGI("memory: the front end needed %.2f MB of %.0f (visit %d, %+.2f MB)", g_least / kMegabyte,
              cMemMan::m_heapSize / kMegabyte, g_visits, g_visits > 1 ? ((double)g_least - g_previous) / kMegabyte : 0.0);
    if (g_visits == 2) g_settled = g_least;
    g_rises = g_visits > 2 && g_least > g_previous + 64 * 1024 ? g_rises + 1 : 0;
    if (g_rises >= 3) {
        PORT_LOGW("memory: it has grown %d times in a row, %.2f MB in all: a leak. Run with "
                  "--game-option=memory_check=true to find it",
                  g_rises, ((double)g_least - g_settled) / kMegabyte);
    }
    g_previous = g_least;
    if (g_tracking) report_sites(g_visits == 1);
}
