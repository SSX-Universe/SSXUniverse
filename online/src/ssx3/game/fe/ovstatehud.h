// Copied from SSX 3 (the decomp's src/fe/ovstatehud.h).
#ifndef FE_OVSTATEHUD_H
#define FE_OVSTATEHUD_H

#include "fe/hudworld.h"
#include "fe/textpictline.h"
#include "render/font.h"

namespace ssx::online::ssx3::game {

class cTextureElement;
class cFont;

// A member of the HUD's per-rider data that has a constructor and destructor (retail 0x20EAA0 and 0x20EB08).
// Size 0x3C, vtable pointer at 0x38. The constructor lays it out for the 640x480 screen; the instance count
// and the shared "loaded" flag are file statics.
struct cHUDRiderPart {
    cHUDRiderPart();
    virtual ~cHUDRiderPart();
    // Unnamed (see docs/unnamed_symbols.md): sets the positions at 0x00-0x1C and the rect at 0x20 from the
    // two rects.
    void setRect(const tRect& rect, const tRect& area);
    // Unnamed: on first use looks up the parts' icons (the gRadarIcons table) and the "fefont" font, sets the
    // shared "loaded" flag, then lays the part out with setRect. onCreateScreen calls it with the screen
    // and the HUD element's rect.
    void layout(const tRect& rect, const tRect& area);
    // Unnamed (devvy: cHUDRadar::renderTracker): draws the course progress tracker for the rider: the percentage
    // done, arrows for the riders outside the window, the bar with its filled part, the riders and the course
    // markers.
    void renderProgress(cHUDRider* rider);
    // Unnamed (devvy: cHUDRadar::renderSplitTracker): the split-screen tracker, a line down one side of the rect at
    // 0x20 with the riders and course markers beside it. right: the line at the rect's left edge, icons to its right.

    // Laid out by setRect (descriptive names). The bar runs from BarBottom (the viewer's end of the window) up to
    // BarTop.
    /* 0x00 */ t2Vector PercentPos; // the percentage text's centre (setRect stores it as one t2Vector)
    /* 0x08 */ float AheadArrowY; // the y of the arrows for riders ahead of the window
    /* 0x0C */ float BehindArrowY; // the y of the arrows for riders behind it
    /* 0x10 */ float BarX; // the bar's centre x
    /* 0x14 */ float BarTop; // the bar's far end (the top)
    /* 0x18 */ float BarBottom; // the bar's near end (the bottom)
    /* 0x1C */ float ProgressScale; // pixels per unit of course distance (renderProgress)
    /* 0x20 */ tRect TrackerRect; // the split-screen panel's rect (setRect copies the area into it)
    /* 0x30 */ float TrackerScale; // pixels per unit of course distance (renderTracker)
    /* 0x34 */ int LastAIIndex; // the AI index the trackers last drew for
    // 0x38: vtable pointer
};

// How far the race HUD's element at x moves (cOVStateHUD1P::tHUDDef, placed by code rather than a file). Each player's
// elements are near a side or in the middle: of the screen, or in split screen of its left half, x 160 (the right half
// is the mirror image).
static inline float portHUDOffset(float x)
{
    if (x < 90.0f) {
        return -port_ui_margin();
    }
    if (x < 230.0f) {
        return -port_ui_margin() * 0.5f;
    }
    return x > 540.0f ? port_ui_margin() : 0.0f;
}

// The HUD elements: the index into a layout table of tHUDDef (gHUD1P one player, gHUDSplitScreen split screen,
// 80 entries each). PSP names (gHUD1P has 92), placed by aligning the two tables in order: the matched entries
// have the same sizes and colours and the PS2 draw layer is the PSP's minus 6 (minus 17 for the uber build
// pips). renderRank (24), renderWipeoutMeter (54, 55) and renderFinishMessage (66, 27) read the same elements
// as their PSP versions.
// Slots placed by position only are left unnamed with a comment. See ~/worker-tools/notes/enums/eHUDDef.md.
enum eHUDDef {
    kHUD_Bonus = 0,
    kHUD_EarnCollectible,
    kHUD_EarnCombo,
    // 0x3..0x7: PS2 only
    kHUD_CountGo = 8,
    kHUD_Count1,
    kHUD_Count2,
    kHUD_Count3,
    kHUD_Frag,
    // 13: likely kHUD_ComboPotential (order, layer and scale only)
    kHUD_BonusPotential = 14,
    kHUD_BonusPotentialDesc,
    kHUD_TrickLevel,
    kHUD_TotalPts,
    kHUD_PotentialPts,
    kHUD_LosePts0,
    kHUD_LosePts1,
    kHUD_EarnPts,
    kHUD_EarnRepPts,
    // 23: likely kHUD_Medal (order, layer and colour only)
    kHUD_Rank = 24, // renderRank uses it, as the PSP renderRank uses kHUD_Rank
    kHUD_Speed, // renderSpeed draws it
    kHUD_Time,
    kHUD_TimeExpired,
    kHUD_TrickMultiplier,
    // 29: likely kHUD_Trick (order and layer only)
    kHUD_UberBuild0 = 30,
    kHUD_UberBuild0Bkgd,
    kHUD_UberBuild1,
    kHUD_UberBuild1Bkgd,
    kHUD_UberBuild2,
    kHUD_UberBuild2Bkgd,
    kHUD_UberBuild3,
    kHUD_UberBuild3Bkgd,
    kHUD_UberBuild4,
    kHUD_UberBuild4Bkgd,
    kHUD_UberBuild5,
    kHUD_UberBuild5Bkgd,
    kHUD_UberBuild6,
    kHUD_UberBuild6Bkgd,
    kHUD_UberBuild7,
    kHUD_UberBuild7Bkgd,
    kHUD_UberBuild8,
    kHUD_UberBuild8Bkgd,
    kHUD_MissionMeter1,
    kHUD_MissionMeter2,
    kHUD_MissionMeter3,
    kHUD_MissionTrick,
    // 52: PS2 only
    kHUD_WipeOutRecoverMsg = 53,
    kHUD_WipeOutRecoverMeter,
    kHUD_WipeOutRecoverMeterHelp,
    // 0x38..0x39: PS2 only
    kHUD_MissionSuccessText = 58,
    // 59: PS2 only
    kHUD_RadioBig = 60,
    // 61: PS2 only
    kHUD_Message = 62,
    kHUD_NetStatus,
    kHUD_CheckpointText,
    kHUD_TimeBonusText,
    kHUD_Finish,
    kHUD_NetCountdownStart,
    kHUD_NetCountdown,
    kHUD_MissionIndicator,
    kHUD_TrickStyle,
    kHUD_EndOfRaceTitle,
    kHUD_EndOfRaceTimer,
    kHUD_UberHelpText,
    kHUD_OppScorePointDiffTitle,
    kHUD_OppScorePointDiffValue,
    kHUD_MonsterTrick,
    kHUD_NISSkipMessage,
    kHUD_WrongWay,
    kHUD_Switch,
    kHUD_Num = 80,
};

// The single player heads-up display (PSP and July 17 name). Only what decompiled code uses is declared.
class cOVStateHUD1P : public cUIState {
public:

    // How renderUberChar draws a letter of UBER (PSP names).
    enum eUberCharState {
        keUberCharState_Unlit = 0,
        keUberCharState_UberInProgress = 1,
        keUberCharState_UberLocked = 2,
    };

    // One rider on the HUD (PSP name; the PS2 layout differs from the PSP one). Size 0x8C.
    struct tHUDRiderInfo {
        // What the centre of the screen shows (PSP names; updateRiderInfo picks them the same way).
        enum eRenderCenterAreaDisplay {
            keRenderCenterAreaDisplay_None = 0,
            keRenderCenterAreaDisplay_EventComplete = 1,
            keRenderCenterAreaDisplay_EventOutOfTime = 2,
            keRenderCenterAreaDisplay_EarnCollectible = 3,
            keRenderCenterAreaDisplay_WrongWay = 4,
            keRenderCenterAreaDisplay_MonsterTrick = 5,
            keRenderCenterAreaDisplay_Frag = 6,
        };

        // PSP names, in the PSP order, apart from the part at 0x08 (no PSP equivalent).
        /* 0x00 */ int rider;    // the rider's AI index (onCreateScreen stores the local player's getAIIndex())
        /* 0x04 */ int playerID; // the player's index in cAI::Players
        /* 0x08 */ cHUDRiderPart riderPart; // descriptive name
        /* 0x44 */ int currRank;
        /* 0x48 */ float rankAnimFrame; // renderRank animates the place while it is >= 0
        /* 0x4C */ float rankGlowFrame; // renderRank draws the glow while it is >= 0
        /* 0x50 */ int rankType;
        /* 0x54 */ tARGB uberGlowColour;
        /* 0x64 */ float uberGlowFrame; // renderUberChar draws the glow while it is >= 0
        /* 0x68 */ float uberSpinFrame;
        /* 0x6C */ int lastPotentialTrickLevel;
        /* 0x70 */ float potentialTrickLevelChangeAnimFrame;
        /* 0x74 */ int beatPointChallenge; // bool in the PSP build
        /* 0x78 */ float pointChallengeSuccessAnimFrame;
        /* 0x7C */ int pointOffset; // added to the final score in renderFinishMessage
        /* 0x80 */ unsigned int renderFilterMask;
        /* 0x84 */ unsigned int renderAddMask;
        /* 0x88 */ int renderCenterAreaDisplay; // eRenderCenterAreaDisplay in the PSP build
    };

    // One element's placement on the HUD (PSP name and layout, size 0x24).
    struct tHUDDef {
        void getColour(tARGB& colour) const;
        void getColour(t4Vector& colour) const;
        void getPos(t2Vector& pos) const;
        void getSize(t2Vector& size, cTextureElement* texture) const;
        void getScale(t2Vector& scale) const;

        /* 0x00 */ short px;
        /* 0x02 */ short py;
        /* 0x04 */ short sx;
        /* 0x06 */ short sy;
        /* 0x08 */ float xx;
        /* 0x0C */ float xy;
        /* 0x10 */ float a;
        /* 0x14 */ float r;
        /* 0x18 */ float g;
        /* 0x1C */ float b;
        /* 0x20 */ char pivotX;
        /* 0x21 */ char pivotY;
        /* 0x22 */ char layer;
        /* 0x23 */ char Unknown23;
    };

    // One line of the big radio box: the song or station text and its extent (PSP name and layout). Size 0x68.
    struct tBigRadioText {
        /* 0x00 */ char text[96];
        /* 0x60 */ float width;
        /* 0x64 */ float height;
    };

    // A vertical gauge's piece sizes (PSP name and layout).
    struct tBarConfig {
        /* 0x0 */ float partScale;
        /* 0x4 */ int numMidSegments;
    };

    // One slope style place line (PSP name; 0x1C there, 0x18 here). Only aiIndex is placed (onCreateScreen
    // resets it to -1; the PSP aiIndex is also at 0x10).
    struct tSSPlaceInfo {
        // PSP names; the PS2 has no isTime (size 0x18, PSP 0x1C).
        /* 0x00 */ char scoreText[16];
        /* 0x10 */ int aiIndex;
        /* 0x14 */ float scoreOffsetX;
    };

    cOVStateHUD1P();
    cOVStateHUD1P(cUIEngine* engine, int unknown);
    virtual ~cOVStateHUD1P();
    virtual int handleEvent(int event, void* data);
    virtual void onCreateScreen();
    virtual void onUpdate();
    virtual void onRender2D();
    // The left edge of an element of the given width (July 17 name; retail takes int where July 17 has char, as no
    // sign extension is made, and has no trailing bool: neither caller sets a3). align is 0 for centred and positive
    // for right aligned; flags bit 0 mirrors the position, and bit 1 then keeps the alignment.
    float calcElemPosX(float x, float width, float scale, int align, int flags);
    float calcElemPosY(float y, float height, float scale, int align);
    // Unnamed (see docs/unnamed_symbols.md): draws the glow texture as a pulsing nine-slice halo around a box.
    void renderGlow(tARGB colour, t2Vector pos, t2Vector size, float phase, float sx, float sy,
                       float alphaMin, float alphaMax);
    // Unnamed: draws one column of the glow (rows of 36 and a stretched middle) at pos.
    void renderGlowStrip(const tARGB& colour, t2Vector& pos, float width, float height, float u0, float v0, float u1,
                       float v1);
    // Both have PSP names (calcElemPos calls calcElemPosX and calcElemPosY; renderBitmap has the PSP signature).
    // Unnamed (no PSP equivalent; the PSP draws it inside onRender2D): the big radio box, HUD element 60's
    // background in three pieces and then its text lines. sideways: it slides in from the left, else from below.
    void renderBigRadio(const tHUDDef* defs, bool sideways);
    void calcElemPos(t2Vector& out, const t2Vector& pos, const t2Vector& size, const t2Vector& scale, int alignX,
                     int alignY, int flags);
    void renderBitmap(cTextureElement* texture, const t2Vector& pos, const t2Vector& size, const t2Vector& scale,
                      const tARGB& colour);
    // Unnamed: draws boost gauge set `set` as a bottom piece, numMidSegments middle pieces and a top piece, filled
    // from the bottom by fill (1.0 draws it all); rect, if given, receives the drawn area.
    void renderBar(float fill, float sx, float sy, const tHUDDef* defs, char element, int set, // descriptive name
                       const tBarConfig* bar, const tARGB& colour, int flags, tRect* rect);
    void renderFinishMessage(const tHUDDef* defs, tHUDRiderInfo* info, int flags, bool timeUp);
    // One letter of "UBERSUPER" (PSP name): letter idx in the HUD font, with kind 1 or 2 also its background, and
    // with kind 2 the element colours and the glow. scale is the letter's scale (overwritten with the font scale).
    void renderUberChar(const tHUDDef* defs, tHUDRiderInfo* info, int mode, int idx, t2Vector& scale,
                        const t2Vector& bkgdScale, int kind, int layer);
    // The rider's place (PSP name): the digit and its ordinal suffix, with "/ <number of riders>" under the suffix.
    void renderRank(const tHUDDef* defs, tHUDRiderInfo* info, int flags);
    // Draws a time as three two-digit pairs (with flags bit 0 a fourth, ".ff") between dividers, signed with flags
    // bit 1 ('-') or bit 2 ('+'), placed by calcElemPos with the last three arguments (PSP name and signature).
    void renderTime(int hour, int min, int sec, int frac, int flags, const t2Vector& pos, const t2Vector& scale,
                    const tARGB& colour, int alignX, int alignY, int alignFlags);
    // Unnamed (devvy: renderTime1): renderTime placed, scaled and coloured by element idx of defs (the position
    // plus posOff and the scale times scaleMul when given; color overrides the element's).
    void renderTime(int hour, int min, int sec, int frac, int flags, const tHUDDef* defs, int idx, int reflect,
                       const t2Vector* scaleMul, const t2Vector* posOff, const tARGB* color);
    // The wipeout recovery meter (PSP name): the square button icon, the capped bar and its fill, and with help the
    // RECOVER line. idx is the panel (its rider's controller mapping picks the icon) and the reflect flags.
    void renderWipeoutMeter(const tHUDDef* defs, const tBarConfig* bar, float fill, int idx, bool help, t2Vector& scale,
                            float alpha);
    // Draws an untextured quad of size times scale at pos in colour (PSP name and signature).
    void renderQuad(const t2Vector& pos, const t2Vector& size, const t2Vector& scale, const tARGB& colour);
    // Draws text blended between two elements by blend (PSP name and signature); 127 for alignX or alignY takes the
    // element pivots.
    void renderText(cFont* font, const tHUDDef* defs, int idx1, int idx2, float blend, const char* str, int reflect,
                    const t2Vector* scaleMul, const t2Vector* posOff, const tARGB* color, tRect* rect, int alignX,
                    int alignY);
    // The same with a 16-bit string (unnamed form of the PSP overload; nothing in retail calls it).
    void renderText(cFont* font, const tHUDDef* defs, int idx1, int idx2, float blend, const unsigned short* str,
                    int reflect, const t2Vector* scaleMul, const t2Vector* posOff, const tARGB* color, tRect* rect,
                    int alignX, int alignY);
    // Draws text at element idx (PSP name and signature): its position plus posOff, its scale times scaleMul, and
    // color or the element's colour, with the alpha as the shadow; rect gets the placed extent. 127 for alignX or
    // alignY takes the element pivots.
    void renderText(cFont* font, const tHUDDef* defs, int idx, const char* str, int reflect, const t2Vector* scaleMul,
                    const t2Vector* posOff, const tARGB* color = 0, tRect* rect = 0, int alignX = 127,
                    int alignY = 127);
    // The same with a 16-bit string (PSP name and signature).
    void renderText(cFont* font, const tHUDDef* defs, int idx, const unsigned short* str, int reflect,
                    const t2Vector* scaleMul, const t2Vector* posOff, const tARGB* color = 0, tRect* rect = 0,
                    int alignX = 127, int alignY = 127);
    // Draws the rider's speed: the units, then the number centred over them (PSP name and signature).
    void renderSpeed(const tHUDDef* defs, cHUDRider* rider, int flags);
    // Unnamed (PS2 only): the collectible count of the current section (element 57 and its icon), grown while
    // alpha is under 0.44.
    // The current mission's icon and number (PSP name; inlined in the PSP build).
    // Draws text whose characters fly apart from its middle as t grows (PSP name and signature).
    void renderExplodeText(const char* text, float t, cFont* font, float x, float y);
    // Unnamed: draws count copies of the icon at defs[16] side by side, centred on pos or at the element place.
    void renderTrickLevel(const tHUDDef* defs, int count, int flags, const t2Vector* pos, const t2Vector* scaleMul,
                       float alpha);
    // Draws text at element idx wrapped to the element width (PSP names and signatures); rect gets the extent.
    void renderMultiText(cFont* font, const tHUDDef* defs, int idx, const char* str, int reflect, tRect* rect);
    void renderMultiText(cFont* font, const tHUDDef* defs, int idx, const unsigned short* str, int reflect,
                         tRect* rect);
    // Draws the NIS skip message (PSP name and signature).

    /* 0x048 */ tHUDRiderInfo mRiderInfo[2]; // PSP name (0x50 on the PSP)
    // PSP names from here to 0x3B4 (PSP offsets 0x5C lower).
    /* 0x16C */ float mTimeSeparatorWidth;
    /* 0x170 */ float mTimeValueWidth;
    /* 0x174 */ float mTimePrefixWidth;
    /* 0x178 */ float mDigitOneOffsetX;
    /* 0x17C */ int mTimeHour;
    /* 0x180 */ int mTimeMin;
    /* 0x184 */ int mTimeSec;
    /* 0x188 */ int mTimeSecFrac;
    /* 0x190 */ float mBigRadioAnimFrame;
    /* 0x194 */ float mBigRadioBkgdAnimFrame;
    /* 0x198 */ float mBigRadioTextAnimFrame;
    /* 0x19C */ tBigRadioText mBigRadioText[5]; // PSP name
    /* 0x3A4 */ int mBigRadioTextLinesNum;
    /* 0x3A8 */ int mBigRadioTextLineSongIndexMax;
    /* 0x3AC */ t2Vector mBigRadioBkgdSize; // PSP name
    /* 0x3B4 */ unsigned int mLastSongNameHashId;
    // PSP names from here on (PSP offsets 0x58 lower; the PS2 has one field fewer before them).
    /* 0x3B8 */ char Unknown3B8[0x8]; // mShowLoadMessage and mLoadAnimFrame in the PSP build
    // PSP names (PSP 0x364-0x36C): onCreateScreen sets -1.0, 80 and 0 like the PSP build's -1.0, 92 and 0.
    // The PS2 has no mEventStateAdditionalData, so the PSP offsets are 0x58 lower from mRenderFlags on.
    /* 0x3C0 */ float mEventStateFrame;
    /* 0x3C4 */ int mEventStateHFX;
    /* 0x3C8 */ int mEventStateData;
    /* 0x3CC */ unsigned int mRenderFlags; // 0x10000: a song title is showing, 0x20000: mMessage, 0x40000: mNetStatusMessage
    /* 0x3D0 */ float mTimeAlertAnimFrame;
    t2Vector mTimeEnd; // ONLINE: where the time drawn last ends, at its top right
    bool mClockShown = false; // ONLINE: whether that is the race's clock, in this picture
    /* 0x3D4 */ int mbHideHUD; // bool in the PSP build
    /* 0x3D8 */ int mHideHUDOV;
    /* 0x3DC */ tSSPlaceInfo mSlopeStylePlaceInfo[3]; // PSP name
    /* 0x424 */ float mMaxScoreTextWidth;              // PSP name
    /* 0x428 */ cFont* mpFEFont; // July 17 name (assert "mpFEFont" in onCreateScreen, the font found just before mpHUDFont): the "fefont" font (the help lines' font)
    /* 0x42C */ cFont* mpHUDFont; // PSP name (PSP offset 0x3DC)
    /* 0x430 */ const char* mpTimeDivider; // drawn between the time's digit pairs (the PSP build has char dividers)
    /* 0x434 */ cTextureElement* mpCountdownElements[4]; // PSP name: "go", "nm1w", "nm2w", "nm3w"
    /* 0x444 */ cTextureElement* mpNumWhite[6];   // PSP name: the place digits "nm1w".."nm6w"
    /* 0x45C */ cTextureElement* mpNumOrdinal[4]; // PSP name: "st", "nd", "rd", "th"
    /* 0x46C */ cTextureElement* mpNumSlash;      // PSP name
    /* 0x470 */ cTextureElement* mpSwitchElem; // descriptive name: the "switch" element; no PSP equivalent
    /* 0x474 */ cTextureElement mGlow; // PSP name (PSP 0x424); the glow quad texture and UVs
    // PSP name (PSP 0x444, 13 entries there; the PS2 has 26). Used so far: [0] the "ubercharbkgd" letter background,
    // [2] the "timeup" banner, [3], [8] the "fini" banner, [16] the wipeout bar cap, [17] the wipeout bar middle and
    // [18] / [19] the square button icon for controller mapping 0 / otherwise.
    /* 0x494 */ cTextureElement* mpGenTexElem[26];
    // The boost gauge textures: five sets (onCreateScreen looks them up as "<set> Top", "<set> Mid Stacker" and
    // "<set> Bottom"), each top, middle and bottom.
    /* 0x4FC */ cTextureElement* mpBoostElem[5][3]; // July 17 name (assert "mpBoostElem[ currPart ][ currSection ]" in the same lookup loop)
    /* 0x538 */ cTextureElement* mpSphereElem; // descriptive name: the "Sphere" element; no PSP equivalent
    // The two boost gauges' segment counts and scales (sized from HUD element 0 of the 1P and 2P tables); no PSP
    // equivalent.
    /* 0x53C */ tBarConfig mBoostMeterConfig[2]; // descriptive name (after mWipeoutMeterConfig1P)
    /* 0x54C */ tBarConfig mWipeoutMeterConfig1P; // PSP name
    /* 0x554 */ tBarConfig mWipeoutMeterConfig2P; // PSP name
    /* 0x6AC */ tTextPictLine mTextRecoverHelp;    // PSP name: "RECOVER = @square" (controller mapping 0)
    // PSP names (PSP offsets 0x20 higher).
    /* 0x944 */ unsigned short mMessage[128];
    /* 0xA44 */ float mMessageFrame;
};

// The colours and tables of fe/all_in_one_fe2.cpp.
extern const tARGB kUberGlowColourLevel1;
extern const tARGB kUberGlowColourLevel2;
extern const tARGB kUberGlowColourLevel3;
extern const tARGB kUberGlowColourLevel4;
extern const tARGB kUberPowerGlowColour;
extern const tARGB kBoostBarLowColour;
extern const tARGB kBoostBarMidColour;
extern const tARGB kBoostBarHighColour;
extern const tARGB kLandTrickPointColourPeak;
extern const tARGB kLandRepeatTrickPointColourPeak;
extern const tARGB kTrickColourLevel1;
extern const tARGB kTrickColourLevel2;
extern const tARGB kTrickColourLevel3;
extern const tARGB kTrickColourLevel4;
extern const tARGB kTrickColourLevel5;
extern const tARGB kTrickMultAnimColour;
extern const tARGB kSSPlayerRankBoxColour;
extern const tARGB kWipeoutRecoverFillColour;
extern const tARGB kTimeExpiryWarningColour;
extern const tARGB kBigRadioTextHeaderColour;
extern const tARGB kBigRadioTextSongColour;
extern const tARGB kBigRadioTextGeneralColour;
extern const tARGB kPtChallengeSuccessColour;
extern const tARGB kComboIncreaseAnimColour;
extern const tARGB kBonusIncreaseAnimColour;
extern const tARGB kEarnBonusConfirmAnimColour;
extern const tARGB kMailColourNormal;
extern const tARGB kMailColourHilite;
extern const tARGB kMessageBkgdColour;
extern const tARGB kRiderStatusValueMsgColour;
extern const tARGB kFinishResultsMsgColour;
extern const tARGB kMissionStatusCompleteColour;
extern const tARGB kMissionStatusIncompleteColour;
extern const tARGB kMissionIDColour;
extern const tARGB kOppPointDiffBehindColour;
extern const tARGB kOppPointDiffJustBehindColour;
extern const tARGB kOppPointDiffAheadColour;
extern unsigned int kHUDTextureNames[26]; // hash names of mpGenTexElem
extern unsigned int kBoostGaugePieceNames[5][3]; // hash names of the boost gauge sets (top, middle, bottom)
extern const tHUDPictureDB kTextPictDB[10];
extern const tHUDIcon kRadarIcons[11];
extern t2Vector gHelpLineFontScale; // font scale of the help lines
extern const char* kpUberSuperLetters;

// ONLINE: the layout is in the game's program, and read from the player's (../../hud.cpp).
struct tHUDLayout {
    cOVStateHUD1P::tHUDDef HUD1P[kHUD_Num];
    cOVStateHUD1P::tHUDDef Places[9];  // of renderRank
    unsigned int EventHUDElem[14];     // kGameEventHUDElem
};

} // namespace ssx::online::ssx3::game

#endif /* FE_OVSTATEHUD_H */
