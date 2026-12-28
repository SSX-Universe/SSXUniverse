// Copied from SSX 3 (the decomp's src/camera/cameracontroller.h).
#ifndef CAMERA_CAMERACONTROLLER_H
#define CAMERA_CAMERACONTROLLER_H

#include "common.h"
#include "camera/cameratarget.h"
#include "camera/cameraalgorithms.h"
#include "camera/cameraalgolist.h"
#include "camera/camera.h"

namespace ssx::online::ssx3::game {

class cCamera;

// Names from the PSP build.
enum eCamBlendType {
    CAMERA_BLEND_NORMAL = 0,
    CAMERA_BLEND_LOCK_ON_TARGET = 1,
};

// Base of the camera controllers. Only the members used by decompiled code are declared.
class cInput;

class cCameraController {
public:
    cCameraController(cCamera* camera);
    virtual ~cCameraController();
    virtual void update() {} // PSP name (empty on the base)
    virtual void snap(int);
    virtual void snapCurrent();

    eCamControllerType getType() { return Type; }
    eCamBlendType getBlendType() { return BlendType; }
    cCameraAlgoList* getAlgorithmList() { return AlgorithmList; }
    void setInput(cInput* input) { Input = input; }
    void clearAlgorithms();

    /* 0x00 */ eCamControllerType Type;
    /* 0x04 */ eCamBlendType BlendType;
    /* 0x08 */ cCameraAlgoList* AlgorithmList;
    /* 0x0C */ cInput* Input;
    /* 0x10 */ cCamera* Camera;
    /* 0x14 */ // vtable pointer
};

// Controller for the chase camera.
class cCTAction;

// What the chase camera controller last switched to, and why. Size 0x14.
struct tCameraSwitchRecord {
    /* 0x00 */ eCamAlgoType PlayerChoiceType;
    /* 0x04 */ eCamAlgoType VolumeType;
    /* 0x08 */ eCamAlgoType LatestReplayType;
    /* 0x0C */ unsigned int IsInVolume : 1;
    /* 0x0C */ unsigned int IsInReplay : 1;
    /* 0x0C */ unsigned int IsSlow : 1;
    /* 0x10 */ cCTAction* TriggerAction;
};

class cChaseCameraController : public cCameraController {
public:
    cChaseCameraController(int viewIndex, cCamera* camera);
    virtual ~cChaseCameraController();
    virtual void update();
    static eCamAlgoType getPreferredChaseAlgorithm() { return CAMERA_ALGORITHM_CHASE_DEFAULT_3; }
    // The player's own choice of algorithm for each view (small data).
    static eCamAlgoType persistentPlayerChoiceType[4]; // ONLINE: four views
    void switchCamera_HardReset(int viewIndex);
    eCamAlgoType getLatestAlgoType() { return LatestAlgoType; }
    cRiderCameraTarget* getTarget() { return Target; }
    // PSP names; empty here and in the PSP build.
    void switchCamera_EndInstantReplay() {}
    void switchCamera_InstantReplay(eCamAlgoType type) {}
    void switchCamera_EndScript() {}
    void switchCamera_Script(eCamAlgoType type, float blendTime) {}
    cRider* getRider();
    void setTarget(cRiderCameraTarget* target);
    void switchCamera_Restart();
    void switchCamera_SoftReset();
    void switchCamera_EndRace();
    void switchCamera_EndPostRace();
    void switchCamera_Slow();
    void switchCamera_EndSlow();
    void processInput();
    void switchCamera_Volume(eCamAlgoType type, cCTAction* action, float blendTime);
    void switchCamera_UserChange(eCamAlgoType type);
    void switchCamera_Watching(eCamAlgoType type); // ONLINE
    bool shouldDoExtraGroundTest();
    void createChaseAlgorithmCut(eCamAlgoType type, cCTAction* action);
    void addAlgorithm(cCameraAlgorithm* algorithm, float blendTime);
    void createChaseAlgorithmBlend(eCamAlgoType type, cCTAction* action, float blendTime);

    /* 0x18 */ eCamAlgoType LatestAlgoType;
    /* 0x1C */ eCamAlgoType PreferredChaseAlgoLastFrame;
    /* 0x20 */ cRiderCameraTarget* Target;
    /* 0x24 */ tCameraSwitchRecord CamSwitchRecord;
    /* 0x38 */ float TimeSinceLastSuggestedVolumeTrigger;
    /* 0x3C */ bool GoingSlow;
    /* 0x40 */ int NumFramesSlowGround;
};

} // namespace ssx::online::ssx3::game

#endif /* CAMERA_CAMERACONTROLLER_H */
