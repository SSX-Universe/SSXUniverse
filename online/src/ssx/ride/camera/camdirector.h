// Copied from SSX (2000)'s decomp (camera/camdirector.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_CAMERA_CAMDIRECTOR_H
#define RIDE1_CAMERA_CAMDIRECTOR_H

#include "riding.h"
#include "camera/camera.h"

namespace ssx::online::ssx1::ride {
// The camera scripts ("Director" in the camera files). Descriptive file name.

// What a cue of a camera script does. The names are EA's words in data/camera/*.cam, matched by the scripts that the
// compiled files have, too; those with a note were not found in both.
enum tCamCueType {
    kCamCue_Cut = 0,
    kCamCue_Blend = 1,
    kCamCue_PoleBlendNear = 2, // turns the pole of the first camera to that of the second, the short way
    kCamCue_PoleBlendFar = 3, // the long way round
    kCamCue_Path = 4,
    kCamCue_ChaseNear = 5,
    kCamCue_ChaseFar = 6, // by what it does
    kCamCue_Wait = 7,
    kCamCue_LockCam = 8, // by what it does: a pause leaves the camera alone
    kCamCue_UnlockCam = 9, // the same
    kCamCue_Goto = 10, // another script, by chance
    kCamCue_Gosub = 11, // another script, and back
    kCamCue_Pause = 12,
    kCamCue_Snap = 13, // by what it does
    kCamCue_PlayScene = 14,
    kCamCue_StopScene = 15,
    kCamCue_EndSpeech = 17, // a descriptive name, after the next one
    kCamCue_BeginSpeech = 18, // starts the ambience before the race
    kCamCue_UnusedValue = 22, // descriptive name: sets a value that nothing reads
    kCamCue_Crossfade = 23,
    kCamCue_LoopDLoopOn = 24, // the camera leans all the way with the rider
    kCamCue_LoopDLoopOff = 25,
    kCamCue_ExitOnFinalLap = 27, // by what it does
    kCamCue_DisableRegions = 30,
    kCamCue_WaitForActor1 = 31,
    kCamCue_ExitWithoutSnap = 32
    // 16, 19 to 21, 26, 28 and 29 do nothing; "LoadStartAnis", "LoadGameAnis" and "DebugPrint" are among them.
};

// One step of a camera script (descriptive names).
struct tCamDirectorCue {
    /* 0x00 */ char Name[16]; // of a camera, a script, a path or a scene
    /* 0x10 */ int Type; // tCamCueType
    /* 0x14 */ int EaseMode; // tCamEase
    /* 0x18 */ float Speed; // along a path, in centimetres a second
    /* 0x1C */ float Chance; // of kCamCue_Goto, in percent
    /* 0x20 */ float Start; // in seconds from the script's start
    /* 0x24 */ float End;
};
struct tCamDirectorData {
    /* 0x000 */ tCamDirectorCue Cues[20];
    /* 0x320 */ int Count;
};

// The camera script of a name (RTTI name in SSX Tricky).
class CamDirector : public cOfflineObject {
public:
    CamDirector(const char* name, void** file, void** fallback);

    /* 0x4 */ tCamDirectorData* Data;
};
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_CAMERA_CAMDIRECTOR_H */
