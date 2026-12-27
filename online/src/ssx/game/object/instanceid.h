// Copied from SSX (2000)'s decomp (object/instanceid.h): changed only to run in SSX Online (// ONLINE:).
#ifndef OBJECT_INSTANCEID_H
#define OBJECT_INSTANCEID_H

#include "common.h"

namespace ssx::online::ssx1::game {

// A world instance as the scripts and the course data name it (descriptive name): a section and an index in that
// section's instances, resolved with getInstance. Copied whole, unaligned. Size 0x4.
struct tInstanceId {
    /* 0x0 */ unsigned short Section;
    /* 0x2 */ unsigned short Index;
};

} // namespace ssx::online::ssx1::game

#endif /* OBJECT_INSTANCEID_H */
