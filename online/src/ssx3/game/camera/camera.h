// Copied from SSX 3 (the decomp's src/camera/camera.h).
#ifndef CAMERA_CAMERA_H
#define CAMERA_CAMERA_H

#include "common.h"
#include "vector.h"
#include "camera/race/fromfrontchasealgo.h"

namespace ssx::online::ssx3::game {

class cRider;
class cCameraController;

enum eCamShakeType {
    eCST_Avalanche = 0,
    eCST_MinBoost = 1,
    eCST_MedBoost = 2,
    eCST_MaxBoost = 3,
    eCST_Wipeout = 4,
    eCST_Num = 5,
};

// The settings of each shake type. The element type has no known name: of its four floats, [2] scales the
// shake's strength and [3] is its duration.
extern float kCamShakeValues[eCST_Num][4];
// Per shake type, passed to updateCameraShake (PSP name kCamShakeDependsOnDistance).
extern bool kCamShakeDependsOnDistance[eCST_Num];
// Sets kCamShakeValues and kCamShakeDependsOnDistance for every shake type (PSP name; the race chase algorithm's
// cCamShakeValuesTableStaticInitializer calls it).
void InitCamShakeValuesTable();
class cChaseCameraController;

enum eCamControllerType {
    CAMERA_CONTROLLER_GENERIC = 0,
    CAMERA_CONTROLLER_MANUAL = 1,
    CAMERA_CONTROLLER_CHASE = 2,
    CAMERA_CONTROLLER_SCRIPT = 3,
    NUM_CAMERA_CONTROLLERS = 4,
};

// A camera's lens settings and pose. Names and offsets from the PSP build; only the members used by
// decompiled code are declared. Size 0xA0.
class cSimpleCamera : public cZeroed {
public:
    cSimpleCamera();
    void updateCamMat();
    void setPose(const tPose& pose);
    float getFOV();
    float getNear();
    float getFar();
    const t4Matrix& getCamMat();
    const t4Vector& getPosition();
    const tPose& getPose();
    t4Vector& getDirection();
    float getHeading(); // the angle of the lens' forward axis in the ground plane
    float getPitch();
    void setFOV(float view);
    void setMinNear(float nearPlane);
    void setMaxFOV(float maxView);

    void setMaxFar(float maxFar) { MaxFar = maxFar; }
    void setPosition(const t4Vector& position) { Pose.P = position; }
    void setOrientation(const t4Vector& orientation) { Pose.Q = orientation; }

    /* 0x00 */ float View;
    /* 0x04 */ float Near;
    /* 0x08 */ float Far;
    /* 0x0C */ float MaxView;
    /* 0x10 */ float MinNear;
    /* 0x14 */ float MaxFar;
    /* 0x18 */ int ViewIndex;
    /* 0x20 */ tPose Pose;
    /* 0x40 */ t4Matrix CamMat;
    /* 0x80 */ t4Vector Direction;
    /* 0x90 */ // vtable pointer
    virtual ~cSimpleCamera() {}
    virtual void init(float view, float nearPlane, float farPlane, int viewIndex);
    virtual void update();
};

// A view's camera. Same offsets as the PSP build so far. Only the members used by decompiled code are
// declared.
class cCamera : public cSimpleCamera {
public:
    cCamera(int viewIndex);
    virtual ~cCamera();
    // Virtual order from the retail vtable (0x0045B888).
    void init(float view, float nearPlane, float farPlane, int viewIndex, cRider* rider); // ONLINE: the rider is given
    virtual void update();

    const t4Vector& getPosition() const { return Pose.P; }
    void updateCamMat();
    cCameraController* getCurrentController();
    void switchChaseControllerTargetRider(cRider* rider);
    void snapResultAlgorithm();
    void shakeCamera(eCamShakeType type, float intensity, float time);
    void applyCameraShake();
    void avoidGround();
    cChaseCameraController* getChaseController() { return ChaseController; }

    /* 0xA0 */ cCameraController* Controller;
    /* 0xA8 */ cChaseCameraController* ChaseController;
    /* 0xB8 */ char Unknown0B8[0x8];
    /* 0xC0 */ cDEFAULT_3ChaseAlgorithm ResultAlgorithm;
    /* 0x450 */ eCamShakeType DominantCamShakeType; // PSP 0x440
    /* 0x454 */ float MaxShakeVariance;             // PSP 0x444
    /* 0x458 */ bool DoingCamShake;                 // PSP 0x448
    /* 0x45C */ bool DoingCamShakeLastFrame;        // PSP 0x449
    /* 0x460 */ float LastGroundMove; // PSP 0x44C
    /* 0x464 */ char Unknown464[0xC];
    /* 0x470 */ t4Vector LastGroundNormal; // PSP 0x450
    /* 0x490 */ t4Vector LastSafePosition; // PSP 0x470
    /* 0x4A0 */ bool UsingSafePositionLastFrame; // PSP 0x480
    /* 0x4A4 */ bool LastSafePositionInvalid; // PSP 0x481
};

} // namespace ssx::online::ssx3::game

#endif /* CAMERA_CAMERA_H */
