// Copied from SSX 3 (the decomp's src/bx/hashname.cpp).
#include "bx/hashname.h"

namespace ssx::online::ssx3::game {

unsigned int GetHashValue32(const char* name)
{
    unsigned int hash = 0;
    unsigned int top;

    while (*name) {
        hash = (hash << 4) + *name++;
        top = hash & 0xF0000000;
        if (top != 0) {
            hash = (hash ^ (top >> 23)) ^ top;
        }
    }
    return hash;
}

} // namespace ssx::online::ssx3::game
