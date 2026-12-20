// Copied from SSX 3 (the decomp's src/fe/all_in_one_fe2.cpp).
#include "fe/ovstatehud.h"

#include "bx/hashname.h"
#include "confman/cfm_sav.h"

namespace ssx::online::ssx3::game {

// The race display's part of it. ONLINE: each display has tables of its own (cHUDWorld), which start as these.
extern const tARGB kUberGlowColourLevel1 = cfm_sav::FE_HUD_Boost_kUberGlowColourLevel1;
extern const tARGB kUberGlowColourLevel2 = cfm_sav::FE_HUD_Boost_kUberGlowColourLevel2;
extern const tARGB kUberGlowColourLevel3 = cfm_sav::FE_HUD_Boost_kUberGlowColourLevel3;
extern const tARGB kUberGlowColourLevel4 = cfm_sav::FE_HUD_Boost_kUberGlowColourLevel4;
extern const tARGB kUberPowerGlowColour = cfm_sav::FE_HUD_Boost_kUberPowerGlowColour;
extern const tARGB kBoostBarLowColour = cfm_sav::FE_HUD_Boost_kBoostBarLowColour;
extern const tARGB kBoostBarMidColour = cfm_sav::FE_HUD_Boost_kBoostBarMidColour;
extern const tARGB kBoostBarHighColour = cfm_sav::FE_HUD_Boost_kBoostBarHighColour;
extern const tARGB kLandTrickPointColourPeak = cfm_sav::FE_HUD_Trick_kLandTrickPointColourPeak;
extern const tARGB kLandRepeatTrickPointColourPeak = cfm_sav::FE_HUD_Trick_kLandRepeatTrickPointColourPeak;
extern const tARGB kTrickColourLevel1 = cfm_sav::FE_HUD_Trick_kTrickColourLevel1;
extern const tARGB kTrickColourLevel2 = cfm_sav::FE_HUD_Trick_kTrickColourLevel2;
extern const tARGB kTrickColourLevel3 = cfm_sav::FE_HUD_Trick_kTrickColourLevel3;
extern const tARGB kTrickColourLevel4 = cfm_sav::FE_HUD_Trick_kTrickColourLevel4;
extern const tARGB kTrickColourLevel5 = cfm_sav::FE_HUD_Trick_kTrickColourLevel5;
extern const tARGB kTrickMultAnimColour = cfm_sav::FE_HUD_Trick_kTrickMultAnimColour;
extern const tARGB kSSPlayerRankBoxColour = cfm_sav::FE_HUD_SlopeStyle_kSSPlayerRankBoxColour;
extern const tARGB kWipeoutRecoverFillColour = cfm_sav::FE_HUD_WipeoutMeter_kWipeoutRecoverFillColour;
extern const tARGB kTimeExpiryWarningColour = cfm_sav::FE_HUD_Time_kTimeExpiryWarningColour;
extern const tARGB kBigRadioTextHeaderColour = cfm_sav::FE_HUD_BigRadio_kBigRadioTextHeaderColour;
extern const tARGB kBigRadioTextSongColour = cfm_sav::FE_HUD_BigRadio_kBigRadioTextSongColour;
extern const tARGB kBigRadioTextGeneralColour = cfm_sav::FE_HUD_BigRadio_kBigRadioTextGeneralColour;
extern const tARGB kPtChallengeSuccessColour = cfm_sav::FE_HUD_PtChallenge_kPtChallengeSuccessColour;
extern const tARGB kComboIncreaseAnimColour = cfm_sav::FE_HUD_Bonus_kComboIncreaseAnimColour;
extern const tARGB kBonusIncreaseAnimColour = cfm_sav::FE_HUD_Bonus_kBonusIncreaseAnimColour;
extern const tARGB kEarnBonusConfirmAnimColour = cfm_sav::FE_HUD_Bonus_kEarnBonusConfirmAnimColour;
extern const tARGB kMailColourNormal = cfm_sav::FE_HUD_Mail_kMailColourNormal;
extern const tARGB kMailColourHilite = cfm_sav::FE_HUD_Mail_kMailColourHilite;
extern const tARGB kMessageBkgdColour = cfm_sav::FE_HUD_Net_kMessageBkgdColour;
extern const tARGB kRiderStatusValueMsgColour = cfm_sav::FE_HUD_GeneralStatus_kRiderStatusValueMsgColour;
extern const tARGB kFinishResultsMsgColour = cfm_sav::FE_HUD_Finish_kFinishResultsMsgColour;
extern const tARGB kMissionStatusCompleteColour = cfm_sav::FE_HUD_Mission_kMissionStatusCompleteColour;
extern const tARGB kMissionStatusIncompleteColour = cfm_sav::FE_HUD_Mission_kMissionStatusIncompleteColour;
extern const tARGB kMissionIDColour = cfm_sav::FE_HUD_Mission_kMissionIDColour;
extern const tARGB kOppPointDiffBehindColour = cfm_sav::FE_HUD_OppPointDiff_kOppPointDiffBehindColour;
extern const tARGB kOppPointDiffJustBehindColour = cfm_sav::FE_HUD_OppPointDiff_kOppPointDiffJustBehindColour;
extern const tARGB kOppPointDiffAheadColour = cfm_sav::FE_HUD_OppPointDiff_kOppPointDiffAheadColour;

unsigned int kHUDTextureNames[26] = {
    GetHashValue32("ubercharbkgd"),
    GetHashValue32("knkd"),
    GetHashValue32("timeup"),
    GetHashValue32("ptstar"),
    GetHashValue32("mail_icon"),
    GetHashValue32("collectibles_icon"),
    GetHashValue32("ckpt"),
    GetHashValue32("tmbo"),
    GetHashValue32("fini"),
    GetHashValue32("cc_bg"),
    GetHashValue32("cc_25"),
    GetHashValue32("cc_50"),
    GetHashValue32("cc_75"),
    GetHashValue32("cc_100"),
    GetHashValue32("bigc"),
    GetHashValue32("bigcCIRC"),
    GetHashValue32("Wipeout Bar Cap"),
    GetHashValue32("Wipeout Bar Mid"),
    GetHashValue32("square NML"),
    GetHashValue32("square NML"),
    GetHashValue32("chyronleft"),
    GetHashValue32("chyron"),
    GetHashValue32("chyronright"),
    GetHashValue32("stylebonus"),
    GetHashValue32("monster trick"),
    GetHashValue32("Off Limits"),
};

unsigned int kBoostGaugePieceNames[5][3] = {
    {GetHashValue32("Empty Coil Top"), GetHashValue32("Empty Coil Mid Stacker"), GetHashValue32("Empty Coil Bottom")},
    {GetHashValue32("Empty Stem BG Top"), GetHashValue32("Empty Stem BG Mid Stacker"), GetHashValue32("Empty Stem BG Bottom")},
    {GetHashValue32("White Coil Top"), GetHashValue32("White Coil Mid Stacker"), GetHashValue32("White Coil Bottom")},
    {GetHashValue32("White Stem BG Top"), GetHashValue32("White Stem BG Mid Stacker"), GetHashValue32("White Stem BG Bottom")},
    {GetHashValue32("White Stem Fill Top"), GetHashValue32("White Stem Fill Mid Stacker"), GetHashValue32("White Stem Fill Bottom")},
};

extern const tHUDPictureDB kTextPictDB[10] = {
    {GetHashValue32("x"), GetHashValue32("x NML"), 0, t2Vector(21.0f, 20.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("square"), GetHashValue32("square NML"), 0, t2Vector(21.0f, 20.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("circle"), GetHashValue32("circle NML"), 0, t2Vector(20.0f, 20.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("tri"), GetHashValue32("triangle NML"), 0, t2Vector(21.0f, 20.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("l1"), GetHashValue32("bsl1"), 0, t2Vector(28.0f, 16.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("l2"), GetHashValue32("bsl2"), 0, t2Vector(28.0f, 16.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("r1"), GetHashValue32("bsr1"), 0, t2Vector(28.0f, 16.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("r2"), GetHashValue32("bsr2"), 0, t2Vector(28.0f, 16.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {GetHashValue32("skip"), GetHashValue32("x NML"), 0, t2Vector(21.0f, 20.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
    {0, 0, 0, t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f), t2Vector(0.0f, 0.0f)},
};

extern const tHUDIcon kRadarIcons[11] = {
    {GetHashValue32("radarline"), 8.0f, 8.0f, 0},
    {GetHashValue32("radar1P ply"), 43.0f, 23.0f, 0},
    {GetHashValue32("radar1P encpu"), 30.0f, 18.0f, 0},
    {GetHashValue32("radar1P enply"), 24.0f, 15.0f, 0},
    {GetHashValue32("offup"), 20.0f, 12.0f, 0},
    {GetHashValue32("chkstart"), 40.0f, 8.0f, 0},
    {GetHashValue32("chkpt"), 40.0f, 8.0f, 0},
    {GetHashValue32("chkstart"), 40.0f, 8.0f, 0},
    {GetHashValue32("radar2P ply"), 17.0f, 24.0f, 0},
    {GetHashValue32("radar2P encpu"), 14.0f, 19.0f, 0},
    {GetHashValue32("radar2P enply"), 14.0f, 19.0f, 0},
};

t2Vector gHelpLineFontScale(0.7f, 0.7f); // font scale of the help lines

} // namespace ssx::online::ssx3::game
