// Copied from SSX 3 (the decomp's src/intersect/intersectinfo.h).
#ifndef INTERSECT_INTERSECTINFO_H
#define INTERSECT_INTERSECTINFO_H

#include "common.h"
#include "vector.h"
#include "outside.h"
#include "util/surfprop.h"

namespace ssx::online::ssx3::game {

class bxSphereTree;
struct tInstanceRecord;
struct tPatchRecord;
struct tSplineRecord;

// Where and how something hit the world (PSP names and layout). Size 0x80.
// A collision's contact (PSP layout). Size 0x40.
struct tCollideInfo {
    /* 0x00 */ t4Vector Pos;
    /* 0x10 */ t4Vector Direct;
    /* 0x20 */ t4Vector Reflect;
    /* 0x30 */ float Vel;
};

// What an intersection hit (PSP names).
enum tHitType {
    kHITTYPE_TERRAIN = 0,
    kHITTYPE_MODEL = 1,
    kHITTYPE_NONE = 2,
};

struct tIntersectInfo {
    /* 0x00 */ t4Vector Ipos;
    /* 0x10 */ t4Vector Inorm;
    /* 0x20 */ t4Vector Ivel;
    /* 0x30 */ t4Vector Iangvel;
    /* 0x40 */ float Iparam;
    /* 0x44 */ int HitType; // tHitType in the PSP build
    /* 0x48 */ bxSphereTree* SphTree;
    /* 0x4C */ int Stype; // eSurfaceType
    /* 0x50 */ tInstanceRecord* Inst;
    /* 0x54 */ tPatchRecord* Patch;
    /* 0x58 */ tSplineRecord* Spline;
    /* 0x5C */ int Mesh;
    /* 0x60 */ int Face;
    /* 0x64 */ int Seg;
    /* 0x68 */ float T;
    /* 0x6C */ float u;
    /* 0x70 */ float v;

    tIntersectInfo()
    {
    }

    // The surface flags of the patch that was hit (PSP name; the PSP asserts Patch first).
    short getPatchFlags() { return Patch->m_sSurfaceFlags; }

    // Whether a patch with these surface flags resets the rider (PSP name; flag 2).
    static bool isPatchResetSurface(short flags) { return (flags & 2) > 0; }
    // Whether a patch with these surface flags turns a landing rider to meet it (PSP name; flag 8).
    static bool isPatchOrientableSurface(short flags) { return (flags & 8) > 0; }
    // Whether a patch with these surface flags boosts the rider (PSP name; flag 0x10).
    static bool isPatchBoostSurface(short flags) { return (flags & 0x10) > 0; }
    // Whether a patch with these surface flags is a halfpipe peak (PSP name; flag 0x20).
    static bool isPatchHalfpipePeak(short flags) { return (flags & 0x20) > 0; }

    // PSP name.
    void Init()
    {
        Patch = 0;
        Inst = 0;
        Spline = 0;
        Mesh = -1;
        Face = -1;
        Seg = -1;
        HitType = kHITTYPE_NONE;
        Stype = -1;
        Ivel = t4Vector::Zero;
        Iangvel = t4Vector::Zero;
        T = 0.0f;
        u = 0.0f;
        v = 0.0f;
    }
};

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_INTERSECTINFO_H */
