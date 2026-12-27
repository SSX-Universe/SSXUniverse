// Copied from SSX (2000)'s decomp (camera/camregion.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderstate.h"
#include "camera/camregion.h"
#include "math/matrix3.h"
#include "camera/bxcamera.h"
#include "ai/boarderhandler.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// An inline function: with the length written in place, GCC makes a 0 or 1 of the comparison first.
static inline float distance(const t3Vector& a, const t3Vector& b) { return ~(a - b); }

// SSX Tricky's CamRegion. Descriptive file name (the real one isn't known).
CamRegion::CamRegion(const char* name, void** file, void** fallback)
{
    Data = static_cast<tCamRegionData*>(find(name, file, fallback, kCamRecord_Region));
}

// Whether the region's target is in the state the region is for.
int CamRegion::isInState(tCamTarget* targets)
{
    if (Data->IsForJump) {
        cBoarder* boarder = targets[Data->Target].Boarder;
        if (boarder) {
            cAirPredictor* landing = &boarder->AirPredictor;
            if (landing->AirTimeLeft > 0.33f &&
                distance(reinterpret_cast<const t3Vector&>(landing->GuessLandPosition),
                         targets[Data->Target].Position) >= Data->LandDistance) {
                return 1;
            }
        }
    } else if (Data->IsForWipeout) {
        cBoarder* boarder = targets[Data->Target].Boarder;
        if (boarder && (boarder->MotionState == MS_Wipeout || boarder->MotionState == MS_WipeoutRecover)) {
            return 1;
        }
    } else {
        return 1;
    }
    return 0;
}

// Whether the region's target is inside it, and in the state it is for.
int CamRegion::isTargetInside(tCamTarget* targets)
{
    
    t3Vector position;
    position.Vector.X = Data->Place.OwnValues.X;
    position.Vector.Y = Data->Place.OwnValues.Y;
    position.Vector.Z = Data->Place.OwnValues.Z;
    if (Data->IsCylinder) {
        t3Vector offset = position - targets[Data->Target].Position;
        float half = Data->Length * 0.5f;
        float limit = half;
        if (limit < Data->Radius) {
            limit = Data->Radius;
        }
        if (!(EA::Math::fAbs(offset.Vector.X) <= limit) || !(EA::Math::fAbs(offset.Vector.Y) <= limit) ||
            !(EA::Math::fAbs(offset.Vector.Z) <= limit)) {
            return 0;
        }
        t3Matrix rotation;
        rotation.setIdentity();
        rotation.rotate(t3Vector(0.0f, 0.0f, 1.0f), Data->Yaw);
        rotation.rotate(t3Vector(0.0f, 1.0f, 0.0f), Data->Pitch);
        t3Vector axis = rotation * t3Vector(half, 0.0f, 0.0f);
        float amount =
            (offset.Vector.X * axis.Vector.X + offset.Vector.Y * axis.Vector.Y + offset.Vector.Z * axis.Vector.Z) /
            (half * half);
        if (!(EA::Math::fAbs(amount) <= 1.0f)) {
            return 0;
        }
        offset = offset - t3Vector(amount * axis.Vector.X, amount * axis.Vector.Y, amount * axis.Vector.Z);
        if (!(EA::Math::fAbs(offset.Vector.X) <= Data->Radius) || !(EA::Math::fAbs(offset.Vector.Y) <= Data->Radius) ||
            !(EA::Math::fAbs(offset.Vector.Z) <= Data->Radius)) {
            return 0;
        }
        if (~offset < Data->Radius) {
            return isInState(targets);
        }
    } else {
        t3Vector offset = position - targets[Data->Target].Position;
        if (!(EA::Math::fAbs(offset.Vector.X) <= Data->Radius) || !(EA::Math::fAbs(offset.Vector.Y) <= Data->Radius) ||
            !(EA::Math::fAbs(offset.Vector.Z) <= Data->Radius)) {
            return 0;
        }
        if (~offset < Data->Radius) {
            return isInState(targets);
        }
    }
    return 0;
}

// By kind: 0 when the target has come into the region, 1 when it has left it and 2 while it is inside. others are the
// targets a frame ago.
int CamRegion::check(tCamTarget* targets, tCamTarget* others, int kind)
{
    if (kind == kCamRegion_Enter) {
        if (isTargetInside(targets) && !isTargetInside(others)) {
            return 1;
        }
    } else if (kind == kCamRegion_Exit) {
        if (isTargetInside(others) && !isTargetInside(targets)) {
            return 1;
        }
    } else if (kind == kCamRegion_Inside) {
        return isTargetInside(targets);
    }
    return 0;
}

// No C++: this file's copy of ~cOfflineObject, whose name another address has, so the compiled one can't be paired with it.
// compiled as: _$_14cOfflineObject

// This file's out-of-line copy of the dot product of two vectors.
float camRegionDot(const float* a, const float* b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

} // namespace ssx::online::ssx1::ride
