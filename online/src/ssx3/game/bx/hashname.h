// Copied from SSX 3 (the decomp's src/bx/hashname.h).
#ifndef BX_HASHNAME_H
#define BX_HASHNAME_H

#include "common.h"

namespace ssx::online::ssx3::game {

// 32-bit string hash (PJW/ELF-style), used for script, process and resource names.
struct tHashName32 {
    unsigned int getHashValue(const char* name);

    /* 0x0 */ unsigned int Value;
};

unsigned int GetHashValue32(const char* name);

} // namespace ssx::online::ssx3::game

#endif /* BX_HASHNAME_H */
