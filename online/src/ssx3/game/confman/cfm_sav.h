// Copied from SSX 3 (the decomp's src/confman/cfm_sav.h).
#ifndef CFM_SAV_H
#define CFM_SAV_H

#include "outside.h"

namespace ssx::online::ssx3::game {

// The race display's colours.
namespace cfm_sav {
    static const tARGB FE_HUD_BigRadio_kBigRadioTextGeneralColour = tARGB(1.0f, 0.0f, 0.0f, 0.0f);
    static const tARGB FE_HUD_BigRadio_kBigRadioTextHeaderColour = tARGB(1.0f, 0.0f, 0.0f, 0.0f);
    static const tARGB FE_HUD_BigRadio_kBigRadioTextSongColour = tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    static const tARGB FE_HUD_Bonus_kBonusIncreaseAnimColour = tARGB(1.0f, 0.5f, 1.0f, 0.5f);
    static const tARGB FE_HUD_Bonus_kComboIncreaseAnimColour = tARGB(1.0f, 0.5f, 1.0f, 0.5f);
    static const tARGB FE_HUD_Bonus_kEarnBonusConfirmAnimColour = tARGB(1.0f, 0.5f, 1.0f, 0.5f);
    static const tARGB FE_HUD_Boost_kBoostBarHighColour = tARGB(1.0f, 0.782812f, 0.061719f, 0.039844f);
    static const tARGB FE_HUD_Boost_kBoostBarLowColour = tARGB(1.0f, 1.0f, 0.798826f, 0.0f);
    static const tARGB FE_HUD_Boost_kBoostBarMidColour = tARGB(0.988671f, 0.92305f, 0.343117f, 0.0f);
    static const tARGB FE_HUD_Boost_kUberPowerGlowColour = tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    static const tARGB FE_HUD_Boost_kUberGlowColourLevel1 = tARGB(1.0f, 1.0f, 0.797643f, 0.0f);
    static const tARGB FE_HUD_Boost_kUberGlowColourLevel2 = tARGB(1.0f, 0.922267f, 0.341797f, 0.0f);
    static const tARGB FE_HUD_Boost_kUberGlowColourLevel3 = tARGB(1.0f, 0.784764f, 0.060547f, 0.040625f);
    static const tARGB FE_HUD_Boost_kUberGlowColourLevel4 = tARGB(1.0f, 0.8f, 0.45f, 1.0f);
    static const tARGB FE_HUD_Collectibles_kGetCollectibleCountChangeColour = tARGB(1.0f, 0.328126f, 1.0f, 0.353906f);
    static const tARGB FE_HUD_Finish_kFinishResultsMsgColour = tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    static const tARGB FE_HUD_GeneralStatus_kRiderStatusValueMsgColour = tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    static const tARGB FE_HUD_Mail_kMailColourHilite = tARGB(1.0f, 0.861329f, 0.381248f, 0.0f);
    static const tARGB FE_HUD_Mail_kMailColourNormal = tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    static const tARGB FE_HUD_Mission_kMissionStatusCompleteColour = tARGB(1.0f, 0.324438f, 1.0f, 0.0f);
    static const tARGB FE_HUD_Mission_kMissionIDColour = tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    static const tARGB FE_HUD_Mission_kMissionStatusIncompleteColour = tARGB(1.0f, 1.0f, 0.0f, 0.0f);
    static const tARGB FE_HUD_Net_kMessageBkgdColour = tARGB(0.700706f, 0.0f, 0.0f, 0.0f);
    static const tARGB FE_HUD_OppPointDiff_kOppPointDiffAheadColour = tARGB(1.0f, 0.782853f, 0.061406f, 0.041463f);
    static const tARGB FE_HUD_OppPointDiff_kOppPointDiffBehindColour = tARGB(1.0f, 0.324876f, 1.0f, 0.352801f);
    static const tARGB FE_HUD_OppPointDiff_kOppPointDiffJustBehindColour = tARGB(1.0f, 1.0f, 0.797736f, 0.0f);
    static const tARGB FE_HUD_PtChallenge_kPtChallengeSuccessColour = tARGB(1.0f, 0.493749f, 1.0f, 0.491797f);
    static const tARGB FE_HUD_SlopeStyle_kSSPlayerRankBoxColour = tARGB(1.0f, 1.0f, 0.0f, 0.0f);
    static const tARGB FE_HUD_Time_kTimeExpiryWarningColour = tARGB(1.0f, 1.0f, 0.0f, 0.0f);
    static const tARGB FE_HUD_Trick_kLandTrickPointColourPeak = tARGB(1.0f, 0.327342f, 1.0f, 0.353905f);
    static const tARGB FE_HUD_Trick_kLandRepeatTrickPointColourPeak = tARGB(1.0f, 1.0f, 0.061f, 0.039f);
    static const tARGB FE_HUD_Trick_kTrickColourLevel1 = tARGB(1.0f, 1.0f, 0.799998f, 0.0f);
    static const tARGB FE_HUD_Trick_kTrickColourLevel2 = tARGB(1.0f, 0.958984f, 0.614379f, 0.0f);
    static const tARGB FE_HUD_Trick_kTrickColourLevel3 = tARGB(1.0f, 0.928515f, 0.339984f, 0.0f);
    static const tARGB FE_HUD_Trick_kTrickColourLevel4 = tARGB(1.0f, 0.873825f, 0.249317f, 0.017578f);
    static const tARGB FE_HUD_Trick_kTrickColourLevel5 = tARGB(1.0f, 0.784374f, 0.061328f, 0.039453f);
    static const tARGB FE_HUD_Trick_kTrickMultAnimColour = tARGB(1.0f, 0.0f, 1.0f, 0.0f);
    static const tARGB FE_HUD_WipeoutMeter_kWipeoutRecoverFillColour = tARGB(1.0f, 1.0f, 0.0f, 0.0f);

    // The sun's lens flares (confman/cfm_sav_render.h).
    static const tARGB Render_Halo_SUN_LENS0_kLens0Colour = tARGB(0.499868f, 1.0f, 1.0f, 0.0f);
    static const tARGB Render_Halo_SUN_LENS1_kLens1Colour = tARGB(0.129517f, 1.0f, 1.0f, 0.0f);
    static const tARGB Render_Halo_SUN_LENS2_kLens2Colour = tARGB(0.224269f, 0.940231f, 0.542506f, 0.000403f);
    static const tARGB Render_Halo_SUN_LENS3_kLens3Colour = tARGB(0.465208f, 0.321705f, 0.994344f, 0.0f);
    static const tARGB Render_Halo_SUN_LENS4_kLens4Colour = tARGB(0.177926f, 1.0f, 1.0f, 0.0f);
    static const tARGB Render_Halo_SUN_LENS5_kLens5Colour = tARGB(0.441174f, 0.413886f, 0.321126f, 0.439824f);
    static const tARGB Render_Halo_SUN_LENS6_kLens6Colour = tARGB(0.500997f, 0.248496f, 1.0f, 1.0f);
    static const tARGB Render_Halo_SUN_LENS7_kLens7Colour = tARGB(0.276873f, 0.639562f, 0.134239f, 0.0f);
    static const tARGB Render_Halo_SUN_LENS8_kLens8Colour = tARGB(0.893644f, 0.526347f, 0.505145f, 0.86873f);
} // namespace cfm_sav

} // namespace ssx::online::ssx3::game

#endif /* CFM_SAV_H */
