// Copied from SSX Tricky's copy in SSX Online (intersect/intersectinfo.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_INTERSECT_INTERSECTINFO_H
#define RIDE1_INTERSECT_INTERSECTINFO_H

#include "riding.h"
#include "math/vector.h"

namespace ssx::online::ssx1::ride {
// ONLINE: what a rider asks of something on the course (object/instancerecord.h and tInstanceScripts), whoever's course it is.
struct tInstanceRecord {
    int Solid; // which of the course's solid things (online::Ground)
    float Mass; // 0 for something that only bumps
    float Elasticity;
    bool IsSolid;  // INST_SOLID: it is in the way
    bool Rebounds; // cBxTypeObjNode::shouldRebound: it throws back who hits it, and isn't thrown off itself
};

// A hit: a rider, a roller or a rider's falling body meets another one, the ground or an instance.
struct tCollideInfo {
    /* 0x00 */ t4Vector Pos;
    /* 0x10 */ t4Vector Direct; // the way it was moving; the normal again for cControllerNode::bump and a fall on the ground
    /* 0x20 */ t4Vector Reflect; // the normal of what was hit; between two riders, the direction to the other one
    /* 0x30 */ float Vel; // the speed: all of it or the part along the normal, which can be negative
};

// What a test hit. Descriptive name: ANIMATED.
enum eHitType {
    kHITTYPE_TERRAIN = 0, // the terrain, or an instance with a surface type
    kHITTYPE_MODEL = 1, // an instance without a surface type
    kHITTYPE_ANIMATED = 2, // an animated mesh with a surface type
    kHITTYPE_NONE = 3
};

// What an intersection hit.
struct tIntersectInfo {
    /* 0x00 */ eHitType HitType;
    /* 0x10 */ t4Vector Ipos;
    /* 0x20 */ t4Vector Inorm;
    /* 0x34 */ int Stype; // the surface type
    /* 0x38 */ tInstanceRecord* Inst;
    float Reach = 0.0f; // ONLINE: of one of SSX 3's rails, how far from the board that game lets it be (CourseRail::reach, cm)
};

} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_INTERSECT_INTERSECTINFO_H */
