// Copied from SSX Tricky's decomp (object/counternode.h): changed only to run in SSX Online (// ONLINE:); what a script asks for only.
#ifndef OBJECT_COUNTERNODE_H
#define OBJECT_COUNTERNODE_H

#include "common.h"

namespace ssx::online::tricky::game {
// Descriptive names: what a script does to an instance and its node.
enum tMakeDeadType {
    kMakeDead_Remove = 0, // ends its node, and the instance is as it started
    kMakeDead_Expire = 1,
    kMakeDead_Dead = 2, // out of use for good (cDeadNode)
    kMakeDead_DeadAndStopped = 3,
    kMakeDead_Restore = 4, // out of use until its part of the course goes out of use (cRestoreNode)
};

struct tMakeNodeData {
    // Descriptive names.
    /* 0x00 */ int CommandType; // a tScriptCommandType
    /* 0x04 */ int CommandSize;
    /* 0x08 */ int Kind; // what to make: an ATYPE_ type, or a tScriptEffect
};

// What a script asks for to take an instance out of the world or put it back.
struct tMakeDeadData : tMakeNodeData {
    /* 0x0C */ int Type; // a tMakeDeadType
};

} // namespace ssx::online::tricky::game

#endif /* OBJECT_COUNTERNODE_H */
