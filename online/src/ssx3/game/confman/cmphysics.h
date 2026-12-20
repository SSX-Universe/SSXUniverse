// Copied from SSX 3 (the decomp's src/confman/cmphysics.h).
#ifndef CMPHYSICS_H
#define CMPHYSICS_H

namespace ssx::online::ssx3::game {

// Tuning constants (confman, namespace cfm_sav), named from the SSX 3 GameCube build's confman headers; the
// PS2 values are the same. Only the constants the decompiled code uses are listed. They fold into each
// unit's .lit4 like plain literals.
namespace cfm_sav {
    const float Physics_Air_kHardLandingKPH = 80.0f;
    const float Physics_Air_kLandSpinoutScale = 0.75003803f;
    const float Physics_Air_kMaxLateSpinAngVel = 4.4996614f;
    const float Physics_Air_kMaxSpinAngVel = 7.0003848f;
    const float Physics_Air_kMinLandStability = 0.69996232f;
    const float Physics_Air_kMinOutOf0SpinAngVel = 7.5002689f;
    const float Physics_Air_kMinOutOf360SpinAngVel = 4.9999924f;
    const float Physics_Air_kMinSpinAngVel = 2.9995594f;
    const float Physics_Air_kSpinAngVelDecay = 0.79995173f;
    const float Physics_Air_kStallSpinAngVel = 2.0001318f;
    const float Physics_Air_kTrickBoostFactor = 1.9997503f;
    const float Physics_BoostWarp_kAndrewMurphyBoostFactor = 0.1699713f;
    const float Physics_BoostWarp_kBoostWarpDig = 4.0086374f;
    const float Physics_BoostWarp_kBoostWarpWallSpeed = 1052.7748f;
    const float Physics_BoostWarp_kGetGoingBoostScalar = 1.0004451f;
    const float Physics_BoostWarp_kSlowBoostScalar = 0.49999511f;
    const float Physics_BoostWarp_kTucBoost = 56.412979f;
    const float Physics_Collision_kColBumpThresh = 39.995327f;
    const float Physics_Collision_kColFallThresh = 599.974f;
    const float Physics_Collision_kWipeoutRecoverRate = 17.002617f;
    const float Physics_Collision_kWipeoutRecoverRateFaster = 34.002766f;
    const float Physics_Collision_kWipeoutRecoverRateSlower = 8.0014954f;
    const float Physics_Cruise_kBrakePower = 3.0004208f;
    const float Physics_Cruise_kFakieFrictionScalar = 1.1147289f;
    const float Physics_Cruise_kImpassableFriction = 34.841446f;
    const float Physics_Cruise_kSlidingFriction = 999.96002f;
    const float Physics_Cruise_kUphillFriction = 0.5999583f;
    const float Physics_Handplant_kHPTimeToEasy = 0.50133842f;
    const float Physics_Jump_kHopPenalty = 0.69398826f;
    const float Physics_Jump_kMaxHopPenaltyTime = 1.3501327f;
    const float Physics_Jump_kMaxPopStrength = 25.502913f;
    const float Physics_Jump_kMaxPopStrengthSpeed = 34.998508f;
    const float Physics_Jump_kMinHopPenaltyTime = 0.53888726f;
    const float Physics_Jump_kMinPopStrength = 13.003312f;
    const float Physics_Jump_kMissedHalfPipePeakPenalty = 0.79997557f;
    const float Physics_Jump_kNaturalAirPopStrength = 0.00588234f;
    const float Physics_Jump_kPrewindRate = 5.0000272f;
    const float Physics_Jump_kPrewindRateRail = 5.0000901f;
    const float Physics_Lean_kLeanAvgRate = 12.002403f;
    const float Physics_Lean_kLeanMaxRate = 14.001209f;
    const float Physics_Lean_kLeanRatePowderDamp = 0.75613397f;
    const float Physics_Turn_kCrouchTurnRadius = 0.9955681f;
}

} // namespace ssx::online::ssx3::game

#endif
