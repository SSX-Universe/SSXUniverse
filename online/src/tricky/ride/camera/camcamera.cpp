// Copied from SSX Tricky's decomp (camera/camcamera.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "camera/camera.h"
#include "camera/camfile.h"
#include "ai/boarder.h"
#include "ai/boarderhandler.h"

namespace ssx::online::tricky::ride {
CamCamera::CamCamera(const char* name)
{
    Data = static_cast<tCamDataPair*>(find(name, kCamFile_Camera));
    if (!Data) { // ONLINE: a course's file may name one that isn't there
        static tCamDataPair none;
        none = {};
        none.OwnValues.FollowsTarget = none.OwnValues.StaysBehind = none.OwnValues.TurnsWithTarget = 1;
        none.OwnValues.Bone = kCamFollow_Board, none.OwnValues.Distance = 500.0f, none.OwnValues.Pitch = -0.2f;
        none.Look.OwnValues.LooksAtTarget = 1, none.Look.OwnValues.Bone = kCamLook_Root;
        none.Look.OwnValues.FieldOfView = 1.4f, none.Look.OwnValues.TurnFrames = 10.0f, none.Look.OwnValues.LeanDivisor = 1.0f;
        none.NearPlane = 10.0f;
        Data = &none;
    }
}

tCamData* CamCamera::getPosition()
{
    return Data;
}

tCamLook* CamCamera::getLook()
{
    tCamLook* look = &Data->Look;
    return look;
}

void CamCamera::func_0016DDD0()
{
    Data->func_001703B8();
    Data->Look.func_001730D8();
}
} // namespace ssx::online::tricky::ride
