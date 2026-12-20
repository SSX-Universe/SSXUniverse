// Copied from SSX 3 (the decomp's src/camera/cameraalgorithms.h), without the cameras that races never use.
#ifndef CAMERA_CAMERAALGORITHMS_H
#define CAMERA_CAMERAALGORITHMS_H

#include "bx/cubicspline.h"
#include "common.h"

#include "vector.h"
#include "camera/pidfilter.h"
#include "ai/riderstates.h"

namespace ssx::online::ssx3::game {

// Camera algorithm types (PSP debug info).
enum eCamAlgoType {
    CAMERA_ALGORITHM_CHASE_MID = 0,
    CAMERA_ALGORITHM_CHASE_FAR = 1,
    CAMERA_ALGORITHM_CHASE_NEAR = 2,
    CAMERA_ALGORITHM_CHASE_FIRST_PERSON = 3,
    CAMERA_ALGORITHM_CHASE_HALFPIPE = 4,
    CAMERA_ALGORITHM_CHASE_TIGHT = 5,
    CAMERA_ALGORITHM_CHASE_SLOPE_STYLE = 6,
    CAMERA_ALGORITHM_CHASE_IDLE = 7,
    CAMERA_ALGORITHM_CHASE_TRICKY = 8,
    CAMERA_ALGORITHM_CHASE_MID_RIGHT = 9,
    CAMERA_ALGORITHM_CHASE_MID_LEFT = 10,
    CAMERA_ALGORITHM_CHASE_MANUAL = 11,
    CAMERA_ALGORITHM_CHASE_MID_FOV = 12,
    CAMERA_ALGORITHM_CHASE_LAZY = 13,
    CAMERA_ALGORITHM_CHASE_STUBBORN = 14,
    CAMERA_ALGORITHM_CHASE_VERY_FAR = 15,
    CAMERA_ALGORITHM_CHASE_BOOT_LEFT = 16,
    CAMERA_ALGORITHM_CHASE_BOOT_RIGHT = 17,
    CAMERA_ALGORITHM_CHASE_DIRECTION_N = 18,
    CAMERA_ALGORITHM_CHASE_DIRECTION_NW = 19,
    CAMERA_ALGORITHM_CHASE_DIRECTION_W = 20,
    CAMERA_ALGORITHM_CHASE_DIRECTION_SW = 21,
    CAMERA_ALGORITHM_CHASE_DIRECTION_S = 22,
    CAMERA_ALGORITHM_CHASE_DIRECTION_SE = 23,
    CAMERA_ALGORITHM_CHASE_DIRECTION_E = 24,
    CAMERA_ALGORITHM_CHASE_DIRECTION_NE = 25,
    CAMERA_ALGORITHM_CHASE_PAUL_STUBBORN = 26,
    CAMERA_ALGORITHM_CHASE_LARRY_STUBBORN = 27,
    CAMERA_ALGORITHM_CHASE_DYNAMIC_LARRY_STUBBORN = 28,
    CAMERA_ALGORITHM_CHASE_DYNAMIC_PAUL_STUBBORN = 29,
    CAMERA_ALGORITHM_CHASE_DYNAMIC_STUBBORN = 30,
    CAMERA_ALGORITHM_CHASE_HIGH_STUBBORN = 31,
    CAMERA_ALGORITHM_CHASE_LOOKBACK = 32,
    CAMERA_ALGORITHM_CHASE_RELATIVE_FRONT = 33,
    CAMERA_ALGORITHM_CHASE_RELATIVE_FRONT_LEFT = 34,
    CAMERA_ALGORITHM_CHASE_RELATIVE_LEFT = 35,
    CAMERA_ALGORITHM_CHASE_RELATIVE_REAR_LEFT = 36,
    CAMERA_ALGORITHM_CHASE_RELATIVE_REAR = 37,
    CAMERA_ALGORITHM_CHASE_RELATIVE_REAR_RIGHT = 38,
    CAMERA_ALGORITHM_CHASE_RELATIVE_RIGHT = 39,
    CAMERA_ALGORITHM_CHASE_RELATIVE_FRONT_RIGHT = 40,
    CAMERA_ALGORITHM_CHASE_MATRIX = 41,
    CAMERA_ALGORITHM_CHASE_ARA1 = 42,
    CAMERA_ALGORITHM_CHASE_ASS1 = 43,
    CAMERA_ALGORITHM_CHASE_ABA1 = 44,
    CAMERA_ALGORITHM_CHASE_ABC1 = 45,
    CAMERA_ALGORITHM_CHASE_BRA2 = 46,
    CAMERA_ALGORITHM_CHASE_BHP1 = 47,
    CAMERA_ALGORITHM_CHASE_CRA3 = 48,
    CAMERA_ALGORITHM_CHASE_CHP2 = 49,
    CAMERA_ALGORITHM_CHASE_CBA2 = 50,
    CAMERA_ALGORITHM_CHASE_DRA4 = 51,
    CAMERA_ALGORITHM_CHASE_DBC2 = 52,
    CAMERA_ALGORITHM_CHASE_DSS2 = 53,
    CAMERA_ALGORITHM_CHASE_ERA5 = 54,
    CAMERA_ALGORITHM_CHASE_ESS3 = 55,
    CAMERA_ALGORITHM_CHASE_EBA3 = 56,
    CAMERA_ALGORITHM_CHASE_EHP3 = 57,
    CAMERA_ALGORITHM_CHASE_EBC3 = 58,
    CAMERA_ALGORITHM_CHASE_DEFAULT_1 = 59,
    CAMERA_ALGORITHM_CHASE_DEFAULT_2 = 60,
    CAMERA_ALGORITHM_CHASE_DEFAULT_3 = 61,
    CAMERA_ALGORITHM_CHASE_DEFAULT_4 = 62,
    CAMERA_ALGORITHM_CHASE_DEFAULT_5 = 63,
    CAMERA_ALGORITHM_CHASE_SAFE_LOW = 64,
    CAMERA_ALGORITHM_CHASE_SAFE_HIGH = 65,
    CAMERA_ALGORITHM_CHASE_SPOKE = 66,
    CAMERA_ALGORITHM_CHASE_SUPERPIPE = 67,
    CAMERA_ALGORITHM_CHASE_POST_RACE_1 = 68,
    CAMERA_ALGORITHM_CHASE_POST_RACE_2 = 69,
    CAMERA_ALGORITHM_CHASE_POST_RACE_3 = 70,
    CAMERA_ALGORITHM_CHASE_POST_RACE_4 = 71,
    CAMERA_ALGORITHM_CHASE_POST_RACE_5 = 72,
    CAMERA_ALGORITHM_CHASE_POST_RACE_6 = 73,
    CAMERA_ALGORITHM_CHASE_REPLAY = 74,
    CAMERA_ALGORITHM_SPLINE = 75,
    CAMERA_ALGORITHM_CHASE_PREFERRED = 76,
    NUM_CAMERA_CHASE_ALGORITHMS = 77,
    CAMERA_ALGORITHM_GENERIC = 78,
    CAMERA_ALGORITHM_BASIC = 79,
    CAMERA_ALGORITHM_EDITOR = 80,
    CAMERA_ALGORITHM_MANUAL = 81,
    CAMERA_ALGORITHM_REMOTE_MANUAL = 82,
    CAMERA_ALGORITHM_CHASE_GENERIC = 83,
    CAMERA_ALGORITHM_CHASE_LOOKAT_GENERIC = 84,
    CAMERA_ALGORITHM_SCRIPT_GENERIC = 85,
    CAMERA_ALGORITHM_SCRIPT_MANUAL = 86,
    CAMERA_ALGORITHM_SCRIPT_POINT = 87,
    CAMERA_ALGORITHM_SCRIPT_TARGET = 88,
    CAMERA_ALGORITHM_SCRIPT_RELATIVE = 89,
    CAMERA_ALGORITHM_TRIGGER_GENERIC = 90,
    CAMERA_ALGORITHM_TRIGGER_BOUNDED = 91,
    CAMERA_ALGORITHM_TRIGGER_SPLINE = 92,
    CAMERA_ALGORITHM_WEBCAM = 93,
    CAMERA_ALGORITHM_REPLAY_FRONT_RIGHT = 94,
    CAMERA_ALGORITHM_REPLAY_FRONT_LEFT = 95,
    CAMERA_ALGORITHM_REPLAY_REAR_RIGHT = 96,
    CAMERA_ALGORITHM_REPLAY_REAR_LEFT = 97,
};

// The pitch blending a race camera asks for in its final phase (PSP layout, bool is 4 bytes on the PS2).
struct cRaceCamFinalPhaseData {
    /* 0x00 */ float PitchBlendingMaxAngleUp;
    /* 0x04 */ float PitchBlendingMaxAngleDown;
    /* 0x08 */ float PitchBlendingSmoothnessUp;
    /* 0x0C */ float PitchBlendingSmoothnessDown;
    /* 0x10 */ bool DoPitchBlending;
};

// The base of every camera algorithm. Names from the PSP build. The vtable pointer follows the members.
class cCameraAlgorithm : public cZeroed {
public:
    cCameraAlgorithm()
    {
        View = getDefaultView();
        Near = 10.0f;
        Far = 30000.0f;
        AlgorithmType = CAMERA_ALGORITHM_GENERIC;
    }
    float getDefaultView();
    eCamAlgoType getType() const { return AlgorithmType; }
    virtual ~cCameraAlgorithm() {}
    virtual tPose getPose() = 0;
    virtual void snap(int viewIndex);
    virtual void snapCurrent();
    virtual void update(); // empty; cChaseAlgorithm makes it pure again
    virtual t4Vector getTargetPos(); // slot 6
    virtual void getRaceCamFinalPhaseData(cRaceCamFinalPhaseData* data); // slot 7
    virtual void doRaceCamFinalPhase(bool finalPhase);                   // slot 8
    virtual void updateAlgorithm(bool ignoreCollisions);                 // slot 9
    virtual void notifyMoveZ(bool moveZ);                                // slot 10
    virtual bool shouldSnapOnUpdate();                                   // slot 11
    void setAlgorithmType(eCamAlgoType type);
    eCamAlgoType getAlgorithmType();

    /* 0x00 */ float View;
    /* 0x04 */ float Near;
    /* 0x08 */ float Far;
    /* 0x0C */ eCamAlgoType AlgorithmType;
    // vtable pointer at 0x10
};

class cRiderCameraTarget;

// The base of the chase cameras that follow a rider. Size 0x40.
class cChaseAlgorithm : public cCameraAlgorithm {
public:
    cChaseAlgorithm();
    virtual void update() = 0; // pure again here (retail's cLookAtChaseAlgorithm vtable)
    virtual t4Vector getTargetPos();
    virtual void setTarget(cRiderCameraTarget* target); // slot 12
    /* 0x14 */ char Unknown14[0xC];
    /* 0x20 */ t4Vector CamTargetPos;
    /* 0x30 */ cRiderCameraTarget* Target;
    /* 0x34 */ char Unknown34[0xC];
};

// What a chase camera needs to know about its rider for one update. At least 0x70 bytes; PSP names, the PS2 bools are
// 4 bytes. Only the members used by decompiled code are declared.
struct cChaseSetup {
    const t4Vector& getTPos() const { return TPos; }
    const t4Vector& getTVel() const { return TVel; }
    const float& getTargetSpeed() const { return TargetSpeed; }
    const bool& getAirborne() const { return Airborne; }
    const float& getCrouch() const { return Crouch; }
    const float& getBoost() const { return Boost; }

    /* 0x00 */ t4Vector SavedPos;
    /* 0x10 */ t4Vector TPos;
    /* 0x20 */ t4Vector TVel;
    /* 0x30 */ t4Vector CameraDirection;
    /* 0x40 */ eMotionState MotionState;
    /* 0x44 */ float TargetSpeed;
    /* 0x48 */ float HandplantBlendOut;
    /* 0x4C */ float Boost;
    /* 0x50 */ float VisualBoost;
    /* 0x54 */ float Crouch;
    /* 0x58 */ bool WipedOut;
    /* 0x5C */ bool Handplanting;
    /* 0x60 */ bool Airborne;
    /* 0x64 */ bool RailSliding;
};

// Where a camera blend is (PSP debug info).
enum eCamAttributeBlendState {
    CABS_BlendingIn = 0,
    CABS_BlendingOut = 1,
    CABS_FullyIn = 2,
    CABS_FullyOut = 3,
};

// A chase camera that looks at the rider.
class cLookAtChaseAlgorithm : public cChaseAlgorithm {
public:
    cLookAtChaseAlgorithm();
    virtual ~cLookAtChaseAlgorithm();
    void verify();
    void updateDebugCam();
    void calcPitchHeading(bool snap);
    void calcLookVectorFromPitchAndHeading(t4Vector* look);
    void updatePitchBlending(float maxAngleUp, float maxAngleDown, float smoothnessUp, float smoothnessDown);
    void calcPose();
    void updateCamTarget(const cChaseSetup& setup);
    void setupChaseData(cChaseSetup& setup, float a, float b, float c, float d, float e, float f, float g, float h);
    void setupCamDirection(cChaseSetup& setup);
    void updateCamTargetLate(const cChaseSetup& setup, float a, float b, float c, float d, float e);
    void updateFollowDistance(const cChaseSetup& setup, float a, float b, float c, float d, float e, float f, float g);
    void updateLateralShift(const cChaseSetup& setup, float a, float b);
    void updateDropWithSpeed(const cChaseSetup& setup, float a, float b, float c, float d, float e);
    void updateHandplant(const cChaseSetup& setup, float a, float b, float c, float d, float e, float f, float g, float h);
    void updateAirCam(const cChaseSetup& setup, float a, float b, float c, float d);
    void updateViewCam(const cChaseSetup& setup, float a, float b, float c, float d);
    void updateSlowSpeedCam(const cChaseSetup& setup, float a, float b, float c);
    void updateRailCam(const cChaseSetup& setup, float a, float b);
    void updateHalfPipeCam(const cChaseSetup& setup, float a);
    void updateFOVWithSpeed(const cChaseSetup& setup, float speedScalar, float defaultViewScalar, float boostScalar,
                            float smoothness);
    void setupHandplantBlend(cChaseSetup& setup);
    void setupHalfPipeCam(cChaseSetup& setup);
    tPose getPose();
    void updateRotation(float angle);
    void setupCameraShake(float base, float spread, float variance);
    void renderDebugInfo(); // PSP name (by position); empty in retail
    void updateCameraShake(bool shaking, bool useDistance, float base, float spread, float variance);
    virtual void snap(int viewIndex);
    virtual void snapCurrent();
    void setupInitialCamDir(float pitch, float heading);
    virtual bool shouldSnapOnUpdate();
    virtual void doRaceCamFinalPhase(bool ignoreCollisions);
    virtual void updateAlgorithm(bool ignoreCollisions);
    virtual float getRestDrop() = 0; // slot 13

    /* 0x40 */ t4Vector Position;
    /* 0x50 */ float Heading;
    /* 0x54 */ float Pitch;
    /* 0x58 */ float CamRoll;
    /* 0x5C */ char Unknown5C[0x4];
    /* 0x60 */ tPose CalculatedPose;
    /* 0x80 */ t4Vector LastCamDir;
    /* 0x90 */ t4Vector LastVelLookahead;
    /* 0xA0 */ t4Vector LastRiderPos;
    /* 0xB0 */ t4Vector LastHandplantLook;
    /* 0xC0 */ t4Vector LastRailMove;
    /* 0xD0 */ t4Vector LastHalfPipeMove;
    /* 0xE0 */ t4Vector LastHalfPipeDistCorrection;
    /* 0xF0 */ t4Vector LastLookaheadSkew;
    /* 0x100 */ t4Vector LastHorizontalVel;
    /* 0x110 */ t4Vector HalfPipeInboundLook;
    /* 0x120 */ t4Vector HalfPipeExitLook;
    /* 0x130 */ t4Vector HalfPipeRotator;
    /* 0x140 */ t4Vector HalfPipeNewLook;
    /* 0x150 */ t4Vector HalfPipeFullOut;
    /* 0x160 */ t4Vector HalfPipeOut;
    /* 0x170 */ t4Vector HalfPipeBlendOutLastLook;
    /* 0x180 */ t4Vector HalfPipeBlendOutLastTargetDelta;
    /* 0x190 */ t4Vector LastSlowVelocity;
    /* 0x1A0 */ t4Vector SlowCamEnterLook;
    /* 0x1B0 */ t4Vector LastOriginalVel;
    /* 0x1C0 */ t4Vector LastDirectionVel;
    /* 0x1D0 */ float LastDist;
    /* 0x1D4 */ float LastDrop;
    /* 0x1D8 */ float LastPitch;
    /* 0x1DC */ float LastViewScalar;
    /* 0x1E0 */ float SecondsSinceLastHandplant;
    /* 0x1E4 */ float LastHeight;
    /* 0x1E8 */ float ExtraBoostDist;
    /* 0x1EC */ float LastBoostWarp;
    /* 0x1F0 */ float LastCameraSwing;
    /* 0x1F4 */ float AirCamTimeInAir;
    /* 0x1F8 */ float AirSplineScalar;
    /* 0x1FC */ float AirTimeScalar;
    /* 0x200 */ float AirCamMaxTime;
    /* 0x204 */ float LastCrouchFactor;
    /* 0x208 */ float LastTargetCrouchFactor;
    /* 0x20C */ float LastAirTargetDelta;
    /* 0x210 */ float LastAirPositionDelta;
    /* 0x214 */ float ViewCamLastFactor;
    /* 0x218 */ float FullAirCamTimeInAir;
    /* 0x21C */ float LastFullAirTargetDelta;
    /* 0x220 */ float LastFullAirPositionDelta;
    /* 0x224 */ float AirExitSmoothness;
    /* 0x228 */ float VerticalJumpFactor;
    /* 0x22C */ float HalfPipeInitWait;
    /* 0x230 */ float HalfPipeTimeToLand;
    /* 0x234 */ float HalfPipeTimeInAir;
    /* 0x238 */ float HalfPipeRotatorAngle;
    /* 0x23C */ float HalfPipeBlendOutTimeLeft;
    /* 0x240 */ float HalfPipeCrossBlendTime;
    /* 0x244 */ float HalfPipeCrossBlendFullTime;
    /* 0x248 */ float SlowCamBlend;
    /* 0x24C */ float LastHorizontalMoveLen;
    /* 0x250 */ float LastEnemyPullback;
    /* 0x254 */ float ShakeNextXTime;
    /* 0x258 */ float ShakeNextYTime;
    /* 0x25C */ float ShakeNextZTime;
    /* 0x260 */ float ShakeXTarget;
    /* 0x264 */ float ShakeYTarget;
    /* 0x268 */ float ShakeZTarget;
    /* 0x26C */ float ShakeLastXTarget;
    /* 0x270 */ float ShakeLastYTarget;
    /* 0x274 */ float ShakeLastZTarget;
    /* 0x278 */ float ShakeXCounter;
    /* 0x27C */ float ShakeYCounter;
    /* 0x280 */ float ShakeZCounter;
    /* 0x284 */ float SecondaryShakeNextXTime;
    /* 0x288 */ float SecondaryShakeNextYTime;
    /* 0x28C */ float SecondaryShakeNextZTime;
    /* 0x290 */ float SecondaryShakeXTarget;
    /* 0x294 */ float SecondaryShakeYTarget;
    /* 0x298 */ float SecondaryShakeZTarget;
    /* 0x29C */ float SecondaryShakeLastXTarget;
    /* 0x2A0 */ float SecondaryShakeLastYTarget;
    /* 0x2A4 */ float SecondaryShakeLastZTarget;
    /* 0x2A8 */ float SecondaryShakeXCounter;
    /* 0x2AC */ float SecondaryShakeYCounter;
    /* 0x2B0 */ float SecondaryShakeZCounter;
    /* 0x2B4 */ float ShakeBlendOutTime;
    /* 0x2B8 */ float LastHandplantRise;
    /* 0x2BC */ float SteerTime;
    /* 0x2C0 */ int FramesSinceHandplant;
    /* 0x2C4 */ int AirCamSetupCountdown;
    /* 0x2C8 */ int JiggleFrameCount;
    /* 0x2CC */ int LastAirFrame;
    /* 0x2D0 */ bool DoingHalfPipeCam;
    /* 0x2D4 */ bool AirborneLastFrame;
    /* 0x2D8 */ bool HalfPipeCamInitialized;
    /* 0x2DC */ bool BoostingLastFrame;
    /* 0x2E0 */ bool ApplyingAirFunc;
    /* 0x2E4 */ bool HitGroundSinceStartingAirFunc;
    /* 0x2E8 */ bool ApplyingFullAirFunc;
    /* 0x2EC */ bool ShakingLastFrame;
    /* 0x2F0 */ bool DoSnap;
    /* 0x2F4 */ float Setup_Boost;
    /* 0x2F8 */ float Setup_VisualBoost;
    /* 0x2FC */ bool Setup_IsTargetHandplanting;
    /* 0x300 */ eCamAttributeBlendState SlowCamState;
    /* 0x304 */ cCubicSplineInterpolant AirTargetSpline; // PSP 0x2EC
    /* 0x310 */ cCubicSplineInterpolant AirPositionSpline;
    /* 0x31C */ cCubicSplineInterpolant FullAirTargetSpline;
    /* 0x328 */ cCubicSplineInterpolant FullAirPositionSpline;
    /* 0x334 */ cCubicSplineInterpolant HalfPipeAngleSpline;
    /* 0x340 */ cPIDFilter TurningPIDFilter;
};

class cPOST_RACE_1ChaseAlgorithm : public cLookAtChaseAlgorithm {
public:
    cPOST_RACE_1ChaseAlgorithm(cRiderCameraTarget* target);
    virtual void snap(int viewIndex);
    virtual void update();
    virtual void getRaceCamFinalPhaseData(cRaceCamFinalPhaseData* data);
    virtual ~cPOST_RACE_1ChaseAlgorithm();
    virtual float getRestDrop();

    /* 0x390 */ t4Vector StartDir; // PSP names
    /* 0x3A0 */ int AgeInFrames;
};

// PSP name and methods (virtuals in the PSP order). Only the members used by decompiled code are declared.
class cSPOKEChaseAlgorithm : public cLookAtChaseAlgorithm {
public:
    cSPOKEChaseAlgorithm();
    virtual ~cSPOKEChaseAlgorithm();
    virtual void snap(int viewIndex);
    virtual void update();
    virtual float getRestDrop();
    virtual void getRaceCamFinalPhaseData(cRaceCamFinalPhaseData* data);
    t4Vector getDesiredPosition(const t4Vector& velocity);
    t4Vector getRiderPosition();

    /* 0x390 */ t4Vector LastLookDir; // PSP name (0x380 in the PSP build)
};

} // namespace ssx::online::ssx3::game

#endif /* CAMERA_CAMERAALGORITHMS_H */
