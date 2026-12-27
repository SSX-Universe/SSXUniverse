// Copied from SSX (2000)'s decomp (camera/camregion.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_CAMERA_CAMREGION_H
#define RIDE1_CAMERA_CAMREGION_H

#include "riding.h"
#include "camera/camera.h"

namespace ssx::online::ssx1::ride {
// The regions of the course that have cameras of their own. Descriptive file name.

// A region's record in a camera file (descriptive name). The on and off switches and the scripts have EA's names. Its
// first part is laid out as a camera's position half, of which only the place is used: the middle of the region.
struct tCamRegionData {
    /* 0x000 */ tCamData Place;
    /* 0x11C */ char EnterScript[15]; // the camera scripts that start when the target comes in,
    /* 0x12B */ char ExitScript[15]; // goes out
    /* 0x13A */ char InsideScript[15]; // and while it is inside
    /* 0x14C */ float Radius;
    /* 0x150 */ int Target; // an index into cBxCamera's targets ("Primary_Ref")
    /* 0x154 */ int ExitOnOff; // which of the three scripts it has
    /* 0x158 */ int EnterOnOff;
    /* 0x15C */ int InsideOnOff;
    /* 0x160 */ int GameplayOnOff;    // works in the race
    /* 0x164 */ int ReplayOnOff;      // works in a replay
    /* 0x168 */ int AfterFinishOnOff; // only for a rider who has finished
    /* 0x16C */ int NotFinalLapOnOff; // not in the last lap
    /* 0x170 */ int IsCylinder; // a sphere if not
    /* 0x174 */ float Length; // the cylinder's
    /* 0x178 */ float Yaw; // its turn about z
    /* 0x17C */ float Pitch; // and about y (EA's word is "Roll")
    /* 0x180 */ int IsForJump; // "InAir": only while the rider is in the air
    /* 0x184 */ float LandDistance; // "AirDist": and is to land at least this far away
    /* 0x188 */ int IsForWipeout; // "InCrash": only while the rider is down
    /* 0x18C */ int StageArea; // the stage area the position is relative to, 0 for none; nothing reads it
};

// What CamRegion::check asks for (descriptive names).
enum tCamRegionEvent { kCamRegion_Enter = 0, kCamRegion_Exit = 1, kCamRegion_Inside = 2 };

// SSX Tricky's CamRegion.
class CamRegion : public cOfflineObject {
public:
    CamRegion(const char* name, void** file, void** fallback);
    CamRegion(tCamRegionData* data) { Data = data; } // over a record already found
    int isInState(tCamTarget* targets);
    int isTargetInside(tCamTarget* targets);
    int check(tCamTarget* targets, tCamTarget* others, int kind);

    /* 0x4 */ tCamRegionData* Data;
};
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_CAMERA_CAMREGION_H */
