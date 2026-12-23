// Copied from SSX 3 (the decomp's src/camera/race/fromfrontchasealgo.cpp): 3 is the one that races use, 2 is
// nearer and 4 further away.
#include "common.h"
#include "camera/race/fromfrontchasealgo.h"
#include "camera/cameratarget.h"
#include "ai/rider.h"
#include "confman/cmcamera.h"

namespace ssx::online::ssx3::game {

cDEFAULT_2ChaseAlgorithm::cDEFAULT_2ChaseAlgorithm()
{
    AlgorithmType = CAMERA_ALGORITHM_CHASE_DEFAULT_2;
}

cDEFAULT_2ChaseAlgorithm::~cDEFAULT_2ChaseAlgorithm()
{
}

float cDEFAULT_2ChaseAlgorithm::getRestDrop()
{
    return cfm_sav::Camera_Chase_DEFAULT_2_Drop_kRestDrop_DEFAULT_2;
}

void cDEFAULT_2ChaseAlgorithm::getRaceCamFinalPhaseData(cRaceCamFinalPhaseData* data_outArg)
{
    data_outArg->PitchBlendingMaxAngleDown = cfm_sav::Camera_Chase_Common_Pitch_kMaxPitchBlendAngleDown_COMMON;
    data_outArg->PitchBlendingMaxAngleUp = cfm_sav::Camera_Chase_Common_Pitch_kMaxPitchBlendAngleUp_COMMON;
    data_outArg->PitchBlendingSmoothnessDown = cfm_sav::Camera_Chase_DEFAULT_2_Pitch_kPitchHistoryDown_DEFAULT_2;
    data_outArg->PitchBlendingSmoothnessUp = cfm_sav::Camera_Chase_DEFAULT_2_Pitch_kPitchHistoryUp_DEFAULT_2;
    data_outArg->DoPitchBlending = true;
}

void cDEFAULT_2ChaseAlgorithm::update()
{
    cChaseSetup setup;
    float viewSmoothness = 0.98f;
    setupChaseData(setup, cfm_sav::Camera_Chase_Common_Setup_knormalVelMinSmoothness_COMMON, 0.9f, cfm_sav::Camera_Chase_Common_Setup_knormalVelStartSlope_COMMON, cfm_sav::Camera_Chase_Common_Setup_knormalVelEndSlope_COMMON, 0.85f, 0.97f, 0.1f, 0.6f);
    setupHandplantBlend(setup);
    setupHalfPipeCam(setup);
    updateCamTarget(setup);
    setupCamDirection(setup);
    updateFollowDistance(setup, cfm_sav::Camera_Chase_DEFAULT_2_Pullback_kStoppedDistance_DEFAULT_2, cfm_sav::Camera_Chase_DEFAULT_2_Pullback_kDistPerSpeed_DEFAULT_2, cfm_sav::Camera_Chase_DEFAULT_2_Pullback_kBackReduceSpeed_DEFAULT_2, 5.25f, cfm_sav::Camera_Chase_DEFAULT_2_Pullback_kBoostBleed_DEFAULT_2, cfm_sav::Camera_Chase_DEFAULT_2_Pullback_kDistHistoryAccel_DEFAULT_2, cfm_sav::Camera_Chase_DEFAULT_2_Pullback_kDistHistoryDecel_DEFAULT_2);
    updateDropWithSpeed(setup, cfm_sav::Camera_Chase_DEFAULT_2_Drop_kDropPerSpeed_DEFAULT_2, cfm_sav::Camera_Chase_DEFAULT_2_Drop_kDefaultSpeedDropRise_DEFAULT_2, cfm_sav::Camera_Chase_DEFAULT_2_Drop_kBoostDrop_DEFAULT_2, cfm_sav::Camera_Chase_DEFAULT_2_Drop_kCrouchDrop_DEFAULT_2, cfm_sav::Camera_Chase_Common_Drop_kDropHistory_COMMON);
    updateFOVWithSpeed(setup, 0.0f, cfm_sav::Camera_Chase_DEFAULT_2_FOV_kDefaultViewScalar_DEFAULT_2, 1.0f, 0.95f);
    updateHandplant(setup, cfm_sav::Camera_Chase_Common_Handplant_kSplineTangent_COMMON, cfm_sav::Camera_Chase_Common_Handplant_kSplineOffset_COMMON, cfm_sav::Camera_Chase_Common_Handplant_kSpeedToSpline_COMMON, cfm_sav::Camera_Chase_Common_Handplant_kExitHandplantDelay_COMMON, 0.0f, viewSmoothness, 0.96f, cfm_sav::Camera_Chase_Common_Handplant_kHandplantZScale_COMMON);
    updateCamTargetLate(setup, cfm_sav::Camera_Chase_DEFAULT_2_TargetHeight_kTargetUpDefault_DEFAULT_2, cfm_sav::Camera_Chase_DEFAULT_2_TargetHeight_kTargetUp_DEFAULT_2, cfm_sav::Camera_Chase_DEFAULT_2_TargetHeight_kTargetCrouchCorrection_DEFAULT_2, cfm_sav::Camera_Chase_DEFAULT_2_TargetHeight_kTargetBoostUp_DEFAULT_2, cfm_sav::Camera_Chase_DEFAULT_2_TargetHeight_kTargetUpSmoothness_DEFAULT_2);
    updateAirCam(setup, cfm_sav::Camera_Chase_DEFAULT_2_Air_kFullScalar_DEFAULT_2, cfm_sav::Camera_Chase_Common_Air_kBlendTime_COMMON, cfm_sav::Camera_Chase_DEFAULT_2_Air_kAmplitudeScalar_DEFAULT_2, cfm_sav::Camera_Chase_DEFAULT_2_Air_kAirExitSmoothness_DEFAULT_2);
    updateHalfPipeCam(setup, cfm_sav::Camera_Chase_DEFAULT_2_HalfPipe_kHalfpipeBlendOutTime_DEFAULT_2);
    updateRailCam(setup, cfm_sav::Camera_Chase_DEFAULT_2_Rail_kRailRise_DEFAULT_2, cfm_sav::Camera_Chase_Common_Rail_kRailSmoothness_COMMON);
    updateViewCam(setup, 600.0f, 300.0f, 100.0f, viewSmoothness);
    updateSlowSpeedCam(setup, 15.0f, 1.5f, 1.5f);
}

void cDEFAULT_2ChaseAlgorithm::snap(int viewIndex)
{
    if (viewIndex == Target->getRider()->getAIIndex()) {
        cLookAtChaseAlgorithm::snap(viewIndex);
        setupInitialCamDir(cfm_sav::Camera_Chase_DEFAULT_2_Reset_kDefaultBackDist_DEFAULT_2, 300.0f);
        update();
    }
}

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

cDEFAULT_4ChaseAlgorithm::cDEFAULT_4ChaseAlgorithm()
{
    AlgorithmType = CAMERA_ALGORITHM_CHASE_DEFAULT_4;
}

cDEFAULT_4ChaseAlgorithm::~cDEFAULT_4ChaseAlgorithm()
{
}

float cDEFAULT_4ChaseAlgorithm::getRestDrop()
{
    return cfm_sav::Camera_Chase_DEFAULT_4_Drop_kRestDrop_DEFAULT_4;
}

void cDEFAULT_4ChaseAlgorithm::getRaceCamFinalPhaseData(cRaceCamFinalPhaseData* data_outArg)
{
    data_outArg->PitchBlendingMaxAngleDown = cfm_sav::Camera_Chase_Common_Pitch_kMaxPitchBlendAngleDown_COMMON;
    data_outArg->PitchBlendingMaxAngleUp = cfm_sav::Camera_Chase_Common_Pitch_kMaxPitchBlendAngleUp_COMMON;
    data_outArg->PitchBlendingSmoothnessDown = cfm_sav::Camera_Chase_DEFAULT_4_Pitch_kPitchHistoryDown_DEFAULT_4;
    data_outArg->PitchBlendingSmoothnessUp = cfm_sav::Camera_Chase_DEFAULT_4_Pitch_kPitchHistoryUp_DEFAULT_4;
    data_outArg->DoPitchBlending = true;
}

void cDEFAULT_4ChaseAlgorithm::update()
{
    cChaseSetup setup;
    float viewSmoothness = 0.98f;
    setupChaseData(setup, cfm_sav::Camera_Chase_Common_Setup_knormalVelMinSmoothness_COMMON, 0.9f, cfm_sav::Camera_Chase_Common_Setup_knormalVelStartSlope_COMMON, cfm_sav::Camera_Chase_Common_Setup_knormalVelEndSlope_COMMON, 0.85f, 0.97f, 0.1f, 0.6f);
    setupHandplantBlend(setup);
    setupHalfPipeCam(setup);
    updateCamTarget(setup);
    setupCamDirection(setup);
    updateFollowDistance(setup, cfm_sav::Camera_Chase_DEFAULT_4_Pullback_kStoppedDistance_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_Pullback_kDistPerSpeed_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_Pullback_kBackReduceSpeed_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_Pullback_kBoostDist_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_Pullback_kBoostBleed_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_Pullback_kDistHistoryAccel_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_Pullback_kDistHistoryDecel_DEFAULT_4);
    updateDropWithSpeed(setup, cfm_sav::Camera_Chase_DEFAULT_4_Drop_kDropPerSpeed_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_Drop_kDefaultSpeedDropRise_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_Drop_kBoostDrop_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_Drop_kCrouchDrop_DEFAULT_4, cfm_sav::Camera_Chase_Common_Drop_kDropHistory_COMMON);
    updateFOVWithSpeed(setup, 0.0f, cfm_sav::Camera_Chase_DEFAULT_4_FOV_kDefaultViewScalar_DEFAULT_4, 1.0f, 0.95f);
    updateHandplant(setup, cfm_sav::Camera_Chase_Common_Handplant_kSplineTangent_COMMON, cfm_sav::Camera_Chase_Common_Handplant_kSplineOffset_COMMON, cfm_sav::Camera_Chase_Common_Handplant_kSpeedToSpline_COMMON, cfm_sav::Camera_Chase_Common_Handplant_kExitHandplantDelay_COMMON, 0.0f, viewSmoothness, 0.96f, cfm_sav::Camera_Chase_Common_Handplant_kHandplantZScale_COMMON);
    updateCamTargetLate(setup, cfm_sav::Camera_Chase_DEFAULT_4_TargetHeight_kTargetUpDefault_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_TargetHeight_kTargetUp_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_TargetHeight_kTargetCrouchCorrection_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_TargetHeight_kTargetBoostUp_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_TargetHeight_kTargetUpSmoothness_DEFAULT_4);
    updateAirCam(setup, cfm_sav::Camera_Chase_DEFAULT_4_Air_kFullScalar_DEFAULT_4, cfm_sav::Camera_Chase_Common_Air_kBlendTime_COMMON, cfm_sav::Camera_Chase_DEFAULT_4_Air_kAmplitudeScalar_DEFAULT_4, cfm_sav::Camera_Chase_DEFAULT_4_Air_kAirExitSmoothness_DEFAULT_4);
    updateHalfPipeCam(setup, cfm_sav::Camera_Chase_DEFAULT_4_HalfPipe_kHalfpipeBlendOutTime_DEFAULT_4);
    updateRailCam(setup, cfm_sav::Camera_Chase_DEFAULT_4_Rail_kRailRise_DEFAULT_4, cfm_sav::Camera_Chase_Common_Rail_kRailSmoothness_COMMON);
    updateViewCam(setup, 600.0f, 300.0f, 100.0f, viewSmoothness);
    updateSlowSpeedCam(setup, 15.0f, 1.5f, 1.5f);
}

void cDEFAULT_4ChaseAlgorithm::snap(int viewIndex)
{
    if (viewIndex == Target->getRider()->getAIIndex()) {
        cLookAtChaseAlgorithm::snap(viewIndex);
        setupInitialCamDir(cfm_sav::Camera_Chase_DEFAULT_4_Reset_kDefaultBackDist_DEFAULT_4, 300.0f);
        update();
    }
}

} // namespace ssx::online::ssx3::game
