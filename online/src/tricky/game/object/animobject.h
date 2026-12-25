// Copied from SSX Tricky's decomp (object/animobject.h): changed only to run in SSX Online (// ONLINE:); what a script asks for only.
#ifndef OBJECT_ANIMOBJECT_H
#define OBJECT_ANIMOBJECT_H

#include "object/counternode.h"

namespace ssx::online::tricky::game {
// Descriptive names: what an animated object does when its animation ends.
enum tAnimObjectType {
    kAnimObject_Once = 0,
    kAnimObject_Again = 1,
    kAnimObject_BackAndForth = 2,
};

// Descriptive name: the value of tAnimObjectData::Dir for playing backwards; with any other the animation plays forwards.
enum { kAnimDir_Backwards = 4 };

// What a script asks for to animate an object.
struct tAnimObjectData : tMakeNodeData {
    /* 0x0C */ int Type; // a tAnimObjectType
    /* 0x10 */ float FromTime; // times are in 30ths of a second, below zero for the animation's own
    /* 0x14 */ float ToTime;
    /* 0x18 */ float Speed;
    /* 0x1C */ float SpeedRange;
    /* 0x20 */ float ScriptInterval; // the seconds between two runs of the instance's script
    /* 0x24 */ int RandomStart; // whether it starts at a random time
    /* 0x28 */ int Dir; // kAnimDir_Backwards or anything else
};

// The same for a combo node.
struct tAnimComboData : tAnimObjectData {
    /* 0x2C */ float StartTime;
    /* 0x30 */ float EndTime;
    /* 0x34 */ float ComboSpeed;
    // 0 to go on with the first animation, below zero to stay at the last frame, above it to stop where the first one was.
    /* 0x38 */ int StopAtEnd;
};

// The same for a texture flip node.
struct tAnimTexFlipData : tAnimObjectData {
    /* 0x2C */ int StartTexture; // below zero for a random one, -2 for a random one at each flip
    /* 0x30 */ float FlipSpeed;  // flips a second
};

} // namespace ssx::online::tricky::game

#endif /* OBJECT_ANIMOBJECT_H */
