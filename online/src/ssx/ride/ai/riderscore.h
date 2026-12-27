// Copied from SSX (2000)'s decomp (ai/riderscore.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_AI_RIDERSCORE_H
#define RIDE1_AI_RIDERSCORE_H

#include "riding.h"
#include "ai/trickname.h"
#include "replay/recordheader.h"

namespace ssx::online::ssx1::ride {
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's. Descriptive file name (the real one isn't known).

// Descriptive names (SSX Tricky's); only the values this game's code was seen to share.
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
    kHFX_Combo = 14, // a trick from or to a rail, or with more than one grab (addTrick)
};

class cBoarder;

// The rider's crowd and score members. They have a header of their own because ai/ai.h is an interface header: the
// destructors of these two are emitted by the unit that uses them, ai/boarder, after its constructor.

// The prediction of a rider's landing, at 0x8300 of the rider. Size 0x70.
// SSX 3's name: the members and the calls are the same, but Tricky does its startLaunchIntoAir and simStep in one
// function, startLaunchIntoAir. Base from the size and marker in its first 8 bytes and its replay functions; retail has no
// type info for this class.
class cAirPredictor : public cReplayRecordHeader {
public:
    cAirPredictor();
    ~cAirPredictor() {}
    // Descriptive name. In line in the rider's constructor (__8cBoarder), which stores through a pointer to this
    // object kept in a register: a direct store to the rider's member doesn't give that.
    void setRider(cBoarder* rider) { Rider = rider; }
    // Descriptive name: a copy.
    t3Vector getGuessLandPosition() const { return asVector3(GuessLandPosition); }
    // In line in resolve__14cWipeOutMotion, which reaches the two through a pointer to this object, and the members
    // after them directly.
    float getAirTimeLeft() const { return AirTimeLeft; }
    float getCurAirTime() const { return CurAirTime; }
    float getApexTimeLeft() const { return ApexTimeLeft; }
    t4Vector getLandNormal() const { return GuessLandNormal; } // descriptive name; by value in line in cComputer's
    int getGuessLandSurface() const { return GuessLandSurface; }
    float getTotalAirTime() const { return TotalAirTime; } // in line in cBXAudio::Lift, through a pointer too
    void reset();
    void startLaunchIntoAir();
    void updateTimes();
    void land();

    /* 0x08 */ float AirTimeLeft; // the time until he lands; read by the audio (cBXAudio::GetCrowdTrickLevel); descriptive name
    /* 0x10 */ t4Vector GuessLandPosition; // where he lands
    /* 0x20 */ t4Vector GuessLandVelocity; // his velocity then; compared with where he faces
    /* 0x30 */ t4Vector GuessLandNormal; // a direction: the rider's normal is this, tipped up
    /* 0x40 */ int GuessLandSurface;      // a type
    /* 0x44 */ float TotalAirTime; // the audio reads it too
    /* 0x48 */ float ApexTime;
    /* 0x4C */ float CurAirTime; // the audio fades the music over it and ApexTimeLeft
    /* 0x50 */ float ApexTimeLeft; // descriptive name
    /* 0x54 */ char Unknown54[0xC]; // nothing uses it; the replay's part ends here
    /* 0x60 */ cBoarder* Rider; // the rider; descriptive name
};
// descriptive name
struct tRiderScoreEvent {
    tRiderScoreEvent() { Type = 0; }
    int getType() const { return Type; } // descriptive name; as a plain member the HUD's two tests of it are merged
    int getValue() const { return Value; } // descriptive name
    // Descriptive names. In line where they are used, which computes the event's address as for a member's call.
    float getProgress() const { return Time / Duration; }
    void set(int type, int value, int arg, float duration)
    {
        Type = type;
        Value = value;
        Duration = duration;
        Time = 0.0f;
        BasePoints = arg;
    }

    /* 0x00 */ int Type;
    /* 0x04 */ int Value; // descriptive name: what the HUD shows, mostly points
    /* 0x08 */ float Duration; // descriptive names: the HUD shakes by Time / Duration
    /* 0x0C */ float Time;
    /* 0x10 */ int BasePoints; // points; they pick the colour the HUD draws a landed score in
};

// The name of a trick as the tables give it (descriptive name; 8 bytes, 4-byte aligned).
struct tTrickName {
    union {
        unsigned char Bytes[4];
        int Word0;
    };
    unsigned int Word1;
};

// One of the messages the scoring state shows (descriptive name).
struct tScoreMessage {
    tScoreMessage() { Type = 0; }
    void set(int type, int value, float duration) // descriptive name
    {
        Type = type;
        Value = value;
        Duration = duration;
        Time = 0.0f;
    }
    int getType() const { return Type; } // descriptive name; the display's code only matches with it in some places
    int Type;
    int Value;
    float Duration;
    float Time;
};

// The rider's scoring state as this game has it (the class the rider keeps at 0x8370). 0x1A0 of it is written to the replay. Member names are descriptive.
class cRiderMetrix {
public:
    cRiderMetrix();
    ~cRiderMetrix() {}
    float getCurTrickPower();
    int getCurTrickPointsWithMult();
    int getCurTrickPoints();
    char* getShownTrickName(int* isRepeat);
    void reset();
    float evReset();
    float evAddPoints(int points);
    void addTimeBonus(float seconds);
    void evCheckpoint(int isShowoff, float timeOrLead);
    void showLapsLeft(int count);
    void evCombo();
    void evCollectMultiplier(float multiplier);
    void evFrag();
    void addSpeed(float speed);
    void evSpin(int angle);
    void evFlip(int angle);
    float evLateSpin(int isFakie);
    float evTakeoff(int isFakie, int railslideMode, int isPipe, int isLateSpin);
    void evSpinEnd();
    void evGrabHold(int anim);
    void setGrabPower(int anim);
    void evReleaseGrab(int anim);
    float evWipeout(bool isDeath);
    void update();
    void resetCurTrick();
    void addTrick(const tTrickName* trick, bool isRepeat);
    int roundToHalfTurn(int angle);
    void addGrab(int id);
    int addToHistory(const tTrickName* trick);
    void removeHUDfx(int type);
    void addHUDfx(int type, int value, float duration);
    int buildTrickName(tTrickName* trick, int railslideMode, int isFakie, int isPipe);
    bool isCommentedOn();

    /* 0x000 */ int StateSize;
    /* 0x004 */ int StateMarker;
    /* 0x008 */ int Unknown08; // nothing uses it
    /* 0x00C */ int ScoreIsZero; // descriptive name
    /* 0x010 */ int InitTrickIsFakie;
    /* 0x014 */ int InitTrickIsPipe;
    /* 0x018 */ int InitTrickIsLateSpin;
    /* 0x01C */ int InitTrickRailslideMode;
    /* 0x020 */ float CurTrickPower; // the trick's points, in ten thousands over 0.679
    /* 0x024 */ float Multiplier;
    /* 0x028 */ float CurGrabPowerPerTick;
    /* 0x02C */ int Spin;
    /* 0x030 */ int Flip;
    /* 0x034 */ int CurGrabHoldTicks; // descriptive name
    /* 0x038 */ int CurTrickRailTicks; // descriptive name
    /* 0x03C */ int TicksSinceSpin; // counts once a spin has ended (evSpinEnd); nothing reads it. descriptive name
    /* 0x040 */ int CurTrickAirTicks;
    /* 0x044 */ int BestSpin;
    /* 0x048 */ int BestFlip;
    /* 0x04C */ int Grabs[3];
    /* 0x058 */ tTrickName Name;
    // The run's totals, from here to Score: laid out as the tRiderResult the results screens read (main/gametable.h). The
    // names are SSX Tricky's (its tRiderStats).
    /* 0x060 */ int SpinDegs;
    /* 0x064 */ int FlipDegs;
    /* 0x068 */ int NumGrabs;
    /* 0x06C */ int NumRails;
    /* 0x070 */ int NumTricksLanded;
    /* 0x074 */ int NumResets;
    /* 0x078 */ int NumWipeouts;
    /* 0x07C */ int AwardPoints; // the points of the icons on the course, and how many of each icon
    /* 0x080 */ int Awards500;
    /* 0x084 */ int Awards2000;
    /* 0x088 */ int Awards5000;
    /* 0x08C */ int TimeBonuses1; // of one second
    /* 0x090 */ int TimeBonuses5;
    /* 0x094 */ int TimeBonuses10;
    /* 0x098 */ int Multipliers2; // of twice the points
    /* 0x09C */ int Multipliers3;
    /* 0x0A0 */ int Multipliers5;
    /* 0x0A4 */ int NumFrags;
    /* 0x0A8 */ int NumDeaths;
    /* 0x0AC */ float AirTime; // seconds
    /* 0x0B0 */ float GrabTime;
    /* 0x0B4 */ float RailTime;
    /* 0x0B8 */ float BiggestAirTime;
    /* 0x0BC */ float SumSpeedKmh; // divided by SumTick it is the average speed
    /* 0x0C0 */ float SumTick;
    /* 0x0C4 */ int BestTrickPoints;
    /* 0x0C8 */ tTrickName BestTrick; // the trick that scored BestTrickPoints
    /* 0x0D0 */ int TotalPoints;
    /* 0x0D4 */ tTrickName History[5];
    /* 0x0FC */ int HistoryNext;
    /* 0x100 */ tScoreMessage Messages[10];
    /* 0x1A0 */ cBoarder* Rider;
    /* 0x1A4 */ char Text[0x40];
};
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_AI_RIDERSCORE_H */
