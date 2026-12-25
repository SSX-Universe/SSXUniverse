// Whether a song's map leads only to where it has something, before the copied library (pathfinder.cpp) goes by it. This file is
// ours; what a map looks like is in PATH_addmapfile.
#include "pathi.h"

namespace ssx::online::tricky::sound {

int PATH_validmapfile(const char* pmap, int size)
{
    const PathMapHeader* map = reinterpret_cast<const PathMapHeader*>(pmap);
    const int kNodes = static_cast<int>(offsetof(PathMapHeader, NodeOffsets));
    const int kNode = static_cast<int>(offsetof(PATHFINDNODE, Branches));
    if (size < kNodes || map->Magic != PATHMAP_MAGIC || map->Version != PATHMAP_VERSION || map->Project >= PATH_MAXPROJECTS ||
        !map->NumNodes || !map->NumSections || !map->NumLevels || !map->NumTracks || map->NumTracks > PATH_MAXTRACKS ||
        size < kNodes + map->NumNodes * 2) {
        return 0;
    }
    const auto within = [&](long long at, long long bytes) { return at >= 0 && at + bytes <= size; };
    long long end = 0;
    int samples = 0;
    for (int i = 0; i < map->NumNodes; i++) {
        const long long at = map->NodeOffsets[i] * 4ll;
        if (at < kNodes || !within(at, kNode)) {
            return 0;
        }
        const PATHFINDNODE* node = reinterpret_cast<const PATHFINDNODE*>(pmap + at);
        end = at + kNode + node->NumBranches * static_cast<long long>(sizeof(PATHFINDBRANCH));
        // The game opens the first track alone.
        if (!within(at, end - at) || node->Track != 0 || node->Route > map->NumRoutes || node->Sample < PATHSAMPLE_LOOP) {
            return 0;
        }
        samples = node->Sample > samples ? node->Sample : samples;
    }
    const long long table = map->NumEvents * map->NumSections * map->NumTracks;
    const long long levels = end + ((table + 3) & ~3ll), routes = levels + map->NumLevels * static_cast<long long>(sizeof(PathLevel));
    if (!within(end, levels - end) || !within(routes, (map->NumRoutes + 1) * 4ll)) {
        return 0;
    }
    for (long long i = 0; i < table; i++) {
        if (static_cast<unsigned char>(pmap[end + i]) >= map->NumLevels) {
            return 0;
        }
    }
    int before = 0;
    for (int i = 0; i <= map->NumRoutes; i++) {
        int offset;
        memcpy(&offset, pmap + routes + i * 4ll, 4);
        if (offset < before || !within(offset * 4ll, 0)) {
            return 0;
        }
        before = offset;
    }
    return within(before * 4ll + map->NumTracks * 4ll, samples * static_cast<long long>(sizeof(PathStreamRecord)));
}

} // namespace ssx::online::tricky::sound
