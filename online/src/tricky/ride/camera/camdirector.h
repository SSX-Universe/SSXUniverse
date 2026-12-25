// Copied from SSX Tricky's decomp (camera/camdirector.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_CAMERA_CAMDIRECTOR_H
#define RIDE_CAMERA_CAMDIRECTOR_H

#include "riding.h"
#include "camera/camera.h"

namespace ssx::online::tricky::ride {
// The camera scripts. Descriptive file name.
// The types of cue, named after what cBxCamera::updateScript does for them (descriptive). The others aren't clear.
enum tCamCueType {
    kCue_Camera = 0x0,
    kCue_Blend = 0x1,
    kCue_BlendValues = 0x2,
    kCue_BlendValuesLongWay = 0x3,
    kCue_Path = 0x4,
    kCue_ChaseNear = 0x5,
    kCue_ChaseFar = 0x6,
    kCue_Hold = 0x7,
    kCue_KeepCamera = 0x8, // a kCue_UseCamera does nothing from here on
    kCue_ReleaseCamera = 0x9,
    kCue_RandomScript = 0xA,
    kCue_CallScript = 0xB,
    kCue_UseCamera = 0xC, // the camera in use, once more
    kCue_Restart = 0xD,
    kCue_StartScene = 0xE,
    kCue_StopScene = 0xF,
    kCue_EndPreraceAmbience = 0x11,
    kCue_StartPreraceAmbience = 0x12,
    kCue_UnusedValue = 0x16, // sets a value that nothing reads
    kCue_Fade = 0x17,
    kCue_LeanFully = 0x18,
    kCue_LeanNormally = 0x19,
    kCue_StopAfterFinish = 0x1B,
    kCue_Blend2 = 0x1C, // the same as kCue_Blend
    kCue_IgnoreRegions = 0x1E,
    kCue_WaitForAnimation = 0x1F,
    kCue_Stop = 0x20,
    kCue_Narrate = 0x21,
    kCue_StopNarrator = 0x22,
    kCue_ScriptByNumber = 0x25,
    kCue_PauseGame = 0x26, // only the cameras go on
    kCue_ResumeGame = 0x27,
    kCue_WaitForNarrator = 0x28,
    kCue_SayNoRelations = 0x29,
    kCue_SayFriends = 0x2A,
    kCue_SayRivals = 0x2B,
};

// How a blend between two cameras speeds up and slows down (descriptive names).
enum tCamEase {
    kCamEase_None,
    kCamEase_In,
    kCamEase_InOut,
    kCamEase_Out,
};

// Who plays an actor of a scene (descriptive names). From FirstCharacter on, the rider with that character.
enum tCamActorKind {
    kCamActor_Player1 = 0,
    kCamActor_Player2 = 10,
    kCamActor_BeforePlayer1 = 11,
    kCamActor_AfterPlayer1 = 12,
    kCamActor_OtherRider = 13,
    kCamActor_FirstCharacter = 14,
};

// One thing a camera script does at its time (descriptive name): what it is depends on Type.
struct tCamDirectorCue {
    /* 0x00 */ char Name[16];
    /* 0x10 */ int Type;
    /* 0x14 */ int EaseMode; // a tCamEase
    /* 0x18 */ float Speed;  // along the path of a kCue_Path
    /* 0x1C */ float Chance; // of a kCue_RandomScript, in percent; also the value of a kCue_UnusedValue
    /* 0x20 */ float Start; // in seconds from the start of the script
    /* 0x24 */ float End;
    /* 0x28 */ int Number;  // of the lines to say or of the script
};

// A camera script (descriptive name).
struct tCamDirectorData {
    /* 0x000 */ tCamDirectorCue Cues[20];
    /* 0x370 */ int Count;
};

// The camera script of a name.
class CamDirector : public cOfflineObject {
public:
    CamDirector(const char* name);

    /* 0x4 */ tCamDirectorData* Data;
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_CAMERA_CAMDIRECTOR_H */
