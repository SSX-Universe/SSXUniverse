// Copied from SSX 3 (the decomp's src/camera/race/fromfrontchasealgo.cpp), the one camera of it that races use.
#include "common.h"
#include "camera/race/fromfrontchasealgo.h"
#include "camera/cameratarget.h"
#include "ai/rider.h"
#include "confman/cmcamera.h"

namespace ssx::online::ssx3::game {

cDEFAULT_3ChaseAlgorithm::cDEFAULT_3ChaseAlgorithm()
{
    AlgorithmType = CAMERA_ALGORITHM_CHASE_DEFAULT_3;
}

cDEFAULT_3ChaseAlgorithm::~cDEFAULT_3ChaseAlgorithm()
{
}

float cDEFAULT_3ChaseAlgorithm::getRestDrop()
{
    return 61.68796f;
}

void cDEFAULT_3ChaseAlgorithm::getRaceCamFinalPhaseData(cRaceCamFinalPhaseData* data)
{
    data->PitchBlendingMaxAngleDown = cfm_sav::Camera_Chase_Common_Pitch_kMaxPitchBlendAngleDown_COMMON;
    data->PitchBlendingMaxAngleUp = cfm_sav::Camera_Chase_Common_Pitch_kMaxPitchBlendAngleUp_COMMON;
    data->PitchBlendingSmoothnessDown = 0.84256876f;
    data->PitchBlendingSmoothnessUp = 0.9264263f;
    data->DoPitchBlending = true;
}

void cDEFAULT_3ChaseAlgorithm::update()
{
    cChaseSetup setup;
    float viewSmoothness = 0.98f;
    setupChaseData(setup, cfm_sav::Camera_Chase_Common_Setup_knormalVelMinSmoothness_COMMON, 0.9f, cfm_sav::Camera_Chase_Common_Setup_knormalVelStartSlope_COMMON, cfm_sav::Camera_Chase_Common_Setup_knormalVelEndSlope_COMMON, 0.85f, 0.97f, 0.1f, 0.6f);
    setupHandplantBlend(setup);
    setupHalfPipeCam(setup);
    updateCamTarget(setup);
    setupCamDirection(setup);
    updateFollowDistance(setup, cfm_sav::Camera_Chase_DEFAULT_3_Pullback_kStoppedDistance_DEFAULT_3, 11.549837f, 76.68663f, cfm_sav::Camera_Chase_DEFAULT_3_Pullback_kBoostDist_DEFAULT_3, 1.7668397f, 0.92397803f, 0.907415f);
    updateDropWithSpeed(setup, cfm_sav::Camera_Chase_DEFAULT_3_Drop_kDropPerSpeed_DEFAULT_3, cfm_sav::Camera_Chase_DEFAULT_3_Drop_kDefaultSpeedDropRise_DEFAULT_3, cfm_sav::Camera_Chase_DEFAULT_3_Drop_kBoostDrop_DEFAULT_3, cfm_sav::Camera_Chase_DEFAULT_3_Drop_kCrouchDrop_DEFAULT_3, cfm_sav::Camera_Chase_Common_Drop_kDropHistory_COMMON);
    updateFOVWithSpeed(setup, 0.0f, cfm_sav::Camera_Chase_DEFAULT_3_FOV_kDefaultViewScalar_DEFAULT_3, 1.0f, 0.95f);
    updateHandplant(setup, cfm_sav::Camera_Chase_Common_Handplant_kSplineTangent_COMMON, cfm_sav::Camera_Chase_Common_Handplant_kSplineOffset_COMMON, cfm_sav::Camera_Chase_Common_Handplant_kSpeedToSpline_COMMON, cfm_sav::Camera_Chase_Common_Handplant_kExitHandplantDelay_COMMON, 0.0f, viewSmoothness, 0.96f, cfm_sav::Camera_Chase_Common_Handplant_kHandplantZScale_COMMON);
    updateCamTargetLate(setup, cfm_sav::Camera_Chase_DEFAULT_3_TargetHeight_kTargetUpDefault_DEFAULT_3, cfm_sav::Camera_Chase_DEFAULT_3_TargetHeight_kTargetUp_DEFAULT_3, cfm_sav::Camera_Chase_DEFAULT_3_TargetHeight_kTargetCrouchCorrection_DEFAULT_3, cfm_sav::Camera_Chase_DEFAULT_3_TargetHeight_kTargetBoostUp_DEFAULT_3, 0.9241908f);
    updateAirCam(setup, cfm_sav::Camera_Chase_DEFAULT_3_Air_kFullScalar_DEFAULT_3, cfm_sav::Camera_Chase_Common_Air_kBlendTime_COMMON, cfm_sav::Camera_Chase_DEFAULT_3_Air_kAmplitudeScalar_DEFAULT_3, cfm_sav::Camera_Chase_DEFAULT_3_Air_kAirExitSmoothness_DEFAULT_3);
    updateHalfPipeCam(setup, 1.5269116f);
    updateRailCam(setup, cfm_sav::Camera_Chase_DEFAULT_3_Rail_kRailRise_DEFAULT_3, cfm_sav::Camera_Chase_Common_Rail_kRailSmoothness_COMMON);
    updateViewCam(setup, 600.0f, 300.0f, 100.0f, viewSmoothness);
    updateSlowSpeedCam(setup, 15.0f, 1.5f, 1.5f);
}

void cDEFAULT_3ChaseAlgorithm::snap(int viewIndex)
{
    if (viewIndex == Target->getRider()->getAIIndex()) {
        cLookAtChaseAlgorithm::snap(viewIndex);
        setupInitialCamDir(559.744f, 300.0f);
        update();
    }
}

} // namespace ssx::online::ssx3::game
