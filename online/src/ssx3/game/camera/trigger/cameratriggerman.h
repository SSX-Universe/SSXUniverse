// Copied from SSX 3 (the decomp's src/camera/trigger/cameratriggerman.h, cameratriggerlist.h and cameratriggervolumes.h),
// cut down to what the courses' zones use during play: they switch between the cameras that follow a rider.
#pragma once

#include "common.h"
#include "vector.h"

#include <vector>

namespace ssx::online::ssx3::game {

class cRider;

// The cameras a switch action can ask for (PSP enum).
enum eCTSwitchType {
    eCTSwitchMid = 0,
    eCTSwitchNear = 1,
    eCTSwitchFar = 2,
    eCTSwitchHalfPipe = 3,
    eCTSwitchIdle = 4,
    eCTSwitchTight = 5,
    eCTSwitchSlopeStyle = 6,
    eCTSwitchFirstPerson = 7,
    eCTSwitchTricky = 8,
    eCTSwitchMidLeft = 9,
    eCTSwitchMidRight = 10,
    eCTSwitchManual = 11,
    eCTSwitchMidFOV = 12,
    eCTSwitchLazy = 13,
    eCTSwitchStubborn = 14,
    eCTSwitchVeryFar = 15,
    eCTSwitchBootLeft = 16,
    eCTSwitchBootRight = 17,
    eCTSwitchDirection_N = 18,
    eCTSwitchDirection_NW = 19,
    eCTSwitchDirection_W = 20,
    eCTSwitchDirection_SW = 21,
    eCTSwitchDirection_S = 22,
    eCTSwitchDirection_SE = 23,
    eCTSwitchDirection_E = 24,
    eCTSwitchDirection_NE = 25,
    eCTSwitchPaulStubborn = 26,
    eCTSwitchLarryStubborn = 27,
    eCTSwitchDynamicLarryStubborn = 28,
    eCTSwitchDynamicPaulStubborn = 29,
    eCTSwitchDynamicStubborn = 30,
    eCTSwitchHighStubborn = 31,
    eCTSwitchLookBack = 32,
    eCTSwitchMatrix = 33,
    eCTSwitchRelativeFront = 34,
    eCTSwitchRelativeFrontLeft = 35,
    eCTSwitchRelativeLeft = 36,
    eCTSwitchRelativeRearLeft = 37,
    eCTSwitchRelativeRear = 38,
    eCTSwitchRelativeRearRight = 39,
    eCTSwitchRelativeRight = 40,
    eCTSwitchRelativeFrontRight = 41,
    eCTSwitchPreferred = 42,
    eCTSwitchCustom = 43,
    eCTSwitchARA1 = 44,
    eCTSwitchASS1 = 45,
    eCTSwitchABA1 = 46,
    eCTSwitchABC1 = 47,
    eCTSwitchBRA2 = 48,
    eCTSwitchBHP1 = 49,
    eCTSwitchCRA3 = 50,
    eCTSwitchCHP2 = 51,
    eCTSwitchCBA2 = 52,
    eCTSwitchDRA4 = 53,
    eCTSwitchDBC2 = 54,
    eCTSwitchDSS2 = 55,
    eCTSwitchERA5 = 56,
    eCTSwitchESS3 = 57,
    eCTSwitchEBA3 = 58,
    eCTSwitchEHP3 = 59,
    eCTSwitchEBC3 = 60,
    eCTSwitchDEFAULT_1 = 61,
    eCTSwitchDEFAULT_2 = 62,
    eCTSwitchDEFAULT_3 = 63,
    eCTSwitchDEFAULT_4 = 64,
    eCTSwitchDEFAULT_5 = 65,
    eCTSwitchSAFE_LOW = 66,
    eCTSwitchSAFE_HIGH = 67,
    eCTSwitchSPOKE = 68,
    eCTSwitchSUPERPIPE = 69,
    eCTSwitchPOST_RACE_1 = 70,
    eCTSwitchPOST_RACE_2 = 71,
    eCTSwitchPOST_RACE_3 = 72,
    eCTSwitchPOST_RACE_4 = 73,
    eCTSwitchPOST_RACE_5 = 74,
    eCTSwitchPOST_RACE_6 = 75,
};

enum eCTVolumeType {
    eCTVolumeEllipse = 0,
    eCTVolumeBox = 1,
};

// ONLINE: the game's two kinds of volume in one, and so is its action that switches the camera.
class cCTVolume {
public:
    bool containsPoint(const t4Vector& point) const;

    eCTVolumeType Type;
    t3Vector Pos;
    t3Vector Scale;
    float Heading;
    float Pitch;
    float Roll;
};

class cCTAction {
public:
    bool None; // nothing happens
    int SwitchType; // the PSP's eCTSwitchType
    float BlendTime;
};

// A camera trigger: a volume that switches camera actions when a rider enters or leaves it.
struct tCameraTrigger {
    unsigned int TriggerID;
    cCTVolume Volume;
    cCTAction EnterAction;
    cCTAction ExitAction;
};

// The camera triggers a rider is inside, newest on top.
class cCameraTriggerStack {
public:
    cCameraTriggerStack(); // PSP name
    void init();
    // Pushes a trigger the rider entered (PSP name).
    void recordEnter(unsigned int id);
    // Takes out a trigger the rider left. With triggers left, *haveNext says whether the new top differs from the
    // last one entered and *next is that top; returns true when the stack is now empty (PSP name).
    bool recordExitGetNext(unsigned int id, bool* haveNext, unsigned int* next);

    /* 0x0 */ unsigned int NumTriggers;
    /* 0x4 */ unsigned int LastEnterPlayed;
    /* 0x8 */ std::vector<unsigned int> TriggerIDStack; // ONLINE: as many as there are
};

class cCameraTriggerMan {
public:
    void checkCollisions(cRider& rider); // PSP name
    static void doTriggerAction(const cCTAction& action, int view); // PSP name; ONLINE: by the view, not its rider

    const std::vector<tCameraTrigger>* Triggers = 0; // ONLINE: the course's
    // ONLINE: each view has its own, as each may follow anybody.
    struct tView {
        const cRider* Followed = 0; // whom the camera follows, once that isn't who has the view
        std::vector<unsigned int> Active; // the places in Triggers of those the rider is in, newest first
        cCameraTriggerStack CameraTriggerStack;
    };
    tView Views[4];
    void checkCollisions(cRider& rider, int view);
};

} // namespace ssx::online::ssx3::game
