// Copied from SSX Tricky's decomp (object/railmannode.h): changed only to run in SSX Online (// ONLINE:); the rails' flags and what a script asks for only.
#ifndef OBJECT_RAILMANNODE_H
#define OBJECT_RAILMANNODE_H

#include "object/counternode.h"

namespace ssx::online::tricky::game {
// Descriptive names: bits of tSplineRecord::m_iFlags. The high half is what a rail starts with.
enum tRailFlags { RAIL_ON = 0x1 }; // it can be ridden
enum { RAIL_START_SHIFT = 16, RAIL_START_FLAGS = 0xFFFF0000 };

struct tMakeUVScrollData : tMakeNodeData {
    /* 0x0C */ int Type; // a tUVScrollType
    /* 0x10 */ float ScrollU;
    /* 0x14 */ float ScrollV;
    /* 0x18 */ float TimeOn;
    /* 0x1C */ float TimeOff;
    /* 0x20 */ float Life; // seconds
};

// Descriptive names: how a texture scrolls.
enum tUVScrollType {
    kUVScroll_Smooth = 1, // back and forth, speeding up and slowing down
    kUVScroll_BackAndForth = 2, // it turns round each time; any other type goes on the same way
};

// Descriptive names: when the next texture comes.
enum tTexFlipType {
    kTexFlip_Even = 0, // after the same time each
    kTexFlip_Wait = 1, // after a random time; goes on as a flicker
    kTexFlip_Flicker = 2, // after six frames; goes on as a wait
};

// What a script asks for to make a texture flip node.
struct tMakeTexFlipData : tMakeNodeData {
    /* 0x0C */ int StartId; // below zero for a random one; -2 to pick them all at random
    /* 0x10 */ int Dir;
    /* 0x14 */ float Speed; // textures a second
    /* 0x18 */ float Life; // seconds
    /* 0x1C */ int Type; // a tTexFlipType
};

struct tMakeUVScrollTexFlipData : tMakeUVScrollData {
    /* 0x24 */ int StartId; // below zero for a random one; -2 to pick them all at random
    /* 0x28 */ float FlipSpeed; // textures a second
    /* 0x2C */ int FlipType;
    /* 0x30 */ int FlipDir;
};

} // namespace ssx::online::tricky::game

#endif /* OBJECT_RAILMANNODE_H */
