// Copied from SSX 3 (the decomp's src/confman/cmfe.h).
#ifndef CMFE_H
#define CMFE_H

namespace ssx::online::ssx3::game {

// Tuning constants (confman, namespace cfm_sav), named from the SSX 3 GameCube build's confman headers; the
// PS2 values are the same. Only the constants the decompiled code uses are listed. They fold into each
// unit's .lit4 like plain literals.
namespace cfm_sav {
    const float FE_EquipScreen_kBoardFarPosition_X = 265.75f;
    const float FE_EquipScreen_kBoardFarPosition_Y = -1073.5f;
    const float FE_HUD_BigRadio_kBigRadioBkgdMarginHeight = 14.00235653f;
    const float FE_HUD_BigRadio_kBigRadioInfoTextScaleMult = 0.75001717f;
    const float FE_HUD_BigRadio_kBigRadioTextBreakLineHeight = 2.99987102f;
    const float FE_HUD_BigRadio_kBigRadioTextHeaderHeight = 20.99884033f;
    const float FE_HUD_Boost_kBoostBarLowThreshold = 0.40003768f;
    const float FE_HUD_Boost_kBoostBarMidThreshold = 0.79995465f;
    const float FE_HUD_Boost_kBoostBarUberCoilScaleX = 1.5807327f;
    const float FE_HUD_Boost_kBoostBarUberCoilScaleY = 1.02967143f;
    const float FE_HUD_Boost_kBoostBarUberStemScaleX = 3.8958261f;
    const float FE_HUD_Boost_kBoostBarUberStemScaleY = 1.18724489f;
    const float FE_HUD_Boost_kUberBoostGlobeGlowSizeOffset = 17.00097847f;
    const float FE_HUD_Boost_kUberGlowAlphaMax = 0.49998537f;
    const float FE_HUD_Boost_kUberGlowAlphaMin = 0.26035488f;
    const float FE_HUD_Boost_kUberGlowCycleMin = 0.02997256f;
    const float FE_HUD_Collectibles_kGetCollectibleAnimDuration = 0.43995428f;
    const float FE_HUD_Collectibles_kGetCollectibleScaleMultChangeMax = 0.19996199f;
    const float FE_HUD_Finish_kFinishResultsMsgScaleMult = 1.90757847f;
    const float FE_HUD_GeneralStatus_kRiderStatusValueMsgScaleMult = 1.00012457f;
    const float FE_HUD_Mission_kMissionIDScale = 0.77611357f;
    const float FE_HUD_Radar_kRadarLineHalfThicknessPixel = 5.49953222f;
    const float FE_HUD_Rank_kRankChangeScaleChangeMax = 0.19963631f;
    const float FE_HUD_Rank_kRankGlowDimScale = 1.81017506f;
    const float FE_HUD_SlopeStyle_kSSPlayerRankOrdinalOffsetY = 1.59958065f;
    const float FE_HUD_SlopeStyle_kSSPlayerRankScoreOffsetX = 66.99718475f;
    const float FE_HUD_Speed_kSpeedDigitsOffsetY = 14.00328732f;
    const float FE_HUD_Speed_kSpeedScaleFontOneTwoDigit = 1.36236751f;
    const float FE_HUD_Speed_kSpeedScaleFontThreeDigit = 1.12141204f;
    const float FE_HUD_Trick_kEarnPointsCashSizeUpAnimFrameEnd = 0.20715196f;
    const float FE_HUD_WipeoutMeter_kWipeoutRecoverSuccessMeterFadeOutEndFrame = 0.50003684f;
    const float FE_HUD_WipeoutMeter_kWipeoutRecoverSuccessMeterFadeOutStartFrame = 0.29996312f;
    const float FE_HUD_WipeoutMeter_kWipeoutRecoverSuccessMeterScaleMultChangeMax = 0.15003453f;
    const float FE_HUD_WipeoutMeter_kWipeoutRecoverSuccessMeterScaleMultEndFrame = 0.30002192f;
}

} // namespace ssx::online::ssx3::game

#endif
