// Copied from SSX Tricky's decomp (bx/core/hashname.h): changed only to run in SSX Online (// ONLINE:).
#ifndef BX_CORE_HASHNAME_H
#define BX_CORE_HASHNAME_H

#include "common.h"

namespace ssx::online::tricky::game {
typedef unsigned int u32;

// The hash of a name (P. J. Weinberger's), by which models and front-end objects are found.
u32 bxPjwHash(u32* out, const char* str); // ONLINE: const
u32 bxStringHash(const char* name);

} // namespace ssx::online::tricky::game

#endif /* BX_CORE_HASHNAME_H */
