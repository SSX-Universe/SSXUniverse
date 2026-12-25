// Copied from SSX Tricky's decomp (bx/core/hashname.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "bx/core/hashname.h"

namespace ssx::online::tricky::game {
u32 bxPjwHash(u32* out, const char* str)
{
    u32 hash = 0;
    u32 topBits;

    while (*str) {
        hash = (hash << 4) + *str++;
        if ((topBits = hash & 0xF0000000) != 0) {
            hash = hash ^ (topBits >> 23) ^ topBits;
        }
    }
    *out = hash;
    return hash;
}

u32 bxStringHash(const char* name)
{
    u32 hash;
    return bxPjwHash(&hash, name);
}

} // namespace ssx::online::tricky::game
