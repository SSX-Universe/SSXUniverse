// Copied from SSX 3 (the decomp's src/camera/race/racealgorithms.cpp).
// The out-of-line copies of these headers' inlines (they follow this unit's static initialiser).
// Retail also has copies of cameraalgorithms.h inlines here (the destructors at 0x167DE8-0x167F70),
// as well as in camera/trigger/triggeralgorithms.
#include "common.h"
#include "bx/bxutil.h"
#include "eamath.h"
#include "camera/cameraalgorithms.h"
#include "camera/cameratarget.h"
#include "ai/rider.h"
#include "camera/cameracontroller.h"
#include "camera/cameraalgolist.h"
#include "camera/camera.h"
#include "camera/camera.h"
#include "camera/cameracontroller.h"
#include "confman/cmcamera.h"

namespace ssx::online::ssx3::game {

// The world-to-camera axis swap that camera/camera's updateCamMat functions start from (unnamed; see
// docs/unnamed_symbols.md).
t4Matrix CamAxisFlip(0.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);

// Sets up camera.cpp's shake table before main (PSP name and type).
struct cCamShakeValuesTableStaticInitializer {
    cCamShakeValuesTableStaticInitializer() { InitCamShakeValuesTable(); }
};
static cCamShakeValuesTableStaticInitializer camShakeValuesTableStaticInitializer;

eCamAlgoType cChaseCameraController::persistentPlayerChoiceType[2];

// Sets both views' remembered chase camera to the default (PSP type; the variable's name isn't in the debug
// info, see docs/unnamed_symbols.md).
struct cPersistentTypeInitializer {
    cPersistentTypeInitializer()
    {
        cChaseCameraController::persistentPlayerChoiceType[0] = CAMERA_ALGORITHM_CHASE_DEFAULT_3;
        cChaseCameraController::persistentPlayerChoiceType[1] = CAMERA_ALGORITHM_CHASE_DEFAULT_3;
    }
};
static cPersistentTypeInitializer persistentTypeInitializer;

cChaseAlgorithm::cChaseAlgorithm()
{
    AlgorithmType = CAMERA_ALGORITHM_CHASE_GENERIC;
}

void cChaseAlgorithm::setTarget(cRiderCameraTarget* target)
{
    Target = target;
}

cLookAtChaseAlgorithm::cLookAtChaseAlgorithm()
{
    Position = t4Vector::Origin;
    AlgorithmType = CAMERA_ALGORITHM_CHASE_LOOKAT_GENERIC;
    Pitch = 0.0f;
    Heading = 0.0f;
    CamRoll = 0.0f;
    LastVelLookahead = t4Vector::Zero;
    LastDrop = 0.0f;
    LastDist = 200.0f;
    LastViewScalar = 1.0f;
    SecondsSinceLastHandplant = 10.0f;
    LastPitch = Pitch;
    LastHeight = Pitch;
    DoingHalfPipeCam = false;
    HalfPipeCamInitialized = false;
    FramesSinceHandplant = 5000;
    LastRailMove = t4Vector::Zero;
    LastHalfPipeMove = t4Vector::Zero;
    LastHalfPipeDistCorrection = t4Vector::Zero;
    View = EA::Math::kPi / 4.0f;
    TurningPIDFilter.setDerrivativeFactor(cfm_sav::Camera_Chase_Common_Direction_kTurningDerrivativeFactor_COMMON);
    TurningPIDFilter.setErrorHistoryFactor(cfm_sav::Camera_Chase_Common_Direction_kTurningErrorHistoryFactor_COMMON);
    TurningPIDFilter.setProportionFactor(cfm_sav::Camera_Chase_Common_Direction_kTurningProportionFactor_COMMON);
}

cLookAtChaseAlgorithm::~cLookAtChaseAlgorithm()
{
}

// Runs the chase camera for a frame, snapping it into place first if asked to.
void cLookAtChaseAlgorithm::updateAlgorithm(bool ignoreCollisions)
{
    if (DoSnap)
    {
        snapCurrent();
    }
    update();
    doRaceCamFinalPhase(ignoreCollisions);
}

// Named after the PSP function in this place (cLookAtChaseAlgorithm::renderDebugInfo); retail's debug drawing
// is compiled out.
void cLookAtChaseAlgorithm::renderDebugInfo() {}

// The angle between two directions, 0 when either is too short (t4vect::angleInRadians in the PSP build,
// inlined here).
static inline float angleInRadians(const t4Vector& a, const t4Vector& b)
{
    float len = EA::Math::fSqrt((a * a) * (b * b));
    if (len < 0.001f) {
        return 0.0f;
    }
    float c = (a * b) / len;
    // c <? 1.0f rather than EA::Math::fMin: retail allocates the shared 1.0f like a plain min (updatePitchBlending).
    return 1.5707964f - EA::Math::fASin(-1.0f <= c ? ps2_min(c, 1.0f) : -1.0f);
}

// Fills setup with the rider's state for this frame. The horizontal velocity is smoothed, less so the more the rider
// moves up or down (a..d on most surfaces, e..h on powder, deep powder and impassable surfaces).
void cLookAtChaseAlgorithm::setupChaseData(cChaseSetup& setup, float minSmoothness, float maxSmoothness,
                                           float minVertical, float maxVertical, float powderMinSmoothness,
                                           float powderMaxSmoothness, float powderMinVertical,
                                           float powderMaxVertical)
{
    t4Vector velocity = Target->getVelocity();
    eMotionState motionState = Target->getRider()->getMotionState();
    if (~velocity < kph2cps(1.0f)) {
        velocity = LastOriginalVel;
    }
    LastOriginalVel = velocity;
    t4Vector horizontal = velocity;
    horizontal.z = 0.0f;
    t4Vector vertical = velocity - horizontal;
    t4Vector direction = velocity * velocity > 0.0f ? !velocity : t4Vector::Zero;
    float lo;
    float hi;
    float start;
    float end;
    eSurfaceType surface = Target->getSurfaceType();
    if (surface == eST_Snow_Powder || surface == eST_Snow_DeepPowder || surface == eST_Impassable) {
        lo = powderMinSmoothness;
        hi = powderMaxSmoothness;
        start = powderMinVertical;
        end = powderMaxVertical;
    } else {
        lo = minSmoothness;
        hi = maxSmoothness;
        start = minVertical;
        end = maxVertical;
    }
    float smoothness = lo + (hi - lo) * rampStep(start, end, EA::Math::fAbs(direction.z));
    if (motionState == MS_Air) {
        if (~horizontal < kph2cps(1.0f)) {
            horizontal = LastHorizontalVel;
        }
    }
    t4Vector smoothed;
    asymptote(smoothed, LastHorizontalVel, horizontal, tickKeep(smoothness));
    t4Vector moveVel = smoothed + vertical;
    setup.MotionState = motionState;
    setup.WipedOut = motionState == MS_Wipeout;
    setup.Handplanting = motionState == MS_Handplant;
    setup.Airborne = motionState == MS_Air;
    setup.RailSliding = motionState == MS_Railslide;
    setup.Boost = Target->getBoostWarp();
    setup.Crouch = Target->getCrouch();
    t4Vector velocityOut = moveVel;
    t4Vector position;
    position = Target->getPosition();
    setup.SavedPos = Position;
    setup.TPos = position;
    setup.TVel = velocityOut;
    setup.TargetSpeed = ~setup.TVel;
    float visualBoost;
    if (setup.Boost > 0.0f) {
        visualBoost = (setup.Boost + 1.0f) * 0.5f;
    } else {
        visualBoost = 0.0f;
    }
    setup.VisualBoost = visualBoost;
    Setup_Boost = setup.Boost;
    Setup_VisualBoost = setup.VisualBoost;
    Setup_IsTargetHandplanting = setup.Handplanting;
}

// Blends out the handplant camera: 1 while handplanting and for 120 frames after, then down to 0 over 700.
void cLookAtChaseAlgorithm::setupHandplantBlend(cChaseSetup& setup)
{
    float blend;
    if (!setup.Handplanting) {
        if (FramesSinceHandplant < 820) {
            FramesSinceHandplant += tickFrame60();
        }
        blend = 1.0f;
        if (FramesSinceHandplant >= 120) {
            blend -= (FramesSinceHandplant - 120.0f) * (1.0f / 700.0f);
        }
        if (blend < 0.0f) {
            blend = 0.0f;
        }
    } else {
        blend = 1.0f;
        FramesSinceHandplant = 0;
    }
    setup.HandplantBlendOut = blend;
}

// Notes the start of a jump; a fast, steep take-off from a wall starts the half pipe camera.
void cLookAtChaseAlgorithm::setupHalfPipeCam(cChaseSetup& setup)
{
    if (setup.Airborne && !AirborneLastFrame) {
        t4Vector velocity = setup.TVel;
        if (setup.TargetSpeed > 0.0f) {
            velocity.normalizeInPlace();
            if (velocity.z > 0.85f) {
                t4Vector groundNormal = Target->getLastGroundNormal();
                if (groundNormal.z < 0.1f) {
                    HalfPipeInitWait = 0.0f;
                    DoingHalfPipeCam = true;
                }
            }
        }
        AirborneLastFrame = true;
        const int kMinGroundFrames = 30;
        bool longEnough = Target->getRider()->Tick - LastAirFrame > kMinGroundFrames;
        if (!ApplyingAirFunc && longEnough) {
            AirCamSetupCountdown = 15;
        }
    } else if (!setup.Airborne && AirborneLastFrame) {
        AirborneLastFrame = false;
        DoingHalfPipeCam = false;
        HalfPipeCamInitialized = false;
    }
    if (setup.Airborne) {
        LastAirFrame = Target->getRider()->Tick;
    }
}

void cLookAtChaseAlgorithm::updateCamTarget(const cChaseSetup& setup)
{
    CamTargetPos = setup.TPos;
}

// Raises the look-at point: higher with speed (above 50 km/h), boost and crouching, smoothed.
// The smaller of a and b (g++ min operator, min.s). No PSP counterpart; retail needs the min inside an inline call
// to match (bulletin 388): the operator in place or fMin gives 97.90%.
static inline float updateCamTargetLate_min(float a, float b)
{
    return ps2_min(a, b);
}

void cLookAtChaseAlgorithm::updateCamTargetLate(const cChaseSetup& setup, float baseHeight, float speedHeight,
                                                float crouchHeight, float boostHeight, float smoothness)
{
    float slowSpeed = kph2cps(50.0f);
    float overSpeed = setup.TargetSpeed - slowSpeed;
    overSpeed = 0.0f <= overSpeed ? overSpeed : 0.0f;
    float speed = updateCamTargetLate_min(overSpeed * (3600.0f / (70.0f * 100000.0f)), 1.0f);
    float crouch = setup.Airborne ? LastTargetCrouchFactor : setup.Crouch;
    LastTargetCrouchFactor = crouch;
    smoothness = tickKeep(smoothness);
    float height = smoothness * LastHeight
        + (1.0f - smoothness) * (baseHeight + speed * speedHeight + setup.Boost * boostHeight + crouchHeight * crouch);
    LastHeight = height;
    const t4Vector& zAxis = t4Vector::ZAxis;
    CamTargetPos += height * zAxis;
    verify();
}

// Turns the camera towards the rider's direction of travel: the faster the rider turns (filtered), the more
// quickly the camera follows.
void cLookAtChaseAlgorithm::setupCamDirection(cChaseSetup& setup)
{
    t4Vector direction;
    if (setup.TargetSpeed > kph2cps(1.0f)) {
        t4Vector velocity = Target->getVelocity();
        if (velocity * velocity < 1.0f) {
            velocity = LastDirectionVel;
        }
        LastDirectionVel = velocity;
        float angle = angleInRadians(LastCamDir, LastDirectionVel);
        angle -= cfm_sav::Camera_Chase_Common_Direction_kTurningDeadZone_COMMON;
        angle = ps2_max(angle, 0.0f); // g++ max/min: retail's max.s and min.s
        float turn = TurningPIDFilter.update(angle) * 2.521413f;
        turn = ps2_min(turn, 1.0f);
        turn = ps2_max(turn, 0.0f);
        float blend = (1.0f - turn) * 0.039464056f + cfm_sav::Camera_Chase_Common_Direction_kMinDirSmooth_COMMON;
        if (Target->getRider()->isOnHalfPipeCourse()) {
            blend = EA::Math::fSqrt(EA::Math::fSqrt(blend));
        }
        t4Vector travel = (1.0f / setup.TargetSpeed) * setup.TVel;
        asymptote(direction, LastCamDir, travel, blend);
    } else {
        direction = LastCamDir;
    }
    direction.normalizeInPlace();
    setup.CameraDirection = direction;
}

// Puts the camera behind the look-at point: further back the faster the rider goes (1 to 5 times the base distance),
// with a kick when the boost grows, smoothed at one rate closing in and another pulling away.
void cLookAtChaseAlgorithm::updateFollowDistance(const cChaseSetup& setup, float baseDist, float speedDist,
                                                 float minSpeed, float boostKick, float kickDecay,
                                                 float smoothnessAway, float smoothnessCloser)
{
    t4Vector direction = setup.CameraDirection;
    float overSpeed = setup.TargetSpeed;
    overSpeed -= minSpeed;
    if (overSpeed < 0.0f) {
        overSpeed = 0.0f;
    }
    float dist = baseDist + speedDist * (overSpeed * 0.0001f) * EA::Math::fSqrt(overSpeed);
    dist = ps2_min(5.0f * baseDist, (ps2_max(dist, baseDist))); // g++ min/max operators; fMin/fMax don't match here
    if (LastBoostWarp < setup.Boost) {
        ExtraBoostDist = boostKick * EA::Math::fSqrt(setup.Boost);
    }
    LastBoostWarp = setup.Boost;
    ExtraBoostDist = ps2_max((ExtraBoostDist - tickStep(kickDecay)), 0.0f); // g++ max operator; fMax does not match here
    dist += ExtraBoostDist;
    const float smoothness = tickKeep(dist < LastDist ? smoothnessCloser : smoothnessAway);
    LastDist = smoothness * LastDist + (1.0f - smoothness) * dist;
    direction *= LastDist / ~direction;
    Position = CamTargetPos - direction;
    verify();
}

// Slides the camera sideways by a fraction of its distance, taking the look-at point part of the way.
void cLookAtChaseAlgorithm::updateLateralShift(const cChaseSetup& setup, float shift, float targetShift)
{
    float minLength = 0.0f;
    t4Vector look = CamTargetPos - Position;
    const t4Vector& zAxis = t4Vector::ZAxis;
    t4Vector side = zAxis % look;
    float sideLength = ~side;
    if (minLength < sideLength) {
        side *= shift * ~look / sideLength;
        Position += side;
        CamTargetPos += side * targetShift;
    }
    verify();
}

// Lowers the camera with speed, offset by crouching or boost, smoothed.
void cLookAtChaseAlgorithm::updateDropWithSpeed(const cChaseSetup& setup, float speedDrop, float baseRise,
                                                float boostDrop, float crouchDrop, float smoothness)
{
    float slowSpeed = kph2cps(50.0f);
    float overSpeed = setup.getTargetSpeed() - slowSpeed;
    overSpeed = 0.0f <= overSpeed ? overSpeed : 0.0f;
    float factor = rampStep(kph2cps(30.0f), kph2cps(60.0f), setup.getTargetSpeed());
    factor *= factor;
    float crouch = setup.getAirborne() ? LastCrouchFactor : factor * crouchDrop * (setup.getCrouch() - 0.5f);
    LastCrouchFactor = crouch;
    float boost = boostDrop * EA::Math::fSqrt(setup.getBoost());
    float lift = ps2_max(crouch, boost);
    float drop = speedDrop * (overSpeed * 0.0001f) * EA::Math::fSqrt(overSpeed) - baseRise + lift;
    smoothness = tickKeep(smoothness);
    LastDrop = smoothness * LastDrop + (1.0f - smoothness) * drop;
    const t4Vector& zAxis = t4Vector::ZAxis;
    Position -= LastDrop * zAxis;
    verify();
}

// Widens the view with speed and boost, smoothed: not at all in the air, and heavily in states other than
// riding on the ground.
void cLookAtChaseAlgorithm::updateFOVWithSpeed(const cChaseSetup& setup, float speedScalar, float defaultViewScalar,
                                               float boostScalar, float smoothness)
{
    float viewScalar = speedScalar * (setup.TargetSpeed * 1.0e-7f) * setup.TargetSpeed + 1.0f
        + (boostScalar - 1.0f) * setup.Boost;
    if (setup.MotionState == MS_Air) {
        smoothness = 1.0f;
    } else if (setup.MotionState != MS_Ground) {
        smoothness = 0.999f;
    }
    smoothness = tickKeep(smoothness);
    LastViewScalar = smoothness * LastViewScalar + (1.0f - smoothness) * viewScalar;
    View = defaultViewScalar * (EA::Math::kPi / 4.0f) * LastViewScalar;
    verify();
}

// Moves current toward target, keeping smoothness of the old value, and returns the new value (a global helper in the
// PSP build).
static inline float asymptote(float& current, float target, float smoothness)
{
    current = smoothness * current + (1.0f - smoothness) * target;
    return current;
}

// 3t^2 - 2t^3, held at 1 (a global helper in the PSP build; scriptcontroller.cpp has the same static copy, to be
// shared once #3292, which edits that file, has landed).
static inline float smoothStep_0_to_1(const float t)
{
    float s = 3.0f * (t * t) - 2.0f * (t * t) * t;
    if (s > 1.0f) {
        s = 1.0f;
    }
    return s;
}

// Holds the look direction while handplanting, then blends the camera back to its chase position over blendTime
// seconds; raises the camera while handplanting and lets the rise decay afterwards.
void cLookAtChaseAlgorithm::updateHandplant(const cChaseSetup& setup, float a, float b, float c, float blendTime,
                                            float rise, float riseSmoothness, float riseDecay, float h)
{
    if (setup.Handplanting) {
        LastHandplantLook = CamTargetPos - Position;
        SecondsSinceLastHandplant = 0.0f;
    } else if (SecondsSinceLastHandplant < 5.0f) {
        SecondsSinceLastHandplant += TICK_DT;
        if (SecondsSinceLastHandplant < blendTime) {
            float blend = smoothStep_0_to_1(SecondsSinceLastHandplant / blendTime);
            Position = (1.0f - blend) * (CamTargetPos - LastHandplantLook) + blend * Position;
        }
    }
    LastRiderPos = setup.TPos;
    float handplantRise;
    if (setup.Handplanting) {
        riseSmoothness = tickKeep(riseSmoothness);
        handplantRise = riseSmoothness * LastHandplantRise + (1.0f - riseSmoothness) * rise;
    } else {
        handplantRise = tickKeep(riseDecay) * LastHandplantRise;
    }
    LastHandplantRise = handplantRise;
    Position.z += handplantRise;
    verify();
}

// PSP names: whether to draw the curves' debug graphs; always false here and in the PSP build.
bool doRenderAirPositionGraph()
{
    return false;
}

bool doRenderAirTargetGraph()
{
    return false;
}

// Adds the jump camera's vertical swoop: at take-off builds height curves for the look-at point and the eye (13 keys
// over 4 s for a full air, the same keys stretched over the predicted air time once it is known), plays them while
// airborne and lets them decay by AirExitSmoothness after landing. fullScalar scales the full-air curves, blendTime is
// how long the air curves take to take over from them, amplitude scales both and exitSmoothness is the landing decay
// after long airs.
void cLookAtChaseAlgorithm::updateAirCam(const cChaseSetup& setup, float fullScalar, float blendTime, float amplitude,
                                         float exitSmoothness)
{
    float dist = ~(CamTargetPos - Position);
    if (setup.Airborne && !DoingHalfPipeCam) {
        float start = 0.0f;
        bool counted = tickFrame60();
        if (counted && --AirCamSetupCountdown > 0 && Target->isAirPredictorDone()) {
            start = (16 - AirCamSetupCountdown) * (1.0f / 60.0f);
            AirCamSetupCountdown = 0;
        }
        if (counted && AirCamSetupCountdown == 14) {
            FullAirCamTimeInAir = TICK_DT;
            float jump = rampStep(300.0f, 500.0f, Target->getVerticalJump());
            float amp = amplitude * fullScalar * jump;
            VerticalJumpFactor = jump;
            if (0.0f < amp) {
                FullAirTargetSpline.initAsNatural(13);
                FullAirTargetSpline.addPoint(0.0f, 0.0f);
                FullAirTargetSpline.addPoint(cfm_sav::Camera_Chase_Air_AirTarget_airTarget_X1, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y1);
                FullAirTargetSpline.addPoint(cfm_sav::Camera_Chase_Air_AirTarget_airTarget_X2, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y2);
                FullAirTargetSpline.addPoint(cfm_sav::Camera_Chase_Air_AirTarget_airTarget_X3, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y3);
                FullAirTargetSpline.addPoint(1.33f, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y4);
                FullAirTargetSpline.addPoint(1.66f, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y5);
                FullAirTargetSpline.addPoint(cfm_sav::Camera_Chase_Air_AirTarget_airTarget_X6, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y6);
                FullAirTargetSpline.addPoint(2.33f, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y7);
                FullAirTargetSpline.addPoint(2.66f, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y8);
                FullAirTargetSpline.addPoint(cfm_sav::Camera_Chase_Air_AirTarget_airTarget_X9, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y9);
                FullAirTargetSpline.addPoint(cfm_sav::Camera_Chase_Air_AirTarget_airTarget_X10, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y10);
                FullAirTargetSpline.addPoint(3.66f, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y11);
                FullAirTargetSpline.addPoint(4.0f, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y12);
                FullAirPositionSpline.initAsNatural(13);
                FullAirPositionSpline.addPoint(0.0f, 0.0f);
                FullAirPositionSpline.addPoint(0.33f, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y1);
                FullAirPositionSpline.addPoint(0.66f, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y2);
                FullAirPositionSpline.addPoint(cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X3, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y3);
                FullAirPositionSpline.addPoint(cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X4, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y4);
                FullAirPositionSpline.addPoint(cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X5, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y5);
                FullAirPositionSpline.addPoint(cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X6, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y6);
                FullAirPositionSpline.addPoint(cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X7, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y7);
                FullAirPositionSpline.addPoint(cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X8, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y8);
                FullAirPositionSpline.addPoint(cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X9, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y9);
                FullAirPositionSpline.addPoint(cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X10, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y10);
                FullAirPositionSpline.addPoint(cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X11, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y11);
                FullAirPositionSpline.addPoint(cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X12, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y12);
                AirCamMaxTime = 4.0f;
                ApplyingFullAirFunc = true;
                AirSplineScalar = 1.0f;
                AirTimeScalar = 1.0f;
                HitGroundSinceStartingAirFunc = false;
            }
        }
        if (counted && AirCamSetupCountdown == 0) {
            AirCamTimeInAir = start;
            float totalTime = Target->getTotalAirTime();
            float airTime = totalTime * 0.25f;
            float weight; // smoothStep(1.7, 2.8, totalTime) in the PSP build
            if (1.7f <= totalTime) {
                if (totalTime <= 2.8f) {
                    float t = (totalTime - 1.7f) / (2.8f - 1.7f);
                    float tSquared = t * t;
                    weight = tSquared * 3.0f - (t + t) * tSquared;
                    if (weight > 1.0f) {
                        weight = 1.0f;
                    }
                } else {
                    weight = 1.0f;
                }
            } else {
                weight = 0.0f;
            }
            float amp = weight * amplitude * VerticalJumpFactor;
            if (0.0f < amp) {
                AirTargetSpline.initAsNatural(13);
                AirTargetSpline.addPoint(0.0f, 0.0f);
                AirTargetSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_X1, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y1);
                AirTargetSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_X2, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y2);
                AirTargetSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_X3, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y3);
                AirTargetSpline.addPoint(airTime * 1.33f, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y4);
                AirTargetSpline.addPoint(airTime * 1.66f, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y5);
                AirTargetSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_X6, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y6);
                AirTargetSpline.addPoint(airTime * 2.33f, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y7);
                AirTargetSpline.addPoint(airTime * 2.66f, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y8);
                AirTargetSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_X9, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y9);
                AirTargetSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_X10, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y10);
                AirTargetSpline.addPoint(airTime * 3.66f, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y11);
                AirTargetSpline.addPoint(airTime * 4.0f, amp * cfm_sav::Camera_Chase_Air_AirTarget_airTarget_Y12);
                AirPositionSpline.initAsNatural(13);
                AirPositionSpline.addPoint(0.0f, 0.0f);
                AirPositionSpline.addPoint(airTime * 0.33f, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y1);
                AirPositionSpline.addPoint(airTime * 0.66f, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y2);
                AirPositionSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X3, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y3);
                AirPositionSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X4, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y4);
                AirPositionSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X5, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y5);
                AirPositionSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X6, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y6);
                AirPositionSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X7, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y7);
                AirPositionSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X8, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y8);
                AirPositionSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X9, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y9);
                AirPositionSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X10, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y10);
                AirPositionSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X11, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y11);
                AirPositionSpline.addPoint(airTime * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_X12, amp * cfm_sav::Camera_Chase_Air_AirPosition_airPosition_Y12);
                ApplyingAirFunc = true;
                AirSplineScalar = 1.0f;
                AirTimeScalar = 1.0f;
                AirCamMaxTime = totalTime;
                HitGroundSinceStartingAirFunc = false;
            }
        }
    }
    if (ApplyingFullAirFunc) {
        if (4.0f - TICK_DT <= FullAirCamTimeInAir) {
            FullAirCamTimeInAir = 4.0f;
        } else {
            FullAirCamTimeInAir = ps2_min((FullAirCamTimeInAir + TICK_DT), 4.0f); // g++ minimum (min.s)
        }
        float position = AirSplineScalar * FullAirPositionSpline.evaluate(AirTimeScalar * FullAirCamTimeInAir);
        float target = AirSplineScalar * FullAirTargetSpline.evaluate(AirTimeScalar * FullAirCamTimeInAir);
        LastFullAirPositionDelta = position;
        LastFullAirTargetDelta = target;
    }
    if (ApplyingAirFunc) {
        if (AirCamMaxTime - TICK_DT <= AirCamTimeInAir) {
            AirCamTimeInAir = AirCamMaxTime;
        } else {
            AirCamTimeInAir = ps2_min((AirCamTimeInAir + TICK_DT), AirCamMaxTime); // g++ minimum (min.s)
        }
        float position = AirSplineScalar * AirPositionSpline.evaluate(AirTimeScalar * AirCamTimeInAir);
        float target = AirSplineScalar * AirTargetSpline.evaluate(AirTimeScalar * AirCamTimeInAir);
        LastAirPositionDelta = position;
        LastAirTargetDelta = target;
    }
    if (!setup.Airborne) {
        if (!HitGroundSinceStartingAirFunc) {
            float fullFraction = rampStep(1.2f, 2.2f, FullAirCamTimeInAir);
            AirExitSmoothness = fullFraction * exitSmoothness + (1.0f - fullFraction) * 0.93f;
            float landingAngle = Target->getLandingAngle();
            float harder = AirExitSmoothness + (1.0f - AirExitSmoothness) * 0.5f;
            float impact = rampStep(1.05f, 1.4f, landingAngle);
            AirExitSmoothness = impact * harder + (1.0f - impact) * AirExitSmoothness;
        }
        ApplyingAirFunc = false;
        HitGroundSinceStartingAirFunc = true;
        ApplyingFullAirFunc = false;
    }
    if (HitGroundSinceStartingAirFunc) {
        float keep = tickKeep(AirExitSmoothness);
        LastAirTargetDelta *= keep;
        LastAirPositionDelta *= keep;
        LastFullAirTargetDelta *= keep;
        LastFullAirPositionDelta *= keep;
    }
    float blend;
    if (ApplyingAirFunc) {
        blend = ps2_min((AirCamTimeInAir / blendTime), 1.0f); // g++ minimum (min.s)
    } else {
        blend = 0.0f;
    }
    float scale = ~(CamTargetPos - Position) * (1.0f / 300.0f);
    float fullTarget = scale * LastFullAirTargetDelta;
    float airTarget = scale * LastAirTargetDelta;
    float targetDelta = blend * airTarget + (1.0f - blend) * fullTarget;
    float fullPosition = scale * LastFullAirPositionDelta;
    float airPosition = scale * LastAirPositionDelta;
    float positionDelta = blend * airPosition + (1.0f - blend) * fullPosition;
    CamTargetPos += targetDelta * t4Vector::ZAxis;
    Position += positionDelta * t4Vector::ZAxis;
    verify();
    t4Vector look = CamTargetPos - Position;
    look *= (ps2_max(dist, 50.0f)) / ~look; // makeLength in the PSP build; g++ maximum
    Position = CamTargetPos - look;
}

// Moves the camera smoothly to a view offset while the rider is on a flex rail: back along the look, up, and to the
// side.
void cLookAtChaseAlgorithm::updateViewCam(const cChaseSetup& setup, float sideDist, float backDist, float upDist,
                                          float smoothness)
{
    bool onFlexRail = Target->isRidingFlexRail();
    t4Vector look = Position - CamTargetPos;
    float target = onFlexRail ? 1.0f : 0.0f;
    float factor = asymptote(ViewCamLastFactor, target, tickKeep(smoothness));
    t4Vector move = factor * backDist * !look;
    move.z += factor * upDist;
    const t4Vector& zAxis = t4Vector::ZAxis;
    t4Vector side = zAxis % move;
    if (side * side > 0.0f) {
        side *= factor * sideDist / ~side;
    }
    Position += move + side;
    verify();
}

// Below a speed (and not airborne or handplanting), blends the camera toward the look it had when it slowed down,
// over blendInTime seconds, and back out over blendOutTime seconds.
void cLookAtChaseAlgorithm::updateSlowSpeedCam(const cChaseSetup& setup, float slowSpeed, float blendInTime,
                                               float blendOutTime)
{
    bool slow = cps2kph(setup.TargetSpeed) < slowSpeed && !setup.Airborne && !setup.Handplanting;
    if (SlowCamState == CABS_FullyOut && slow) {
        SlowCamState = CABS_BlendingIn;
        SlowCamBlend = 0.0f;
        SlowCamEnterLook = CamTargetPos - Position;
    } else if (SlowCamState == CABS_FullyIn && !slow) {
        SlowCamState = CABS_BlendingOut;
        SlowCamBlend = 1.0f;
    } else if (SlowCamState == CABS_BlendingIn && !slow) {
        SlowCamState = CABS_BlendingOut;
    } else if (SlowCamState == CABS_BlendingOut && slow) {
        SlowCamState = CABS_BlendingIn;
    }
    if (SlowCamState == CABS_BlendingIn) {
        SlowCamBlend = EA::Math::fMin(SlowCamBlend + TICK_DT / blendInTime, 1.0f);
        if (SlowCamBlend == 1.0f) {
            SlowCamState = CABS_FullyIn;
        }
    } else if (SlowCamState == CABS_BlendingOut) {
        SlowCamBlend = EA::Math::fMax(SlowCamBlend - TICK_DT / blendOutTime, 0.0f);
        if (SlowCamBlend == 0.0f) {
            SlowCamState = CABS_FullyOut;
        }
    }
    if (SlowCamState != CABS_FullyOut) {
        float blend = smoothStep_0_to_1(SlowCamBlend);
        t4Vector look = CamTargetPos - Position;
        t4Vector newLook = (1.0f - blend) * look + blend * SlowCamEnterLook;
        newLook *= (0.5f * ~look + 0.5f * ~newLook) / ~newLook; // makeLength in the PSP build
        CamTargetPos = (1.0f - blend) * CamTargetPos + blend * setup.TPos;
        Position = CamTargetPos - newLook;
    }
    verify();
}

// Follows the rider along a rail: moves the camera towards the spot behind the target, smoothing the move.
void cLookAtChaseAlgorithm::updateRailCam(const cChaseSetup& setup, float height, float smoothness)
{
    t4Vector newPos;
    if (setup.TargetSpeed > 0.0f) {
        t4Vector move = CamTargetPos - Position;
        float dist = ~move;
        move = setup.TVel;
        move *= dist / ~move; // makeLength in the PSP build
        move -= height * t4Vector::ZAxis;
        newPos = CamTargetPos - move;
    } else {
        newPos = Position;
    }
    t4Vector move = newPos - Position;
    t4Vector railMove = setup.RailSliding ? move : t4Vector::Zero;
    t4Vector smoothed;
    smoothness = tickKeep(smoothness);
    LastRailMove = smoothed = LastRailMove * smoothness + railMove * (1.0f - smoothness);
    Position += smoothed;
    verify();
}

bool doRenderHalfPipeAngleGraph()
{
    return false;
}

// Swings the eye around the rider through a half pipe air, then blends it back to the chase pose over blendOutTime
// seconds. Once the target's air predictor is done it mirrors the inbound look about the half pipe's normal, bends
// it toward the wall and builds the swing's ease curve; during the air the inbound look turns toward the exit look
// along that curve. Afterwards the eye is kept at least 60% of its starting distance from the target.
// 99.67%: rotator stores and angle registers differ (see docs/problematic_functions.md).
void cLookAtChaseAlgorithm::updateHalfPipeCam(const cChaseSetup& setup, float blendOutTime)
{
    t4Vector startLook = CamTargetPos - Position;
    t4Vector startPosition = Position;
    if (DoingHalfPipeCam) {
        if (!HalfPipeCamInitialized) {
            HalfPipeInitWait += TICK_DT;
            if (Target->isAirPredictorDone()) {
                HalfPipeInboundLook = CamTargetPos - Position;
                float dist = ~HalfPipeInboundLook;
                HalfPipeTimeToLand = 2.3f <= Target->getTotalAirTime() - HalfPipeInitWait
                                         ? Target->getTotalAirTime() - HalfPipeInitWait
                                         : 2.3f;
                HalfPipeBlendOutTimeLeft = blendOutTime;
                HalfPipeTimeInAir = 0.0f;
                const t4Vector& normal = Target->getHalfPipeNormal();
                t4Vector side = t4Vector::ZAxis % normal;
                side.normalizeInPlace();
                if (side * setup.getTVel() < 0.0f) {
                    side *= -1.0f;
                }
                side.makeLength(dist);
                HalfPipeExitLook = HalfPipeInboundLook - 2.0f * HalfPipeInboundLook.projectedOnto(normal);
                HalfPipeExitLook.z = -HalfPipeExitLook.z;
                if (HalfPipeExitLook * HalfPipeExitLook <= 0.0f) {
                    HalfPipeExitLook = side;
                }
                HalfPipeExitLook *= 0.8f;
                HalfPipeExitLook += 0.2f * side;
                HalfPipeExitLook.makeLength(dist);
                HalfPipeFullOut = HalfPipeExitLook.projectedOnto(normal);
                t4Vector lateral = HalfPipeExitLook - HalfPipeFullOut;
                if (lateral * lateral < 40000.0f) {
                    lateral.z = 0.0f;
                    float length = ~lateral;
                    if (1.0f < length) {
                        lateral *= 200.0f / length;
                        HalfPipeExitLook += lateral;
                        HalfPipeExitLook -= 100.0f * t4Vector::ZAxis;
                    }
                }
                HalfPipeRotator = HalfPipeInboundLook % HalfPipeExitLook;
                HalfPipeRotator.normalizeInPlace();
                HalfPipeRotatorAngle = angleInRadians(HalfPipeInboundLook, HalfPipeExitLook);
                HalfPipeAngleSpline.initAsClamped(9, 0.0f, 0.0f);
                HalfPipeAngleSpline.addPoint(0.0f, 0.0f);
                HalfPipeAngleSpline.addPoint(0.125f, cfm_sav::Camera_Chase_Air_Halfpipe_kHalfPipe_Y1);
                HalfPipeAngleSpline.addPoint(0.25f, cfm_sav::Camera_Chase_Air_Halfpipe_kHalfPipe_Y2);
                HalfPipeAngleSpline.addPoint(0.375f, cfm_sav::Camera_Chase_Air_Halfpipe_kHalfPipe_Y3);
                HalfPipeAngleSpline.addPoint(0.5f, cfm_sav::Camera_Chase_Air_Halfpipe_kHalfPipe_Y4);
                HalfPipeAngleSpline.addPoint(0.625f, cfm_sav::Camera_Chase_Air_Halfpipe_kHalfPipe_Y5);
                HalfPipeAngleSpline.addPoint(0.75f, cfm_sav::Camera_Chase_Air_Halfpipe_kHalfPipe_Y6);
                HalfPipeAngleSpline.addPoint(0.875f, cfm_sav::Camera_Chase_Air_Halfpipe_kHalfPipe_Y7);
                HalfPipeAngleSpline.addPoint(1.0f, 1.0f);
                HalfPipeCamInitialized = true;
            }
        }
        if (HalfPipeCamInitialized) {
            HalfPipeTimeInAir += TICK_DT;
            if (HalfPipeTimeInAir < HalfPipeTimeToLand) {
                float timeFraction = HalfPipeTimeInAir / HalfPipeTimeToLand;
                float fraction = HalfPipeAngleSpline.evaluate(timeFraction);
                tquat rotation;
                {
                    tquat axisAngle;
                    axisAngle.setAxisAngle(HalfPipeRotator, fraction * HalfPipeRotatorAngle);
                    rotation = axisAngle;
                }
                HalfPipeNewLook = rotation.xform(HalfPipeInboundLook);
                HalfPipeOut = fraction * HalfPipeFullOut;
            }
            float blend = ps2_max(ps2_min((HalfPipeTimeInAir / (HalfPipeTimeToLand * 0.3f)), 1.0f), 0.0f);
            blend = smoothStep_0_to_1(blend);
            CamTargetPos = (1.0f - blend) * CamTargetPos + blend * setup.getTPos();
            Position = CamTargetPos - HalfPipeNewLook + HalfPipeOut;
        }
    } else if (0.0f < HalfPipeBlendOutTimeLeft) {
        float timeLeft = ps2_max((HalfPipeBlendOutTimeLeft - TICK_DT), 0.0f); // g++ maximum
        float fraction = timeLeft / blendOutTime;
        HalfPipeBlendOutTimeLeft = timeLeft;
        fraction = smoothStep_0_to_1(fraction);
        t4Vector oldTarget = CamTargetPos;
        CamTargetPos = (1.0f - fraction) * CamTargetPos + fraction * setup.getTPos();
        Position = (1.0f - fraction) * Position + fraction * (setup.getTPos() - HalfPipeNewLook + HalfPipeOut);
        HalfPipeBlendOutLastLook = CamTargetPos - Position;
        HalfPipeBlendOutLastTargetDelta = CamTargetPos - oldTarget;
        HalfPipeCrossBlendFullTime = HalfPipeCrossBlendTime = HalfPipeBlendOutTimeLeft;
    }
    if (DoingHalfPipeCam && 0.0f < HalfPipeCrossBlendTime && 0.0f < HalfPipeCrossBlendFullTime) {
        float timeLeft = ps2_max((HalfPipeCrossBlendTime - TICK_DT), 0.0f); // g++ maximum
        float fraction = timeLeft / HalfPipeCrossBlendFullTime;
        HalfPipeCrossBlendTime = timeLeft;
        fraction = smoothStep_0_to_1(fraction);
        t4Vector look = CamTargetPos - Position;
        t4Vector blendedLook = fraction * HalfPipeBlendOutLastLook + (1.0f - fraction) * look;
        CamTargetPos += fraction * HalfPipeBlendOutLastTargetDelta;
        Position = CamTargetPos - blendedLook;
    }
    t4Vector look = CamTargetPos - Position;
    float minDist = ~startLook * 0.6f;
    float length = ~look;
    if (length < minDist) {
        if (1.0f < length) {
            look *= minDist / length;
            Position = CamTargetPos - look;
        } else {
            Position = startPosition;
        }
    }
    verify();
}

// 98.48%: register choice in two 128-bit copies. See docs/problematic_functions.md.
// Swings the camera around the target about the vertical axis, keeping its distance and height.
void cLookAtChaseAlgorithm::updateRotation(float angle)
{
    const t4Vector& xAxis = t4Vector::XAxis;
    t4Vector offset = CamTargetPos - Position;
    t4Vector direction = xAxis;
    float height = offset.z;
    offset.z = 0.0f;
    float distance = ~offset;
    if (offset.z < distance) {
        direction *= distance;
        direction.z = height;
        tquat rotation;
        {
            tquat turn;
            turn.setAxisAngle(t4Vector::ZAxis, angle);
            rotation = turn;
        }
        t4Vector rotated = rotation.xform(direction);
        Position = CamTargetPos - rotated;
    }
    verify();
}

void cLookAtChaseAlgorithm::setupCameraShake(float time, float timeRange, float size)
{
    ShakeNextXTime = time + timeRange * frand(1.0f);
    ShakeNextYTime = time + timeRange * frand(1.0f);
    ShakeNextZTime = time + timeRange * frand(1.0f);
    float zSize = size * 1.6f;
    ShakeXTarget = frand(-size, size);
    ShakeYTarget = frand(-size, size);
    ShakeZTarget = frand(-zSize, zSize);
    ShakeLastXTarget = 0.0f;
    ShakeLastYTarget = 0.0f;
    ShakeLastZTarget = 0.0f;
    ShakeXCounter = 0.0f;
    ShakeYCounter = 0.0f;
    ShakeZCounter = 0.0f;
    time *= 0.5f;
    timeRange *= 0.5f;
    size *= 0.5f;
    zSize *= 0.5f;
    SecondaryShakeNextXTime = time + timeRange * frand(1.0f);
    SecondaryShakeNextYTime = time + timeRange * frand(1.0f);
    SecondaryShakeNextZTime = time + timeRange * frand(1.0f);
    SecondaryShakeXTarget = frand(-size, size);
    SecondaryShakeYTarget = frand(-size, size);
    SecondaryShakeZTarget = frand(-zSize, zSize);
    SecondaryShakeLastXTarget = 0.0f;
    SecondaryShakeLastYTarget = 0.0f;
    SecondaryShakeLastZTarget = 0.0f;
    SecondaryShakeXCounter = 0.0f;
    SecondaryShakeYCounter = 0.0f;
    SecondaryShakeZCounter = 0.0f;
    ShakingLastFrame = false;
    ShakeBlendOutTime = 0.0f;
}

// 0 below lo, 1 above hi, and the smoothed fraction of the way to hi in between (a global helper in the PSP build,
// through smoothTransition). Retail divides by hi alone, so it is only right for lo = 0, which every caller passes.
static inline float smoothStep(const float lo, const float hi, const float x)
{
    if (lo <= x) {
        if (x <= hi) {
            float t = x / hi;
            float s = 3.0f * (t * t) - 2.0f * t * (t * t);
            if (s > 1.0f) {
                s = 1.0f;
            }
            return s;
        }
        return 1.0f;
    }
    return 0.0f;
}

// Shakes the look-at point: each axis blends between random targets picked at random intervals, plus a secondary
// shake at half the time and size. When the shake stops it fades out over two seconds. With useDistance, the size
// grows with the distance to the target, up to 150. On the PS2 only the main shake's counters advance.
void cLookAtChaseAlgorithm::updateCameraShake(bool shaking, bool useDistance, float base, float spread,
                                              float variance)
{
    const float kBlendOutTime = 2.0f;
    if (shaking) {
        ShakeBlendOutTime = 0.0f;
    } else if (ShakingLastFrame) {
        ShakeBlendOutTime = kBlendOutTime;
    }
    ShakingLastFrame = shaking;
    if (ShakeBlendOutTime > 0.0f) {
        ShakeBlendOutTime = ps2_max((ShakeBlendOutTime - TICK_DT), 0.0f); // g++ max operator; fMax does not match here
    }
    float blend = ShakeBlendOutTime > 0.0f ? ShakeBlendOutTime / kBlendOutTime : 1.0f;
    if (!shaking && !(ShakeBlendOutTime > 0.0f)) {
        return;
    }
    ShakeXCounter += TICK_DT;
    ShakeYCounter += TICK_DT;
    ShakeZCounter += TICK_DT;
    if (ShakeXCounter > ShakeNextXTime) {
        ShakeNextXTime = base + spread * frand(1.0f);
        ShakeLastXTarget = ShakeXTarget;
        ShakeXTarget = frand(-variance, variance);
        ShakeXCounter -= ShakeNextXTime;
    }
    if (ShakeYCounter > ShakeNextYTime) {
        ShakeNextYTime = base + spread * frand(1.0f);
        ShakeLastYTarget = ShakeYTarget;
        ShakeYTarget = frand(-variance, variance);
        ShakeYCounter -= ShakeNextYTime;
    }
    float zVariance = variance * 1.6f;
    if (ShakeZCounter > ShakeNextZTime) {
        ShakeNextZTime = base + spread * frand(1.0f);
        ShakeLastZTarget = ShakeZTarget;
        ShakeZTarget = frand(-zVariance, zVariance);
        ShakeZCounter -= ShakeNextZTime;
    }
    float secondaryVariance = variance * 0.5f;
    float secondaryBase = base * 0.5f;
    float secondarySpread = spread * 0.5f;
    zVariance *= 0.5f;
    if (SecondaryShakeXCounter > SecondaryShakeNextXTime) {
        SecondaryShakeNextXTime = secondaryBase + secondarySpread * frand(1.0f);
        SecondaryShakeLastXTarget = SecondaryShakeXTarget;
        SecondaryShakeXTarget = frand(-secondaryVariance, secondaryVariance);
        SecondaryShakeXCounter -= SecondaryShakeNextXTime;
    }
    if (SecondaryShakeYCounter > SecondaryShakeNextYTime) {
        SecondaryShakeNextYTime = secondaryBase + secondarySpread * frand(1.0f);
        SecondaryShakeLastYTarget = SecondaryShakeYTarget;
        SecondaryShakeYTarget = frand(-secondaryVariance, secondaryVariance);
        SecondaryShakeYCounter -= SecondaryShakeNextYTime;
    }
    if (SecondaryShakeZCounter > SecondaryShakeNextZTime) {
        SecondaryShakeNextZTime = secondaryBase + secondarySpread * frand(1.0f);
        SecondaryShakeLastZTarget = SecondaryShakeZTarget;
        SecondaryShakeZTarget = frand(-zVariance, zVariance);
        SecondaryShakeZCounter -= SecondaryShakeNextZTime;
    }
    float x = smoothStep(0.0f, ShakeNextXTime, ShakeXCounter);
    float y = smoothStep(0.0f, ShakeNextYTime, ShakeYCounter);
    float z = smoothStep(0.0f, ShakeNextZTime, ShakeZCounter);
    float secondaryX = smoothStep(0.0f, SecondaryShakeNextXTime, SecondaryShakeXCounter);
    float secondaryY = smoothStep(0.0f, SecondaryShakeNextYTime, SecondaryShakeYCounter);
    float secondaryZ = smoothStep(0.0f, SecondaryShakeNextZTime, SecondaryShakeZCounter);
    float shakeX = x * ShakeXTarget + (1.0f - x) * ShakeLastXTarget;
    float shakeY = y * ShakeYTarget + (1.0f - y) * ShakeLastYTarget;
    float shakeZ = z * ShakeZTarget + (1.0f - z) * ShakeLastZTarget;
    shakeX += secondaryX * SecondaryShakeXTarget + (1.0f - secondaryX) * SecondaryShakeLastXTarget;
    shakeY += secondaryY * SecondaryShakeYTarget + (1.0f - secondaryY) * SecondaryShakeLastYTarget;
    shakeZ += secondaryZ * SecondaryShakeZTarget + (1.0f - secondaryZ) * SecondaryShakeLastZTarget;
    float size;
    if (useDistance && ~(CamTargetPos - Position) <= 150.0f) {
        size = ~(CamTargetPos - Position) * 0.1f;
    } else {
        size = 15.0f;
    }
    CamTargetPos += (blend * size) * t4Vector(shakeX, shakeY, shakeZ, 0.0f);
}

void cLookAtChaseAlgorithm::doRaceCamFinalPhase(bool snap)
{
    cRaceCamFinalPhaseData data;
    getRaceCamFinalPhaseData(&data);
    calcPitchHeading(false);
    if (data.DoPitchBlending) {
        updatePitchBlending(data.PitchBlendingMaxAngleUp, data.PitchBlendingMaxAngleDown,
                            data.PitchBlendingSmoothnessUp, data.PitchBlendingSmoothnessDown);
    }
    updateDebugCam();
    calcPose();
}

// Eases Pitch toward its last value, using the up or the down smoothness. When the camera turns further than the
// allowed angle from where it looked at its target, the blend is weakened so it can catch up. The camera target is
// then moved to the point on the new look line nearest the rider.
void cLookAtChaseAlgorithm::updatePitchBlending(float maxAngleUp, float maxAngleDown, float smoothnessUp,
                                                float smoothnessDown)
{
    bool up = LastPitch < Pitch;
    float smoothness, maxAngle;
    if (up) {
        smoothness = smoothnessDown;
        maxAngle = maxAngleDown;
    } else {
        smoothness = smoothnessUp;
        maxAngle = maxAngleUp;
    }
    smoothness = tickKeep(smoothness);
    float oldPitch = Pitch;
    Pitch = smoothness * LastPitch + (1.0f - smoothness) * oldPitch;

    t4Vector toTarget = CamTargetPos - Position;
    t4Vector look;
    calcLookVectorFromPitchAndHeading(&look);
    float angle = angleInRadians(toTarget, look);

    float limit = maxAngle * 0.017453294f;
    float historyFactor;
    if (limit < angle) {
        historyFactor = smoothness / (angle / limit);
    } else {
        historyFactor = smoothness;
    }
    LastPitch = Pitch = historyFactor * LastPitch + (1.0f - historyFactor) * oldPitch;

    t4Vector newLook;
    calcLookVectorFromPitchAndHeading(&newLook);
    t4Vector offset = Target->getPosition() - Position;
    t4Vector along = newLook * ((offset * newLook) / (newLook * newLook));
    CamTargetPos = Position + along;
    verify();
}

void cLookAtChaseAlgorithm::updateDebugCam()
{
    verify();
}

void cLookAtChaseAlgorithm::setupInitialCamDir(float behind, float above)
{
    LastCamDir = behind * Target->getFront();
    const t4Vector& zAxis = t4Vector::ZAxis;
    LastCamDir -= above * zAxis;
    LastCamDir.normalizeInPlace();
}

// Sets Pitch and Heading from the direction to the look-at point.
void cLookAtChaseAlgorithm::calcPitchHeading(bool snap)
{
    float& heading = Heading;
    t4Vector toTarget = CamTargetPos - Position;
    t4Vector look = toTarget;
    float height = look.z;
    look.z = 0.0f;
    float length = ~look;
    Pitch = -EA::Math::fATan(height / length);
    if (0.0f < length) {
        heading = 0.0f < look * t4Vector::YAxis ? angleInRadians(look, t4Vector::XAxis)
                                                : 6.2831855f - angleInRadians(look, t4Vector::XAxis);
    } else {
        Heading = 0.0f;
    }
}

// The camera's look direction: the X axis turned by the pitch about Y, then by the heading about Z.
void cLookAtChaseAlgorithm::calcLookVectorFromPitchAndHeading(t4Vector* look)
{
    t4Matrix rotation;
    rotation.setIdentity();
    rotation.preRotate(t4Vector::YAxis, -Pitch);
    rotation.preRotate(t4Vector::ZAxis, -Heading);
    *look = rotation.getXAxis();
}

// Puts the camera straight behind the rider for this view and resets all the smoothing state.
void cLookAtChaseAlgorithm::snap(int viewIndex)
{
    if (viewIndex != Target->getRider()->getAIIndex()) {
        return;
    }
    t4Vector front = Target->getFront();
    t4Vector velocity = Target->getVelocity();
    LastViewScalar = 1.0f;
    SecondsSinceLastHandplant = 10.0f;
    FramesSinceHandplant = 5000;
    LastHeight = 0.0f;
    DoingHalfPipeCam = false;
    HalfPipeCamInitialized = false;
    LastRailMove = t4Vector::Zero;
    LastHalfPipeMove = t4Vector::Zero;
    LastHalfPipeDistCorrection = t4Vector::Zero;
    LastCamDir = front;
    LastDrop = getRestDrop();
    ExtraBoostDist = 0.0f;
    LastBoostWarp = 0.0f;
    LastLookaheadSkew = t4Vector::ZAxis % front;
    LastCameraSwing = 0.0f;
    AirCamSetupCountdown = -1;
    JiggleFrameCount = 0;
    BoostingLastFrame = false;
    AirSplineScalar = 0.0f;
    ApplyingAirFunc = false;
    LastCrouchFactor = 0.0f;
    LastTargetCrouchFactor = 0.0f;
    LastAirPositionDelta = 0.0f;
    LastAirTargetDelta = 0.0f;
    LastFullAirPositionDelta = 0.0f;
    LastFullAirTargetDelta = 0.0f;
    HitGroundSinceStartingAirFunc = true;
    ViewCamLastFactor = 0.0f;
    ApplyingFullAirFunc = false;
    AirExitSmoothness = 0.92f;
    VerticalJumpFactor = 1.0f;
    LastAirFrame = 0;
    HalfPipeBlendOutTimeLeft = 0.0f;
    HalfPipeBlendOutLastLook = t4Vector::Zero;
    HalfPipeCrossBlendFullTime = 0.0f;
    HalfPipeCrossBlendTime = 0.0f;
    LastSlowVelocity = velocity;
    SlowCamEnterLook = 250.0f * front;
    SlowCamState = CABS_BlendingOut;
    SlowCamBlend = 0.5f;
    LastHorizontalMoveLen = 0.0f;
    LastEnemyPullback = 0.0f;
    LastOriginalVel = Target->getFront();
    ShakingLastFrame = false;
    ShakeBlendOutTime = 0.0f;
    LastHandplantRise = 0.0f;
    DoSnap = false;
    SteerTime = 0.0f;
    TurningPIDFilter.reset(0.0f);
    LastDirectionVel = 2.0f * Target->getFront();
    LastHorizontalVel = velocity;
    LastHorizontalVel.z = 0.0f; // setz in the PSP build
    update();
    doRaceCamFinalPhase(true);
}

// Snaps the camera onto the rider it is following.
void cLookAtChaseAlgorithm::snapCurrent()
{
    snap(Target->getRider()->getAIIndex());
}

// The camera's pose: at Position, turned by the pitch about Y and then the heading about Z. The rotation is stored
// inverted (tquat::invert in the PSP build: the conjugate).
void cLookAtChaseAlgorithm::calcPose()
{
    t4Matrix m;
    // The reference is taken before setIdentity: retail forms &Position first and reads it through that
    // register in translate (combine cannot merge the address back across the volatile asm of setIdentity).
    t4Vector& position = Position;
    position.w = 1.0f;
    m.setIdentity();
    m.translate(position);
    m.preRotate(t4Vector::YAxis, -Pitch);
    m.preRotate(t4Vector::ZAxis, -Heading);
    CalculatedPose = tPose(m);
    tquat q;
    q = tQuaternion(CalculatedPose.Q.w, -CalculatedPose.Q.x, -CalculatedPose.Q.y, -CalculatedPose.Q.z);
    CalculatedPose.Q = q;
}

tPose cLookAtChaseAlgorithm::getPose()
{
    return CalculatedPose;
}

// The static initialiser, which GCC builds from the statics at the top of this file, cfm_sav.h's colours and
// worldpainterquery.h's region types. Its symbol and its $I stub (func_00168298) get these names through
// config/static_inits.txt.

void cCameraAlgorithm::snap(int viewIndex)
{
}

void cCameraAlgorithm::snapCurrent()
{
}

void cCameraAlgorithm::update()
{
}

float cCameraAlgorithm::getDefaultView()
{
    return EA::Math::kPi * 0.25f;
}

t4Vector cCameraAlgorithm::getTargetPos()
{
    return t4Vector::Zero;
}

void cCameraAlgorithm::getRaceCamFinalPhaseData(cRaceCamFinalPhaseData* data)
{
}

void cCameraAlgorithm::doRaceCamFinalPhase(bool finalPhase)
{
}

void cCameraAlgorithm::updateAlgorithm(bool ignoreCollisions)
{
    update();
}

void cCameraAlgorithm::notifyMoveZ(bool moveZ)
{
}

bool cCameraAlgorithm::shouldSnapOnUpdate()
{
    return false;
}

t4Vector cChaseAlgorithm::getTargetPos()
{
    return CamTargetPos;
}

bool cLookAtChaseAlgorithm::shouldSnapOnUpdate()
{
    return DoSnap;
}

void cCameraAlgorithm::setAlgorithmType(eCamAlgoType type)
{
    AlgorithmType = type;
}

eCamAlgoType cCameraAlgorithm::getAlgorithmType()
{
    return AlgorithmType;
}

void cSimpleCamera::update()
{
    updateCamMat();
}

float cSimpleCamera::getFOV()
{
    return View;
}

float cSimpleCamera::getNear()
{
    return Near;
}

float cSimpleCamera::getFar()
{
    return Far;
}

const t4Matrix& cSimpleCamera::getCamMat()
{
    return CamMat;
}

const t4Vector& cSimpleCamera::getPosition()
{
    return Pose.P;
}

const tPose& cSimpleCamera::getPose()
{
    return Pose;
}

t4Vector& cSimpleCamera::getDirection()
{
    return Direction;
}

void cSimpleCamera::setPose(const tPose& pose)
{
    Pose = pose;
}

void cSimpleCamera::setFOV(float view)
{
    View = view;
}

void cSimpleCamera::setMinNear(float nearPlane)
{
    MinNear = nearPlane;
}

void cSimpleCamera::setMaxFOV(float maxView)
{
    MaxView = maxView;
}

cCameraController* cCamera::getCurrentController()
{
    return Controller;
}

// Snaps the camera behind and above its rider when it is too close to the target or far off.
// 97.78%: only the t4Vector::ZAxis address set-up differs (see docs/problematic_functions.md).
void cLookAtChaseAlgorithm::verify()
{
    float minDistance = 20.0f;
    t4Vector delta = CamTargetPos - Position;
    float distance = ~delta;
    if (distance < minDistance || distance > 1.0e20f) {
        t4Vector front = Target->getRider()->getFront();
        t4Vector targetPos = Target->getPosition();
        int one = 1;
        float liftHeight = 50.0f;
        t4Vector position = targetPos - front * 200.0f + t4Vector::ZAxis * liftHeight;
        Position = position;
        CamTargetPos = targetPos;
        DoSnap = one;
    }
}

} // namespace ssx::online::ssx3::game
