// Copied from SSX 3 (the decomp's src/bx/hashname.cpp).
#include "common.h"
#include "bx/hashname.h"
#include <string.h>

namespace ssx::online::ssx3::game {

//100%
//https://decomp.me/scratch/YWMcE
unsigned int tHashName32::getHashValue(const char* name)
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

    Value = hash;
    return Value;
}

//100%
//https://decomp.me/scratch/VD967
unsigned int GetHashValue32(const char* name)
{
    tHashName32 hash;
    return hash.getHashValue(name);
}

} // namespace ssx::online::ssx3::game
