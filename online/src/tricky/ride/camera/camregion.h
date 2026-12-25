// Copied from SSX Tricky's decomp (camera/camregion.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_CAMERA_CAMREGION_H
#define RIDE_CAMERA_CAMREGION_H

#include "riding.h"
#include "camera/camera.h"

namespace ssx::online::tricky::ride {
// The regions of the course that have cameras of their own. Descriptive file name.
// A region of the camera file (descriptive name): the cameras for its ways in, and which riders it takes.
struct tCamRegionData : tCamData {
    /* 0x120 */ char EnterScript[15];
    /* 0x12F */ char LeaveScript[15];
    /* 0x13E */ char InsideScript[15];
    /* 0x150 */ float Radius;
    /* 0x154 */ int Target; // an index into cBxCamera's targets
    /* 0x158 */ int HasLeaveScript;
    /* 0x15C */ int HasEnterScript;
    /* 0x160 */ int HasInsideScript;
    /* 0x164 */ int IsForRiding;
    /* 0x168 */ int IsForDemo; // for the replay camera's demo mode
    /* 0x16C */ int IsAfterFinish; // only for a rider who has finished
    /* 0x170 */ short NeedsLapsLeft; // only for a rider with laps left
    /* 0x172 */ short NeedsTrick; // whether it only counts while the rider holds a trick
    /* 0x174 */ int IsCylinder; // a sphere if not
    /* 0x178 */ float Length;
    /* 0x17C */ float Yaw;
    /* 0x180 */ float Pitch;
    /* 0x184 */ int IsForJump; // only for a rider in the air
    /* 0x188 */ float LandDistance; // how far off the landing has to be then
    /* 0x18C */ int IsForWipeout;
    /* 0x190 */ int StageArea; // what the position is relative to, a tCamStageArea
};

// What CamRegion::check asks for (our names).
enum tCamRegionCheck {
    kCamRegion_Entered,
    kCamRegion_Left,
    kCamRegion_Inside,
};

// A region of a name, or of a record.
class CamRegion : public cOfflineObject {
public:
    CamRegion(const char* name);
    CamRegion(tCamRegionData* data) { Data = data; }
    // Descriptive names.
    bool isForRiding() { return Data->IsForRiding; }
    bool isForDemo() { return Data->IsForDemo; }
    bool isAfterFinish() { return Data->IsAfterFinish; }
    // Descriptive name: whether the region's target is in the state the region is for.
    int isInState(tCamTarget* targets);
    // Descriptive name: whether the region's target is inside it, and in the state it is for.
    int isInside(tCamTarget* targets);
    // Descriptive name: whether the target has come into the region, has left it or is inside, by the kind asked for.
    int check(tCamTarget* targets, tCamTarget* lastTargets, int kind);
    void func_00171ED8(); // calls an empty function; no caller found

    /* 0x4 */ tCamRegionData* Data;
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_CAMERA_CAMREGION_H */
