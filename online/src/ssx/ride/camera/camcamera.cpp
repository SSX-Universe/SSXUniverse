// Copied from SSX (2000)'s decomp (camera/camcamera.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "camera/camera.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// SSX Tricky's CamCamera (the camera of a name). Descriptive file name (the real one isn't known).
CamCamera::CamCamera(const char* name, void** file, void** fallback)
{
    Data = static_cast<tCamDataPair*>(find(name, file, fallback, kCamRecord_Camera));
    if (!Data) { // ONLINE: a course's file may name one that isn't there
        static tCamDataPair none;
        none = {};
        none.OwnValues.FollowsTarget = none.OwnValues.StaysBehind = none.OwnValues.TurnsWithTarget = kCamTrue;
        none.OwnValues.Bone = -1, none.OwnValues.Distance = 500.0f, none.OwnValues.Pitch = -0.2f;
        none.OwnValues.DownhillDivisor = none.OwnValues.UphillDivisor = 1.0f;
        none.Look.OwnValues.LooksAtTarget = 1, none.Look.OwnValues.Bone = 0;
        none.Look.OwnValues.FieldOfView = 1.4f, none.Look.OwnValues.TurnFrames = 10.0f, none.Look.OwnValues.LeanDivisor = 1.0f;
        none.NearPlane = 10.0f;
        Data = &none;
    }
}

// The half that says where the camera is.
tCamData* CamCamera::getPosition()
{
    tCamDataPair* data = Data;
    return data;
}

// The half that says where the camera looks.
tCamLook* CamCamera::getLook()
{
    tCamLook* look = &Data->Look;
    return look;
}

} // namespace ssx::online::ssx1::ride
