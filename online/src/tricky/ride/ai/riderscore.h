// Copied from SSX Tricky's decomp (ai/riderscore.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_RIDERSCORE_H
#define RIDE_AI_RIDERSCORE_H

#include "riding.h"
#include "ai/riderstats.h"
#include "ai/trickname.h"
#include "replay/recordheader.h"

namespace ssx::online::tricky::ride {
// Descriptive file name (the real one isn't known).

class cBoarder;
class cBxReplayFrame;

// The rider's flight and score. They have a header of their own because ai/ai.h is an interface header: the destructors of
// these two are written by the unit that uses them, ai/boarder, after its constructor.

// Predicts where and when a rider lands. The names of the class, its members and its functions are SSX 3's, where nothing
// else is said.
class cAirPredictor : public cReplayRecordHeader {
public:
    cAirPredictor();
    ~cAirPredictor() {}
    void setRider(cBoarder* rider) { Rider = rider; } // descriptive name
    t3Vector getLandPosition() const { return asVector3(GuessLandPosition); }
    float getAirTimeLeft() const { return AirTimeLeft; }
    int getLandSurface() const { return GuessLandSurface; } // descriptive name
    float getTotalAirTime() const { return TotalAirTime; }  // descriptive name
    void reset();
    void startLaunchIntoAir();
    void updateTimes(); // descriptive name: moves the times on by a frame
    void land();

    // Descriptive name: how much of the object the replay keeps, everything before Rider.
    enum { kStateSize = 0x60 };

    // The times are in seconds, those of a flight from its start.
    /* 0x08 */ float AirTimeLeft; // descriptive name
    /* 0x10 */ t4Vector GuessLandPosition;
    /* 0x20 */ t4Vector GuessLandVelocity;
    /* 0x30 */ t4Vector GuessLandNormal;
    /* 0x40 */ int GuessLandSurface; // the type of the surface
    /* 0x44 */ float TotalAirTime;
    /* 0x48 */ float ApexTime; // when the highest point comes
    /* 0x4C */ float CurAirTime;
    /* 0x50 */ float ApexTimeLeft; // descriptive name; negative after the highest point
    /* 0x54 */ char Unknown54[0xC]; // fills up the part that the replay keeps
    /* 0x60 */ cBoarder* Rider; // descriptive name
};

// What a rider's score events show on the HUD. The type's name and the prefix are SSX 3's, as are LosePoints, EarnPoints,
// EarnRepeatPoints, Frag, Death, TrickName, CheckpointTime, TrickMultiplier, EarnComboPoints and EarnAirTimePoints (the same
// events there, with other numbers). The rest are descriptive names. The HUD has a text
// for Combo, but nothing raises it.
enum eHUDFXID {
    kHFX_None = 0,
    kHFX_LosePoints = 1,
    kHFX_EarnPoints = 2,
    kHFX_EarnRepeatPoints = 3,
    kHFX_Frag = 4,
    kHFX_Death = 5,
    kHFX_AwardPoints = 6,
    kHFX_TrickName = 7,
    kHFX_RepeatTrickName = 8,
    kHFX_TimeBonus = 9,
    kHFX_CheckpointLead = 10,
    kHFX_CheckpointTime = 11,
    kHFX_TrickMultiplier = 12,
    kHFX_LapsLeft = 13,
    kHFX_Combo = 14,
    kHFX_EarnComboPoints = 15,
    kHFX_EarnAirTimePoints = 16,
    kHFX_TrickGoal = 17,
};

// Something the HUD shows about a rider's score for a time. Descriptive names.
struct tRiderScoreEvent {
    tRiderScoreEvent() { Type = kHFX_None; }
    int getType() const { return Type; }
    int getValue() const { return Value; }
    float getProgress() const { return Time / Duration; }
    void set(int type, int value, int basePoints, float duration)
    {
        Type = type;
        Value = value;
        Duration = duration;
        Time = 0.0f;
        BasePoints = basePoints;
    }

    /* 0x00 */ int Type; // an eHUDFXID
    /* 0x04 */ int Value; // what the HUD shows, mostly points
    /* 0x08 */ float Duration; // in seconds, below zero for no end
    /* 0x0C */ float Time; // how long it has been there
    /* 0x10 */ int BasePoints; // the points without the multiplier; they pick the colour of a landed score
};

// Keeps a rider's score: the trick being made, the last tricks and the totals of the race. The names of the class, its
// functions and members are SSX 3's, but for those marked.
class cRiderMetrix {
public:
    cRiderMetrix();
    ~cRiderMetrix() {}
    // The ev... functions are called when something happens. Those that return a number return how much of the boost meter
    // the rider gains or loses.
    float evWipeout(int isDeath);
    // Empty. Called when a trick that is landed has a rail or a late spin in it.
    void func_00155CC8();
    int getAirTimeBonus(float seconds); // descriptive name: 1000 points for each second from the fourth
    float evLand(int railslideMode, int isFakie, int isPipe);
    void removeHUDfx(int type);
    // Descriptive name: whether two tricks are the same for a lesson.
    bool isSameTrick(const tTrickNameDef* a, const tTrickNameDef* b);
    void evFrag();
    float getCurTrickPower();
    int getCurTrickPointsWithMult();
    int getCurTrickPoints();
    // Descriptive name: the name of the trick on show, 0 if there is none, and whether it is a repeat.
    char* getShownTrickName(int* isRepeat);
    // Descriptive name: grades the points of the trick being made from 0, the best, to 5.
    int getTrickGrade();
    void reset();
    void update();
    float evReset();
    void setRider(cBoarder* rider) { Rider = rider; } // descriptive name
    float evAddPoints(int points);
    void addTimeBonus(float seconds); // descriptive name
    void evCollectMultiplier(float multiplier);
    // Shows the seconds a checkpoint gives in showoff, or in a race how far ahead the rider is.
    void evCheckpoint(int isShowoff, float timeOrLead);
    // Descriptive name: shows how many laps are left when it is at least two.
    void showLapsLeft(int laps);
    // Descriptive name: adds this tick's speed to what the average is made from.
    void addSpeed(float speed);
    void evSpin(int angle);
    void evFlip(int angle);
    // These three take a grab's animation, a tAIAnimID.
    void evGrabHold(int anim);
    void setGrabPower(int anim); // descriptive name: sets CurGrabPowerPerTick
    void evReleaseGrab(int anim, float seconds);
    float evLateSpin(int isFakie);
    float evTakeoff(int isFakie, int railslideMode, int isPipe, int isLateSpin);
    // Starts the count in Unknown40. Nothing calls it.
    void func_00156898();
    // Descriptive name: how many tricks in a row these points stand for.
    int getComboCount(int points);
    const tRiderScoreEvent& getEvent(int index) const { return Events[index]; } // descriptive name
    // Descriptive name: the points for this many tricks in a row.
    int getComboPoints(int count);
    void resetCurTrick();
    // Descriptive name: the angle rounded to the nearest half turn.
    int roundToHalfTurn(int angle);
    // Shows a trick's name and lets the announcer say it.
    void addTrick(const tTrickNameDef* trick, int isRepeat);
    // Puts a trick in the place of the oldest of the recent ones; returns how many of them were the same.
    int addToHistory(const tTrickNameDef* trick);
    // Works out which trick was made; returns 0 if it was none.
    int buildTrickName(tTrickNameDef* trick, int railslideMode, int isFakie, int isPipe);
    // Descriptive name: whether the announcer talks about this rider.
    int isCommentedOn();
    const char* getTrickName(); // descriptive name: that of the last trick
    // Descriptive name: checks the trick against the lesson's, or against the tricks of the rider's trick book.
    void checkTrickGoals(const tTrickNameDef* trick);
    void addGrab(int grab);
    void addHUDfx(int type, int value, int basePoints, float duration);

    // Descriptive names; the replay keeps everything before Rider.
    enum { kStateSize = 0x24C, kMaxGrabs = 3, kNumRecentTricks = 5, kNumHUDfx = 12 };

    /* 0x000 */ int StateSize;
    /* 0x004 */ int StateMarker;
    /* 0x008 */ int Unknown08; // nothing uses it
    /* 0x00C */ bool ScoreIsZero; // descriptive name: set for a rider who runs out of time in showoff
    // How the trick being made has begun. The rail slide modes are eRailslideMode.
    /* 0x010 */ int InitTrickIsFakie;
    /* 0x014 */ int InitTrickIsPipe;
    /* 0x018 */ int InitTrickIsLateSpin;
    /* 0x01C */ int LateSpinHasPoints; // descriptive name: whether it is a late spin after a trick that had points
    /* 0x020 */ int InitTrickRailslideMode;
    /* 0x024 */ float CurTrickPower = 0.0f; // ONLINE: riders are in zeroed memory in the game; times 6786.545 it is the trick's points
    /* 0x028 */ float CurTrickPointMult;
    /* 0x02C */ float CurGrabPowerPerTick;
    /* 0x030 */ int CurTrickSpinAng; // in degrees
    /* 0x034 */ int CurTrickFlipAng;
    // Descriptive names, up to CurTrickBestFlip. The counts of ticks are -1 while there is nothing to count.
    /* 0x038 */ int CurGrabHoldTicks;
    /* 0x03C */ int CurTrickRailTicks;
    /* 0x040 */ int Unknown40; // counts ticks once func_00156898 has started it, but nothing calls that
    /* 0x044 */ int CurTrickAirTicks;
    /* 0x048 */ int CurTrickBestSpin; // the biggest angles that have scored
    /* 0x04C */ int CurTrickBestFlip;
    /* 0x050 */ float CurTrickTotalGrabHoldSec;
    /* 0x054 */ float CurTrickMaxGrabHoldSec;
    /* 0x058 */ int CurTrickNumGrabs;
    /* 0x05C */ int CurTrickNumUbers;
    /* 0x060 */ int CurTrickGrabList[kMaxGrabs]; // eTrickNameGrab
    // Descriptive names, but for Totals.
    /* 0x06C */ tTrickNameDef LastTrick;
    /* 0x074 */ tRiderStats Totals;
    /* 0x130 */ tTrickNameDef RecentTricks[kNumRecentTricks];
    /* 0x158 */ int NextRecentTrick; // which of them is replaced next
    /* 0x15C */ tRiderScoreEvent Events[kNumHUDfx] = {};
    /* 0x24C */ cBoarder* Rider;
    /* 0x250 */ char LastTrickName[0x70] = {};
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_RIDERSCORE_H */
