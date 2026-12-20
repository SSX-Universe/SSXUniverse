// Copied from SSX 3 (the decomp's src/confman/cmai.h).
#ifndef CMAI_H
#define CMAI_H

namespace ssx::online::ssx3::game {

// Tuning constants (confman, namespace cfm_sav), named from the SSX 3 GameCube build's confman headers; the
// PS2 values are the same. Only the constants the decompiled code uses are listed. They fold into each
// unit's .lit4 like plain literals.
namespace cfm_sav {
    const float AI_Attribute_Landing_kLND_StabilityHi = 1.299991f;
    const float AI_BoostPowerBar_kBoostPowerBarDecayLeaky = 0.02398611f;
    const float AI_DifficultyTuner_EditRiderSkillEasy_kRider1TrickLevelEasy = 83.893082f;
    const float AI_DifficultyTuner_EditRiderSkillEasy_kRider2RidingLevelEasy = 55.804974f;
    const float AI_DifficultyTuner_EditRiderSkillEasy_kRider2TrickLevelEasy = 64.643677f;
    const float AI_DifficultyTuner_EditRiderSkillEasy_kRider3RidingLevelEasy = 40.250187f;
    const float AI_DifficultyTuner_EditRiderSkillEasy_kRider3TrickLevelEasy = 60.004498f;
    const float AI_DifficultyTuner_EditRiderSkillEasy_kRider4RidingLevelEasy = 15.542302f;
    const float AI_DifficultyTuner_EditRiderSkillEasy_kRider4TrickLevelEasy = 52.004955f;
    const float AI_DifficultyTuner_EditRiderSkillEasy_kRider5RidingLevelEasy = 7.9548321f;
    const float AI_DifficultyTuner_EditRiderSkillEasy_kRider5TrickLevelEasy = 35.020264f;
    const float AI_DifficultyTuner_EditRiderSkillHard_kRider2RidingLevelHard = 84.9981f;
    const float AI_DifficultyTuner_EditRiderSkillHard_kRider2TrickLevelHard = 82.682487f;
    const float AI_DifficultyTuner_EditRiderSkillHard_kRider3RidingLevelHard = 74.998726f;
    const float AI_DifficultyTuner_EditRiderSkillHard_kRider3TrickLevelHard = 70.82238f;
    const float AI_DifficultyTuner_EditRiderSkillHard_kRider4RidingLevelHard = 54.995834f;
    const float AI_DifficultyTuner_EditRiderSkillHard_kRider4TrickLevelHard = 59.944065f;
    const float AI_DifficultyTuner_EditRiderSkillHard_kRider5RidingLevelHard = 29.981434f;
    const float AI_DifficultyTuner_EditRiderSkillHard_kRider5TrickLevelHard = 46.998772f;
    const float AI_DifficultyTuner_EditRiderSkill_kRider1TrickLevel = 86.915398f;
    const float AI_DifficultyTuner_EditRiderSkill_kRider2RidingLevel = 80.389145f;
    const float AI_DifficultyTuner_EditRiderSkill_kRider2TrickLevel = 79.599838f;
    const float AI_DifficultyTuner_EditRiderSkill_kRider3RidingLevel = 51.007576f;
    const float AI_DifficultyTuner_EditRiderSkill_kRider3TrickLevel = 68.901237f;
    const float AI_DifficultyTuner_EditRiderSkill_kRider4RidingLevel = 46.601898f;
    const float AI_DifficultyTuner_EditRiderSkill_kRider4TrickLevel = 56.843075f;
    const float AI_DifficultyTuner_EditRiderSkill_kRider5RidingLevel = 14.000701f;
    const float AI_DifficultyTuner_EditRiderSkill_kRider5TrickLevel = 42.441044f;
    const float AI_PathFollowing_kFirstTimeWCDropHeight = 2999.9426f;
}

} // namespace ssx::online::ssx3::game

#endif
