// Copied from SSX Tricky's decomp (camera/camregion.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "camera/camera.h"
#include "camera/camfile.h"
#include "camera/camregion.h"
#include "math/eamath.h"
#include "math/matrix3.h"
#include "ai/boarder.h"
#include "ai/boarderhandler.h"

namespace ssx::online::tricky::ride {
CamRegion::CamRegion(const char* name)
{
    Data = static_cast<tCamRegionData*>(find(name, kCamFile_Region));
}

// Descriptive name.
static inline float distance(const t3Vector& a, const t3Vector& b) { return ~(a - b); }

int CamRegion::isInState(tCamTarget* targets)
{
    if (Data->IsForJump) {
        cBoarder* boarder = targets[Data->Target].Boarder;
        if (boarder && boarder->AirPredictor.AirTimeLeft > 0.33f) {
            if (distance(asVector3(boarder->AirPredictor.GuessLandPosition),
                targets[Data->Target].Position) >= Data->LandDistance) {
                return 1;
            }
        }
    } else if (Data->IsForWipeout) {
        cBoarder* boarder = targets[Data->Target].Boarder;
        if (boarder && (boarder->getMotionState() == MS_Wipeout || boarder->getMotionState() == MS_WipeoutRecover)) {
            return 1;
        }
    } else {
        return 1;
    }
    return 0;
}

int CamRegion::isInside(tCamTarget* targets)
{
    t3Vector position;
    position.x() = Data->OwnValues.X;
    position.y() = Data->OwnValues.Y;
    position.z() = Data->OwnValues.Z;
    float turn = 0.0f;
    if (Data->StageArea) {
        t4Vector moved(position.Vector.X, position.Vector.Y, position.Vector.Z, 0.0f);
        if (stageAreaToWorld(Data->StageArea, &moved, &turn)) {
            position = asVector3(moved);
        }
    }
    if (Data->IsCylinder) {
        t3Vector offset = position - targets[Data->Target].Position;
        float half = Data->Length * 0.5f;
        float limit = half;
        if (limit < Data->Radius) {
            limit = Data->Radius;
        }
        if (!(EA::Math::fAbs(offset.x()) <= limit) || !(EA::Math::fAbs(offset.y()) <= limit) ||
            !(EA::Math::fAbs(offset.z()) <= limit)) {
            return 0;
        }
        float angle = Data->Yaw;
        if (Data->StageArea) {
            angle = angleDifference(angle + turn, 0.0f);
        }
        t3Matrix rotation = t3Matrix::Identity;
        rotation.rotate(t3Vector(0.0f, 0.0f, 1.0f), angle);
        rotation.rotate(t3Vector(0.0f, 1.0f, 0.0f), Data->Pitch);
        t3Vector axis = rotation * t3Vector(half, 0.0f, 0.0f);
        float amount =
            (offset.Vector.X * axis.Vector.X + offset.Vector.Y * axis.Vector.Y + offset.Vector.Z * axis.Vector.Z) /
            (half * half);
        if (!(EA::Math::fAbs(amount) <= 1.0f)) {
            return 0;
        }
        offset = offset - amount * axis;
        if (~offset < Data->Radius) {
            return isInState(targets);
        }
    } else {
        t3Vector offset = position - targets[Data->Target].Position;
        if (!(EA::Math::fAbs(offset.x()) <= Data->Radius) || !(EA::Math::fAbs(offset.y()) <= Data->Radius) ||
            !(EA::Math::fAbs(offset.z()) <= Data->Radius)) {
            return 0;
        }
        if (~offset < Data->Radius) {
            return isInState(targets);
        }
    }
    return 0;
}

// kind is a tCamRegionCheck; lastTargets are the targets a frame ago.
int CamRegion::check(tCamTarget* targets, tCamTarget* lastTargets, int kind)
{
    if (kind == kCamRegion_Entered) {
        if (isInside(targets) && !isInside(lastTargets)) {
            return 1;
        }
    } else if (kind == kCamRegion_Left) {
        if (isInside(lastTargets) && !isInside(targets)) {
            return 1;
        }
    } else if (kind == kCamRegion_Inside) {
        return isInside(targets);
    }
    return 0;
}

void CamRegion::func_00171ED8()
{
    Data->func_001703B8();
}
} // namespace ssx::online::tricky::ride
