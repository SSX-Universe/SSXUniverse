// Copied from SSX 3 (the decomp's src/camera/race/allspinchasealgo.cpp).
#include "common.h"
#include "eamath.h"
#include "camera/cameraalgorithms.h"
#include "camera/cameratarget.h"
#include "ai/rider.h"
#include "confman/cmcamera.h"

namespace ssx::online::ssx3::game {

cSPOKEChaseAlgorithm::cSPOKEChaseAlgorithm()
{
    AlgorithmType = CAMERA_ALGORITHM_CHASE_SPOKE;
}

cSPOKEChaseAlgorithm::~cSPOKEChaseAlgorithm()
{
}

// The same constants as cSUPERPIPEChaseAlgorithm's (vtable slots and gp literals line up).
float cSPOKEChaseAlgorithm::getRestDrop()
{
    return 61.68796f;
}

void cSPOKEChaseAlgorithm::getRaceCamFinalPhaseData(cRaceCamFinalPhaseData* data)
{
    data->PitchBlendingMaxAngleDown = cfm_sav::Camera_Chase_Common_Pitch_kMaxPitchBlendAngleDown_COMMON;
    data->PitchBlendingMaxAngleUp = cfm_sav::Camera_Chase_Common_Pitch_kMaxPitchBlendAngleUp_COMMON;
    data->PitchBlendingSmoothnessDown = 0.84256876f;
    data->PitchBlendingSmoothnessUp = 0.9264263f;
    data->DoPitchBlending = true;
}

// The rider's position, pulled 80% of the way to the camera target's.
t4Vector cSPOKEChaseAlgorithm::getRiderPosition()
{
    return Target->getRider()->getPosition() * (1.0f - 0.8f) + Target->getPosition() * 0.8f;
}

// 250 behind the eased look direction (the rider's velocity, or the handplant's tangent) and 30 up.
t4Vector cSPOKEChaseAlgorithm::getDesiredPosition(const t4Vector& velocity)
{
    t4Vector dir;
    if (Target->getRider()->getMotionState() == MS_Handplant) {
        dir = Target->getHandplantSplineTangent();
    } else {
        dir = velocity;
    }
    float length = ~dir;
    if (length < 0.01f) {
        dir = Target->getFront();
    } else {
        dir /= length;
    }
    t4Vector look = LastLookDir * tickKeep(0.96f) + dir * (1.0f - tickKeep(0.96f));
    length = ~look;
    if (length < 0.02f) {
        look = dir;
    } else {
        look /= length;
    }
    LastLookDir = look;
    t4Vector position = getRiderPosition() + t4Vector::ZAxis * 30.0f - look * 250.0f;
    return position;
}

// Eases the eye towards getDesiredPosition: the weight kept on the old eye falls from 0.988 at an eye distance of 150
// to 0 at 1500 (its square root while handplanting). The camera looks 37 above the rider.
void cSPOKEChaseAlgorithm::update()
{
    cChaseSetup setup;
    setupChaseData(setup, cfm_sav::Camera_Chase_Common_Setup_knormalVelMinSmoothness_COMMON, 0.9f, cfm_sav::Camera_Chase_Common_Setup_knormalVelStartSlope_COMMON, cfm_sav::Camera_Chase_Common_Setup_knormalVelEndSlope_COMMON, 0.85f, 0.97f, 0.1f, 0.6f);
    View = EA::Math::kPi / 4.0f;
    float keep = (1.0f - rampStep(150.0f, 1500.0f, ~(CamTargetPos - Position))) * 0.988f;
    if (Target->getRider()->getMotionState() == MS_Handplant) {
        keep = EA::Math::fSqrt(keep);
    }
    Position = keep * Position + (1.0f - keep) * getDesiredPosition(setup.TVel);
    CamTargetPos = getRiderPosition() + t4Vector::ZAxis * 37.0f;
}

void cSPOKEChaseAlgorithm::snap(int viewIndex)
{
    if (viewIndex == Target->getRider()->getAIIndex()) {
        LastLookDir = Target->getFront();
        Position = getDesiredPosition(Target->getVelocity());
        CamTargetPos = getRiderPosition() + t4Vector::ZAxis * 37.0f;
        cLookAtChaseAlgorithm::snap(viewIndex);
        setupInitialCamDir(559.744f, 300.0f);
        update();
    }
}

// Starts from the rider's flat direction of travel (its front when it is slower than 1), or the x axis.
cPOST_RACE_1ChaseAlgorithm::cPOST_RACE_1ChaseAlgorithm(cRiderCameraTarget* target)
{
    AlgorithmType = CAMERA_ALGORITHM_CHASE_POST_RACE_1;
    AgeInFrames = 0;
    StartDir = ~target->getVelocity() > 1.0f ? !target->getVelocity() : target->getFront();
    StartDir.z = 0.0f;
    float length = ~StartDir;
    if (length > 0.01f) {
        StartDir /= length;
    } else {
        StartDir = t4Vector::XAxis;
    }
}

cPOST_RACE_1ChaseAlgorithm::~cPOST_RACE_1ChaseAlgorithm()
{
}

float cPOST_RACE_1ChaseAlgorithm::getRestDrop()
{
    return 0.0f;
}

void cPOST_RACE_1ChaseAlgorithm::getRaceCamFinalPhaseData(cRaceCamFinalPhaseData* data)
{
    data->DoPitchBlending = false;
}

// Swings the camera back and forth around the rider over 1100 frames, turning StartDir about the z axis; further
// back and higher once two or more riders are allocated.
void cPOST_RACE_1ChaseAlgorithm::update()
{
    cChaseSetup setup;
    setupChaseData(setup, cfm_sav::Camera_Chase_Common_Setup_knormalVelMinSmoothness_COMMON, 0.9f, cfm_sav::Camera_Chase_Common_Setup_knormalVelStartSlope_COMMON, cfm_sav::Camera_Chase_Common_Setup_knormalVelEndSlope_COMMON, 0.85f, 0.97f, 0.1f, 0.6f);
    AgeInFrames += tickFrame60();
    AgeInFrames %= 1100;
    float phase = minradian(AgeInFrames * (1.0f / 1100.0f) * (2.0f * EA::Math::kPi));
    float angle = (1.0f - EA::Math::fCos(phase)) * 0.74827886f + -0.74827886f;
    angle = minradian(angle);
    tquat rotation;
    rotation.setrotation(t4Vector::ZAxis, angle);
    t4Vector look = rotation.xform(StartDir);
    CamTargetPos = Target->getPosition() + t4Vector::ZAxis * -3.0f;
    bool multiplayer = SSXApp->Game->AI->getNumRiders() >= 2;
    float height = 0.0f;
    if (multiplayer) {
        height = 150.0f;
    }
    float distance = 0.0f;
    if (multiplayer) {
        distance = 200.0f;
    }
    Position = CamTargetPos - look * (distance + 126.0f) + t4Vector::ZAxis * (height + -27.0f);
}

void cPOST_RACE_1ChaseAlgorithm::snap(int viewIndex)
{
    if (viewIndex == Target->getRider()->getAIIndex()) {
        cLookAtChaseAlgorithm::snap(viewIndex);
        setupInitialCamDir(100.0f, 100.0f);
        update();
    }
}

// The static initialiser, which GCC builds from cfm_sav.h's colours. Its symbol gets this name through
// config/static_inits.txt (scripts/rename_static_init.py).

} // namespace ssx::online::ssx3::game
