// Copied from SSX 3 (the decomp's src/confman/cfm_def.h).
#ifndef CFM_DEF_H
#define CFM_DEF_H

#include "common.h"
#include "outside.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

// The tunables' default values (PSP cfm_def::*), one copy each: the physics curves' keys (four (x, y) keys
// each, defined by the AI unit's initialiser), the FE_HUD colours (the front end's) and the Render colours. The
// units that keep a copy of a colour (cfm_sav.h) define it next to its default.
namespace cfm_def {
    extern t2Vector Physics_BoardPress_kBPEasyBalanceRate_data[4];
    extern t2Vector Physics_BoardPress_kBPHardBalanceRate_data[4];
    extern t2Vector Physics_Cruise_kPowderTiltBwd_data[4];
    extern t2Vector Physics_Turn_kMaxTurnKickAngle_data[4];
    extern t2Vector Physics_Turn_kKickAngleSpeed_data[4];
    extern t2Vector Physics_Turn_kDigMult_data[4];
    extern t2Vector Physics_Turn_kSteerTuneMinAttribEffect_data[4];
    extern t2Vector Physics_Turn_kSteerTuneMaxAttribEffect_data[4];
    extern t2Vector Physics_Turn_kLowSpeedRotation_data[4];
    extern tARGB FE_HUD_Boost_kUberGlowColourLevel1;
    extern tARGB FE_HUD_Boost_kUberGlowColourLevel2;
    extern tARGB FE_HUD_Boost_kUberGlowColourLevel3;
    extern tARGB FE_HUD_Boost_kUberGlowColourLevel4;
    extern tARGB FE_HUD_Boost_kUberPowerGlowColour;
    extern tARGB FE_HUD_Boost_kBoostBarLowColour;
    extern tARGB FE_HUD_Boost_kBoostBarMidColour;
    extern tARGB FE_HUD_Boost_kBoostBarHighColour;
    extern tARGB FE_HUD_Trick_kLandTrickPointColourPeak;
    extern tARGB FE_HUD_Trick_kLandRepeatTrickPointColourPeak;
    extern tARGB FE_HUD_Trick_kTrickColourLevel1;
    extern tARGB FE_HUD_Trick_kTrickColourLevel2;
    extern tARGB FE_HUD_Trick_kTrickColourLevel3;
    extern tARGB FE_HUD_Trick_kTrickColourLevel4;
    extern tARGB FE_HUD_Trick_kTrickColourLevel5;
    extern tARGB FE_HUD_Trick_kTrickMultAnimColour;
    extern tARGB FE_HUD_SlopeStyle_kSSPlayerRankBoxColour;
    extern tARGB FE_HUD_Collectibles_kGetCollectibleCountChangeColour;
    extern tARGB FE_HUD_WipeoutMeter_kWipeoutRecoverFillColour;
    extern tARGB FE_HUD_Time_kTimeExpiryWarningColour;
    extern tARGB FE_HUD_BigRadio_kBigRadioTextHeaderColour;
    extern tARGB FE_HUD_BigRadio_kBigRadioTextSongColour;
    extern tARGB FE_HUD_BigRadio_kBigRadioTextGeneralColour;
    extern tARGB FE_HUD_PtChallenge_kPtChallengeSuccessColour;
    extern tARGB FE_HUD_Bonus_kComboIncreaseAnimColour;
    extern tARGB FE_HUD_Bonus_kBonusIncreaseAnimColour;
    extern tARGB FE_HUD_Bonus_kEarnBonusConfirmAnimColour;
    extern tARGB FE_HUD_Mail_kMailColourNormal;
    extern tARGB FE_HUD_Mail_kMailColourHilite;
    extern tARGB FE_HUD_Net_kMessageBkgdColour;
    extern tARGB FE_HUD_GeneralStatus_kRiderStatusValueMsgColour;
    extern tARGB FE_HUD_Finish_kFinishResultsMsgColour;
    extern tARGB FE_HUD_Mission_kMissionStatusCompleteColour;
    extern tARGB FE_HUD_Mission_kMissionStatusIncompleteColour;
    extern tARGB FE_HUD_Mission_kMissionIDColour;
    extern tARGB FE_HUD_OppPointDiff_kOppPointDiffBehindColour;
    extern tARGB FE_HUD_OppPointDiff_kOppPointDiffJustBehindColour;
    extern tARGB FE_HUD_OppPointDiff_kOppPointDiffAheadColour;
    extern tARGB Render_VisualFX_RenderState_ColourScale;
    extern tARGB Render_VisualFX_RenderState_kDefaultGroundColour;
    extern tARGB Render_VisualFX_RenderState_kDefaultLightMapColour;
    extern tARGB Render_Halo_SUN_kSunColour;
    extern tARGB Render_Halo_SUN_LENS0_kLens0Colour;
    extern tARGB Render_Halo_SUN_LENS1_kLens1Colour;
    extern tARGB Render_Halo_SUN_LENS2_kLens2Colour;
    extern tARGB Render_Halo_SUN_LENS3_kLens3Colour;
    extern tARGB Render_Halo_SUN_LENS4_kLens4Colour;
    extern tARGB Render_Halo_SUN_LENS5_kLens5Colour;
    extern tARGB Render_Halo_SUN_LENS6_kLens6Colour;
    extern tARGB Render_Halo_SUN_LENS7_kLens7Colour;
    extern tARGB Render_Halo_SUN_LENS8_kLens8Colour;
    extern tARGB Render_Sky_kSkyColor;
    extern tARGB Render_Irradiance_kAmbientModulate;
} // namespace cfm_def

} // namespace ssx::online::ssx3::game

#endif
