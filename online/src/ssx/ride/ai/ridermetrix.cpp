// Copied from SSX (2000)'s decomp (ai/ridermetrix.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/ridersequenceinfo.h"
#include "main/gametable.h"
#include <string.h>
#include "ai/ridermetrix.h"
#include "ai/trickname.h"
#include <stdio.h>
#include "ai/boarderhandler.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// The parts of a trick's name, by the fields of tTrickNameDef.
extern const char* gStrTrickNameTakeoff[];
extern const char* gStrTrickNameOrient[];
extern const char* gStrTrickNameSpin[];
extern const char* gStrTrickNameReps[];
extern const char* gStrTrickNameFlip[];
extern const char* gStrTrickNameSpecial[];
extern const char* gStrTrickNamePostspin[];
extern const char* gStrTrickNameLand[];
extern const char* gStrTrickNameMonster[];
extern const char* gStrTrickNameRail[];
extern const char* gStrTrickNameRailspin[];
extern const char* gStrTrickNameGrab[];
extern const char* gStrTrickNameTolate[2]; // sized: in small data, so addressed off gp
// The special tricks by the spin (which way and how far) and the flips; the second table for a steep take-off.
extern unsigned char gKickerSpecial[][7][4];
extern unsigned char gWallSpecial[][7][4];
// What the list of tricks reads of the rider's roster entry (descriptive name).
extern float gWipeoutBoost[];

// tTrickNameDef's fields as one 64-bit word, which the writes here take it for (descriptive name).
struct tTrickNameBits {
    unsigned long long special : 8;
    unsigned long long grab : 8;
    unsigned long long lateGrab : 8;
    unsigned long long spin : 4;
    unsigned long long postSpin : 4;
    unsigned long long monster : 4;
    unsigned long long railSpin : 4;
    unsigned long long flip : 4;
    unsigned long long rail : 4;
    unsigned long long takeoff : 4;
    unsigned long long land : 4;
    unsigned long long reps : 3;
    unsigned long long orient : 3;
    unsigned long long toLate : 2;
};

// Writes a trick's name from the parts the tables give.
void gGenTrickName(char* text, const tTrickNameDef* name)
{
    sprintf(text, "%s%s%s%s%s%s%s%s%s%s%s%s%s%s", gStrTrickNameRail[name->rail], gStrTrickNameRailspin[name->railSpin], gStrTrickNameTakeoff[name->takeoff],
                  gStrTrickNameOrient[name->orient], gStrTrickNameSpin[name->spin], gStrTrickNameReps[name->reps], gStrTrickNameFlip[name->flip],
                  gStrTrickNameSpecial[name->special], gStrTrickNamePostspin[name->postSpin], gStrTrickNameGrab[name->grab],
                  gStrTrickNameTolate[name->toLate], gStrTrickNameGrab[name->lateGrab], gStrTrickNameLand[name->land],
                  gStrTrickNameMonster[name->monster]);
}

// Without a rider yet.
cRiderMetrix::cRiderMetrix()
{
    Rider = 0;
    reset();
    evReset();
}

// What the trick being made is worth, 0 at least; its points are ten thousand times it.
float cRiderMetrix::getCurTrickPower()
{
    float points = CurTrickPower * 0.6786545f;
    return points < 0.0f ? 0.0f : points;
}

// The trick's points with the multiplier, rounded to ten.
int cRiderMetrix::getCurTrickPointsWithMult()
{
    ASSERT(Multiplier >= 1.0f);
    float points = Multiplier * CurTrickPower * 0.6786545f;
    if (points < 0.0f) {
        return 0;
    }
    int score = EA::Math::floatToInt(points * 10000.0f + 5.0f);
    return score - score % 10;
}

// The trick's points without the multiplier, rounded to ten.
int cRiderMetrix::getCurTrickPoints()
{
    float points = CurTrickPower * 0.6786545f;
    if (points < 0.0f) {
        return 0;
    }
    int score = EA::Math::floatToInt(points * 10000.0f + 5.0f);
    return score - score % 10;
}

// The name of the trick on show, 0 if there is none, and whether it is a repeat.
char* cRiderMetrix::getShownTrickName(int* isRepeat)
{
    *isRepeat = 0;
    for (int i = 0; i < 10; i++) {
        int type = Messages[i].Type;
        *isRepeat = type == kHFX_RepeatTrickName;
        if (*isRepeat || type == kHFX_TrickName) {
            return Text;
        }
    }
    return 0;
}

// Clears the run's totals, the messages and the recent tricks.
void cRiderMetrix::reset()
{
    MEM_fill(&SpinDegs, 0, sizeof(tRiderResult));
    BestTrickPoints = -1;
    tScoreMessage* message = Messages;
    for (int i = 0; i < 10; i++, message++) {
        message->Type = kHFX_None;
    }
    MEM_fill(History, 0, 0x28);
    ScoreIsZero = 0;
    HistoryNext = 0;
    Multiplier = 1.0f;
    CurGrabPowerPerTick = 1.0f;
}

// The rider is put back on the course: he loses the trick. Returns what it does to the boost, as the others do.
float cRiderMetrix::evReset()
{
    int score = getCurTrickPointsWithMult();
    if (score > 0) {
        addHUDfx(kHFX_LosePoints, score, 1.5f);
    }
    resetCurTrick();
    NumResets++;
    return -0.11108152f;
}

// He takes an icon that gives points.
float cRiderMetrix::evAddPoints(int points)
{
    AwardPoints += points;
    addHUDfx(kHFX_AwardPoints, points, 2.5f);
    if (points == 500) {
        Awards500++;
    }
    if (points == 2000) {
        Awards2000++;
    }
    if (points == 5000) {
        Awards5000++;
    }
    return 0.04001183f;
}

// He takes an icon that gives seconds.
void cRiderMetrix::addTimeBonus(float seconds)
{
    addHUDfx(kHFX_TimeBonus, EA::Math::floatToInt(seconds), 2.5f);
    if (EA::Math::floatToInt(seconds) == 1) {
        TimeBonuses1++;
    }
    if (EA::Math::floatToInt(seconds) == 5) {
        TimeBonuses5++;
    }
    if (EA::Math::floatToInt(seconds) == 10) {
        TimeBonuses10++;
    }
}

// Shows the seconds a checkpoint gives in showoff, or in a race how far ahead the rider is.
void cRiderMetrix::evCheckpoint(int isShowoff, float timeOrLead)
{
    gpBXAudio->SayCheckpoint();
    if (isShowoff) {
        addHUDfx(kHFX_CheckpointTime, EA::Math::floatToInt(timeOrLead), 2.5f);
    } else {
        addHUDfx(kHFX_CheckpointLead, EA::Math::floatToInt(-timeOrLead), 5.0f);
    }
}

// Shows how many laps are left when it is at least two.
void cRiderMetrix::showLapsLeft(int count)
{
    if (count >= 2) {
        addHUDfx(kHFX_LapsLeft, count, 2.5f);
    }
}

// A combo: a trick from or to a rail, or with more than one grab.
void cRiderMetrix::evCombo()
{
    if (isCommentedOn()) {
        gpBXAudio->SayCombo();
    }
    addHUDfx(kHFX_Combo, -1, 1.5f);
}

// He takes an icon that multiplies the trick's points; a lower one than he has does nothing.
void cRiderMetrix::evCollectMultiplier(float multiplier)
{
    ASSERT(multiplier >= 1.0f);
    if (EA::Math::floatToInt(multiplier) == 2) {
        Multipliers2++;
    }
    if (EA::Math::floatToInt(multiplier) == 3) {
        Multipliers3++;
    }
    if (EA::Math::floatToInt(multiplier) == 5) {
        Multipliers5++;
    }
    if (Multiplier < multiplier) {
        addHUDfx(kHFX_TrickMultiplier, EA::Math::floatToInt(multiplier), -1.0f);
        Multiplier = multiplier;
    }
}

// He has knocked another rider down.
void cRiderMetrix::evFrag()
{
    NumFrags++;
    addHUDfx(kHFX_Frag, 0, 1.5f);
}

// Adds this tick's speed to what the average is made from.
void cRiderMetrix::addSpeed(float speed)
{
    SumSpeedKmh += speed * 0.0360000022f;
    SumTick += 1.0f;
}

// How far he has spun, in degrees: each half turn more scores once.
void cRiderMetrix::evSpin(int angle)
{
    Spin = angle;
    int rounded = roundToHalfTurn(angle < 0 ? -angle : angle);
    if (BestSpin < rounded) {
        BestSpin = rounded;
        CurTrickPower += 0.07035434f;
    }
}

// How far he has flipped: each full turn more scores once.
void cRiderMetrix::evFlip(int angle)
{
    Flip = angle;
    int rounded = roundToHalfTurn(angle < 0 ? -angle : angle);
    if (BestFlip < rounded && rounded % 360 == 0) {
        BestFlip = rounded;
        CurTrickPower += 0.24898997f;
    }
}

// A grab starts: its points by how many the trick already has, and the rate they grow at by the anim.
void cRiderMetrix::evGrabHold(int anim)
{
    int count;
    for (count = 0; count < 3; count++) {
        if (Grabs[count] == 0) {
            break;
        }
    }
    CurGrabHoldTicks = 0;
    CurTrickPower += (count + 1) * 0.04229752f;
    switch (anim) {
    case kAID_T_CANADIAN:
    case kAID_T_CHICKENSALAD:
    case kAID_T_CRAIL:
    case kAID_T_IGUANA:
    case kAID_T_MELANCHOLY:
    case kAID_T_ROCKET:
    case kAID_T_SKUNK:
    case kAID_T_SLOBAIR:
    case kAID_T_SPAGHETTI:
    case kAID_T_STALEMASKY:
    case kAID_T_SWISSCHEESE:
    case kAID_TW_INDY:
    case kAID_TW_METHOD:
    case kAID_TW_MUTE:
    case kAID_TW_STALEFISH:
        CurGrabPowerPerTick = 2.0f;
        break;
    case kAID_TW_CANADIAN:
    case kAID_TW_CHICKENSALAD:
    case kAID_TW_CRAIL:
    case kAID_TW_IGUANA:
    case kAID_TW_MELANCHOLY:
    case kAID_TW_ROCKET:
    case kAID_TW_SKUNK:
    case kAID_TW_SLOBAIR:
    case kAID_TW_SPAGHETTI:
    case kAID_TW_STALEMASKY:
    case kAID_TW_SWISSCHEESE:
        CurGrabPowerPerTick = 4.0f;
        break;
    case kAID_T_CROSS:
    case kAID_T_EXPERIMENT:
    case kAID_TW_FLYINGSQUIRREL:
    case kAID_TW_STIFFY:
        CurGrabPowerPerTick = 2.5f;
        break;
    case kAID_TW_CROSS:
    case kAID_TW_EXPERIMENT:
        CurGrabPowerPerTick = 5.0f;
        break;
    case kAID_T_FLYINGSQUIRREL:
    case kAID_T_STIFFY:
        CurGrabPowerPerTick = 1.25f;
        break;
    case kAID_T_INDY:
    case kAID_T_METHOD:
    case kAID_T_MUTE:
    case kAID_T_STALEFISH:
        CurGrabPowerPerTick = 1.0f;
        break;
    case kAID_T_JAPAN:
    case kAID_T_LEIN:
    case kAID_T_NUCLEAR:
    case kAID_T_ROASTBEEF:
    case kAID_T_SEATBELTAIR:
        CurGrabPowerPerTick = 1.5f;
        break;
    case kAID_TW_JAPAN:
    case kAID_TW_LEIN:
    case kAID_TW_NUCLEAR:
    case kAID_TW_ROASTBEEF:
    case kAID_TW_SEATBELTAIR:
        CurGrabPowerPerTick = 3.0f;
        break;
    case kAID_T_NOSEGRAB:
    case kAID_T_TAILGRAB:
        CurGrabPowerPerTick = 1.75f;
        break;
    case kAID_TW_NOSEGRAB:
    case kAID_TW_TAILGRAB:
        CurGrabPowerPerTick = 3.5f;
        break;
    default:
        ASSERT(0);
        break;
    }
}

// The rate a grab's points grow at, by the anim.
void cRiderMetrix::setGrabPower(int anim)
{
    switch (anim) {
    case kAID_T_CANADIAN:
    case kAID_T_CHICKENSALAD:
    case kAID_T_CRAIL:
    case kAID_T_IGUANA:
    case kAID_T_MELANCHOLY:
    case kAID_T_ROCKET:
    case kAID_T_SKUNK:
    case kAID_T_SLOBAIR:
    case kAID_T_SPAGHETTI:
    case kAID_T_STALEMASKY:
    case kAID_T_SWISSCHEESE:
    case kAID_TW_INDY:
    case kAID_TW_METHOD:
    case kAID_TW_MUTE:
    case kAID_TW_STALEFISH:
        CurGrabPowerPerTick = 2.0f;
        break;
    case kAID_TW_CANADIAN:
    case kAID_TW_CHICKENSALAD:
    case kAID_TW_CRAIL:
    case kAID_TW_IGUANA:
    case kAID_TW_MELANCHOLY:
    case kAID_TW_ROCKET:
    case kAID_TW_SKUNK:
    case kAID_TW_SLOBAIR:
    case kAID_TW_SPAGHETTI:
    case kAID_TW_STALEMASKY:
    case kAID_TW_SWISSCHEESE:
        CurGrabPowerPerTick = 4.0f;
        break;
    case kAID_T_CROSS:
    case kAID_T_EXPERIMENT:
    case kAID_TW_FLYINGSQUIRREL:
    case kAID_TW_STIFFY:
        CurGrabPowerPerTick = 2.5f;
        break;
    case kAID_TW_CROSS:
    case kAID_TW_EXPERIMENT:
        CurGrabPowerPerTick = 5.0f;
        break;
    case kAID_T_FLYINGSQUIRREL:
    case kAID_T_STIFFY:
        CurGrabPowerPerTick = 1.25f;
        break;
    case kAID_T_INDY:
    case kAID_T_METHOD:
    case kAID_T_MUTE:
    case kAID_T_STALEFISH:
        CurGrabPowerPerTick = 1.0f;
        break;
    case kAID_T_JAPAN:
    case kAID_T_LEIN:
    case kAID_T_NUCLEAR:
    case kAID_T_ROASTBEEF:
    case kAID_T_SEATBELTAIR:
        CurGrabPowerPerTick = 1.5f;
        break;
    case kAID_TW_JAPAN:
    case kAID_TW_LEIN:
    case kAID_TW_NUCLEAR:
    case kAID_TW_ROASTBEEF:
    case kAID_TW_SEATBELTAIR:
        CurGrabPowerPerTick = 3.0f;
        break;
    case kAID_T_NOSEGRAB:
    case kAID_T_TAILGRAB:
        CurGrabPowerPerTick = 1.75f;
        break;
    case kAID_TW_NOSEGRAB:
    case kAID_TW_TAILGRAB:
        CurGrabPowerPerTick = 3.5f;
        break;
    default:
        ASSERT(0);
        break;
    }
}

// A grab ends: it goes into the trick, and its time into the run's total.
void cRiderMetrix::evReleaseGrab(int anim)
{
    if (CurGrabHoldTicks >= 0) {
        int id = kGrab_None;
        switch (anim) {
        case kAID_T_CANADIAN:
            id = kGrab_CanadianBacon;
            break;
        case kAID_TW_CANADIAN:
            id = kGrab_CanadianBackBacon;
            break;
        case kAID_T_CHICKENSALAD:
            id = kGrab_ChickenSalad;
            break;
        case kAID_TW_CHICKENSALAD:
            id = kGrab_RubberChickenSalad;
            break;
        case kAID_T_CRAIL:
            id = kGrab_Crail;
            break;
        case kAID_TW_CRAIL:
            id = kGrab_HolyCrail;
            break;
        case kAID_T_CROSS:
            id = kGrab_Cross;
            break;
        case kAID_TW_CROSS:
            id = kGrab_CrossTheRoad;
            break;
        case kAID_T_EXPERIMENT:
            id = kGrab_Experimental;
            break;
        case kAID_TW_EXPERIMENT:
            id = kGrab_UnethicalExperimental;
            break;
        case kAID_T_FLYINGSQUIRREL:
            id = kGrab_FlyingSquirrel;
            break;
        case kAID_TW_FLYINGSQUIRREL:
            id = kGrab_SkinnedFlyingSquirrel;
            break;
        case kAID_T_IGUANA:
            id = kGrab_Iguana;
            break;
        case kAID_TW_IGUANA:
            id = kGrab_IguanaKabob;
            break;
        case kAID_T_INDY:
            id = kGrab_Indy;
            break;
        case kAID_TW_INDY:
            id = kGrab_SinfulIndy;
            break;
        case kAID_T_JAPAN:
            id = kGrab_Japan;
            break;
        case kAID_TW_JAPAN:
            id = kGrab_MadeInJapan;
            break;
        case kAID_T_LEIN:
            id = kGrab_Lein;
            break;
        case kAID_TW_LEIN:
            id = kGrab_MeanLein;
            break;
        case kAID_T_MELANCHOLY:
            id = kGrab_Melancholy;
            break;
        case kAID_TW_MELANCHOLY:
            id = kGrab_GleefulMelancholy;
            break;
        case kAID_T_METHOD:
            id = kGrab_Method;
            break;
        case kAID_TW_METHOD:
            id = kGrab_MethodMadness;
            break;
        case kAID_T_MUTE:
            id = kGrab_Mute;
            break;
        case kAID_TW_MUTE:
            id = kGrab_Mutation;
            break;
        case kAID_T_NOSEGRAB:
            id = kGrab_Nosegrab;
            break;
        case kAID_TW_NOSEGRAB:
            id = kGrab_Nosebleed;
            break;
        case kAID_T_NUCLEAR:
            id = kGrab_Nuclear;
            break;
        case kAID_TW_NUCLEAR:
            id = kGrab_NuclearReactor;
            break;
        case kAID_T_ROASTBEEF:
            id = kGrab_RoastBeef;
            break;
        case kAID_TW_ROASTBEEF:
            id = kGrab_RoastBeefJerky;
            break;
        case kAID_T_ROCKET:
            id = kGrab_Rocket;
            break;
        case kAID_TW_ROCKET:
            id = kGrab_RocketBooster;
            break;
        case kAID_T_SEATBELTAIR:
            id = kGrab_Seatbelt;
            break;
        case kAID_TW_SEATBELTAIR:
            id = kGrab_BuckledSeatbelt;
            break;
        case kAID_T_SKUNK:
            id = kGrab_Skunk;
            break;
        case kAID_TW_SKUNK:
            id = kGrab_FunkySkunk;
            break;
        case kAID_T_SLOBAIR:
            id = kGrab_Slob;
            break;
        case kAID_TW_SLOBAIR:
            id = kGrab_TotalSlob;
            break;
        case kAID_T_SPAGHETTI:
            id = kGrab_Spaghetti;
            break;
        case kAID_TW_SPAGHETTI:
            id = kGrab_MeatballedSpaghetti;
            break;
        case kAID_T_STIFFY:
            id = kGrab_Stiffy;
            break;
        case kAID_TW_STIFFY:
            id = kGrab_IffyStiffy;
            break;
        case kAID_T_STALEFISH:
            id = kGrab_Stalefish;
            break;
        case kAID_TW_STALEFISH:
            id = kGrab_FiletOStalefish;
            break;
        case kAID_T_STALEMASKY:
            id = kGrab_Stalemaskey;
            break;
        case kAID_TW_STALEMASKY:
            id = kGrab_FreshStalemaskey;
            break;
        case kAID_T_SWISSCHEESE:
            id = kGrab_SwissCheese;
            break;
        case kAID_TW_SWISSCHEESE:
            id = kGrab_RipeSwissCheese;
            break;
        case kAID_T_TAILGRAB:
            id = kGrab_Tailgrab;
            break;
        case kAID_TW_TAILGRAB:
            id = kGrab_TailWag;
            break;
        }
        addGrab(id);
        NumGrabs++;
        GrabTime += CurGrabHoldTicks * (1.0f / 60.0f);
        CurGrabHoldTicks = -1;
    }
}

// A spin starts in the air after another trick, which is named and closed.
float cRiderMetrix::evLateSpin(int isFakie)
{
    tTrickName trick;
    if (buildTrickName(&trick, 0, isFakie, 0)) {
        addTrick(&trick, addToHistory(&trick) > 0);
    }
    Spin = 0;
    Flip = 0;
    BestSpin = 0;
    BestFlip = 0;
    TicksSinceSpin = 0;
    InitTrickRailslideMode = 0;
    CurGrabHoldTicks = -1;
    CurTrickRailTicks = -1;
    MEM_fill(Grabs, 0, sizeof(Grabs));
    evTakeoff(isFakie, 0, 0, 1);
    return 0.0f;
}

// He takes off, from the ground or a rail (railslideMode). After a slide, that is named and scored first. Then notes
// how the new trick begins.
float cRiderMetrix::evTakeoff(int isFakie, int railslideMode, int isPipe, int isLateSpin)
{
    if (isCommentedOn()) {
        gpBXAudio->NumTrickNamesSaid = 0; // PORT: by name, as they lie elsewhere natively
        gpBXAudio->MaySayTrickName = 1;
    }
    float result = 0.0f;
    if (InitTrickRailslideMode != kRSM_None) {
        Spin = roundToHalfTurn(Spin);
        int halves = abs(Spin / 180);
        NumRails++;
        RailTime += CurTrickRailTicks * (1.0f / 60.0f);
        tTrickName name;
        MEM_fill(&name, 0, sizeof(name));
        ps2_ptr_cast<tTrickNameBits*>(&name)->rail = railslideMode;
        ps2_ptr_cast<tTrickNameBits*>(&name)->railSpin = halves;
        addTrick(&name, false);
    // ONLINE: checkTrickGoals ticks tricks off in a book that nobody has here
        result = getCurTrickPower();
        int points = getCurTrickPointsWithMult();
        if (points > 0) {
            addHUDfx(kHFX_EarnPoints, points, 2.5f);
            TotalPoints += points;
            if (BestTrickPoints < points) {
                BestTrickPoints = points;
                BestTrick = name;
            }
        }
        resetCurTrick();
        Multiplier = isFakie ? 1.3f : 1.0f;
    }
    if (CurTrickAirTicks < 0) {
        CurTrickAirTicks = 0;
    }
    InitTrickIsFakie = isFakie;
    InitTrickIsPipe = isPipe;
    InitTrickRailslideMode = railslideMode;
    InitTrickIsLateSpin = isLateSpin;
    return result;
}

// The spin has come to rest (cSpinControl): starts TicksSinceSpin.
void cRiderMetrix::evSpinEnd()
{
    if (!TicksSinceSpin) {
        TicksSinceSpin = 1;
    }
}

// A trick is landed, on the ground or (with a railslideMode) on a rail: it is named and its points counted, less the more
// often it was done lately; a rider who has finished gets nothing. Returns what it adds to the boost.
float evLand(cRiderMetrix* scoring, int railslideMode, int isFakie, int isPipe)
{
    tTrickName trick;
    int repeats = 0;
    int named = scoring->buildTrickName(&trick, railslideMode, isFakie, isPipe);
    if (named) {
        if (scoring->InitTrickRailslideMode) {
            scoring->CurTrickPower += 0.19987728f;
        }
        if (railslideMode) {
            scoring->CurTrickPower += 0.18031093f;
        }
        if (scoring->InitTrickIsLateSpin == 0) {
            repeats = scoring->addToHistory(&trick);
        }
        scoring->addTrick(&trick, repeats > 0);
    // ONLINE: checkTrickGoals ticks tricks off in a book that nobody has here
    } else {
        repeats = 0;
    }
    if (scoring->Rider->FinishTime >= 0) {
        scoring->resetCurTrick();
        scoring->Multiplier = 1.0f;
        return 0.0f;
    }
    float result = scoring->getCurTrickPower() / (repeats + 1);
    scoring->SpinDegs += abs(scoring->Spin);
    scoring->FlipDegs += abs(scoring->Flip);
    int points = scoring->getCurTrickPointsWithMult() / (repeats + 1);
    if (points > 0) {
        if (repeats > 0) {
            scoring->addHUDfx(kHFX_EarnRepeatPoints, points, 2.5f);
        } else {
            scoring->addHUDfx(kHFX_EarnPoints, points, 2.5f);
        }
        scoring->TotalPoints += points;
        scoring->NumTricksLanded++;
    }
    if (named && scoring->BestTrickPoints < points) {
        scoring->BestTrickPoints = points;
        scoring->BestTrick = trick;
    }
    float time = scoring->CurTrickAirTicks * (1.0f / 60.0f);
    if (time > 0.0f) {
        scoring->AirTime += time;
        if (scoring->BiggestAirTime < time) {
            scoring->BiggestAirTime = time;
        }
    }
    if (railslideMode) {
        int count = scoring->CurTrickRailTicks;
        scoring->resetCurTrick();
        scoring->CurTrickRailTicks = count + 1;
    } else {
        scoring->resetCurTrick();
    }
    scoring->InitTrickRailslideMode = railslideMode;
    scoring->Multiplier = 1.0f;
    return result;
}

// He falls (isDeath: another rider knocked him down): he loses the trick. Returns what it does to his boost, which is
// nothing.
float cRiderMetrix::evWipeout(bool isDeath)
{
    if (isDeath) {
        NumDeaths++;
        addHUDfx(kHFX_Death, 0, 1.5f);
    } else {
        NumWipeouts++;
    }
    int score = getCurTrickPointsWithMult();
    if (score > 0) {
        addHUDfx(kHFX_LosePoints, score, 1.5f);
    }
    resetCurTrick();
    return gWipeoutBoost[0];
}

// One frame.
void cRiderMetrix::update()
{
    if (!tickFrame60()) { // PORT: it counts 60ths of a second (ps2/tick.h)
        if (ScoreIsZero) {
            TotalPoints = 0;
        }
        return;
    }
    if (CurTrickAirTicks >= 0) {
        CurTrickAirTicks++;
    }
    if (CurGrabHoldTicks >= 0) {
        ASSERT(CurGrabPowerPerTick >= 1.0f);
        CurGrabHoldTicks++;
        CurTrickPower += CurGrabPowerPerTick * 0.000766731042f;
    }
    if (CurTrickRailTicks >= 0) {
        CurTrickRailTicks++;
        CurTrickPower += 0.0021361208f;
    }
    if (TicksSinceSpin > 0) {
        TicksSinceSpin++;
    }
    int flag = ScoreIsZero;
    tScoreMessage* message = Messages;
    for (int i = 0; i < 10; i++, message++) {
        if (message->Type) {
            if (message->Duration > 0.0f) {
                message->Time += 0.016666668f;
                if (message->Duration <= message->Time) {
                    message->Type = kHFX_None;
                }
            }
        }
    }
    if (flag) {
        TotalPoints = 0;
    }
}

// Forgets the trick being made.
void cRiderMetrix::resetCurTrick()
{
    Spin = 0;
    Flip = 0;
    BestSpin = 0;
    BestFlip = 0;
    CurTrickPower = 0.0f;
    TicksSinceSpin = 0;
    InitTrickRailslideMode = 0;
    CurGrabHoldTicks = -1;
    CurTrickRailTicks = -1;
    CurTrickAirTicks = -1;
    Multiplier = 1.0f;
    MEM_fill(Grabs, 0, sizeof(Grabs));
    removeHUDfx(kHFX_TrickMultiplier);
}

// Shows a trick's name and lets the announcer say it.
void cRiderMetrix::addTrick(const tTrickName* trick, bool isRepeat)
{
    Name = *trick;
    gGenTrickName(Text, ps2_ptr_cast<const tTrickNameDef*>(trick));
    if (isCommentedOn()) {
        if (isRepeat) {
            gpBXAudio->SayRepeatedTrick();
        } else {
            gpBXAudio->SayTrick(ps2_ptr_cast<const tTrickNameDef*>(trick), getCurTrickPointsWithMult());
        }
    }
    if (isRepeat) {
        addHUDfx(kHFX_RepeatTrickName, 0, 3.000296f);
    } else {
        addHUDfx(kHFX_TrickName, 0, 3.000296f);
    }
    if ((trick->Word1 & 0xF00000) == kLand_ToRail << 20 || (trick->Word1 & 0xF0000) == kTakeoff_RailTo << 16 ||
        (trick->Word1 & 0xF0000) == kTakeoff_RailToSwitch << 16 || (trick->Word1 & 0xC0000000) == 0x40000000) {
        evCombo();
    }
}

// The angle rounded to a half turn.
int cRiderMetrix::roundToHalfTurn(int angle)
{
    int rest = angle % 180;
    if (rest < -90) {
        int base = angle - 180;
        angle = base - rest;
    } else if (rest > 90) {
        int base = angle + 180;
        angle = base - rest;
    } else {
        angle -= rest;
    }
    return angle;
}

// Adds a grab (an eTrickNameGrab) to the trick's, once.
void cRiderMetrix::addGrab(int id)
{
    for (int i = 0; i < 3; i++) {
        if (Grabs[i] == id || Grabs[i] == 0) {
            Grabs[i] = id;
            break;
        }
    }
}

// Counts how often the trick is among the last five, and adds it to them.
int cRiderMetrix::addToHistory(const tTrickName* trick)
{
    int word0 = trick->Word0;
    unsigned int word1 = trick->Word1;
    int count = 0;
    for (int i = 0; i < 5; i++) {
        const tTrickName& entry = History[i];
        unsigned int entryWord1 = entry.Word1;
        if (entry.Word0 == word0 && entryWord1 == word1 && trick->Bytes[2] != kGrab_Combo && trick->Bytes[0] != kSpecial_Unnamed) {
            count++;
        }
    }
    History[HistoryNext] = *trick;
    HistoryNext = (HistoryNext + 1) % 5;
    return count;
}

// Takes the messages of a type off the screen.
void cRiderMetrix::removeHUDfx(int type)
{
    for (int i = 9; i >= 0; i--) {
        if (Messages[9 - i].Type == type) {
            Messages[9 - i].Type = kHFX_None;
        }
    }
}

// Adds a message, in the place of one of its kind or of an old one.
void cRiderMetrix::addHUDfx(int type, int value, float duration)
{
    float one = 1.0f;
    int slot = -1;
    if (type == kHFX_TrickName || type == kHFX_RepeatTrickName) {
        for (int i = 0; i < 10; i++) {
            ASSERT(i >= 0);
            if ((*(Messages + i)).Type == kHFX_TrickName) {
                slot = i;
                break;
            }
            if ((*(Messages + i)).Type == kHFX_RepeatTrickName) {
                slot = i;
                break;
            }
        }
    }
    if (type == kHFX_TrickMultiplier) {
        for (int i = 0; i < 10; i++) {
            if ((*(Messages + i)).Type == kHFX_TrickMultiplier) {
                slot = i;
                break;
            }
        }
    }
    if (slot < 0) {
        for (int i = 0; i < 10; i++) {
            if ((*(Messages + i)).Type == kHFX_None) {
                slot = i;
                break;
            }
            if ((*(Messages + i)).Time / (*(Messages + i)).Duration < one) {
                slot = i;
            }
        }
    }
    (*(Messages + slot)).set(type, value, duration);
}

// Names the trick from what was done in the air or on the rail. True when there is something to score.
int cRiderMetrix::buildTrickName(tTrickName* trick, int railslideMode, int isFakie, int isPipe)
{
    MEM_fill(trick, 0, sizeof(tTrickName));
    tTrickNameDef* name = ps2_ptr_cast<tTrickNameDef*>(trick);
    if (InitTrickIsFakie) {
        Spin = -Spin;
    }
    if (InitTrickRailslideMode == kRSM_BS) {
        Flip = -Flip;
    }
    Spin = roundToHalfTurn(Spin);
    Flip = roundToHalfTurn(Flip);
    int unknown = 0;
    int matched = 0;
    int flips = abs(Flip / 360);
    int halves = abs(Spin / 180);
    // how many of the flips have a turn and a half of spin of their own
    int column = halves;
    int row = flips;
    while (flips > 0 && halves >= 3) {
        flips--;
        halves -= 3;
        matched++;
    }
    flips = row;
    halves = column;
    if (Spin > 0 || halves >= 11) {
        column += 10;
    }
    if (Flip < 0 || row >= 4) {
        row += 3;
    }
    int grabs;
    for (grabs = 0; grabs < 3; grabs++) {
        if (Grabs[grabs] == 0) {
            break;
        }
    }
    if (InitTrickRailslideMode) {
        if (InitTrickIsFakie) {
            name->takeoff = kTakeoff_RailToSwitch;
        } else {
            name->takeoff = kTakeoff_RailTo;
        }
    } else if (InitTrickIsFakie) {
        name->takeoff = kTakeoff_Switch;
    }
    if (column < 21 && row < 7) {
        if (InitTrickIsPipe && isPipe) {
            name->special = gWallSpecial[column][row][0];
        } else {
            name->special = gKickerSpecial[column][row][0];
        }
    } else {
        unknown = 1;
    }
    if (!name->special) {
        if (halves > 0) {
            if (Spin > 0) {
                name->orient = kOrient_BS;
            } else {
                name->orient = kOrient_FS;
            }
        }
        if (!flips) {
            name->spin = halves;
        }
        name->reps = flips;
        if (flips > 0) {
            if (matched > 0 && matched == flips) {
                if (Flip > 0) {
                    name->flip = kFlip_Misty;
                } else {
                    name->flip = kFlip_Rodeo;
                }
            } else if (Flip > 0) {
                name->flip = kFlip_Front;
            } else {
                name->flip = kFlip_Back;
            }
        }
    }
    if (flips > 0 && halves != flips * 3 && halves < 11) {
        name->postSpin = halves;
    }
    if (railslideMode) {
        name->land = kLand_ToRail;
    } else if (!name->special && (!matched || name->postSpin)) {
        if (isFakie && !InitTrickIsFakie) {
            name->land = kLand_ToFakie;
        } else if (!halves && !flips && grabs > 0) {
            name->land = kLand_Air;
        }
    }
    if (grabs > 0) {
        name->grab = Grabs[0];
        if (grabs >= 2) {
            name->toLate = 1;
            if (grabs == 2) {
                name->lateGrab = Grabs[1];
            } else {
                name->lateGrab = kGrab_Combo;
            }
        }
    }
    if (unknown) {
        MEM_fill(trick, 0, sizeof(tTrickName));
        name->special = kSpecial_Unnamed;
    }
    return flips > 0 || halves > 0 || grabs > 0;
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

// Whether a grab is one of the four plain ones (indy, method, mute, stalefish) or its tweaked form. Nothing calls it.
// Descriptive name.
int isBasicGrab(void* object, int grab)
{
    switch (grab) {
    case kGrab_None:
        return 0;
    case kGrab_Indy:
    case kGrab_SinfulIndy:
    case kGrab_Method:
    case kGrab_MethodMadness:
    case kGrab_Mute:
    case kGrab_Mutation:
    case kGrab_Stalefish:
    case kGrab_FiletOStalefish:
        return 1;
    default:
        return 0;
    }
}

// Whether it is any other grab. Nothing calls it. Descriptive name.
int isAdvancedGrab(void* object, int grab)
{
    switch (grab) {
    case kGrab_None:
    case kGrab_Indy:
    case kGrab_SinfulIndy:
    case kGrab_Method:
    case kGrab_MethodMadness:
    case kGrab_Mute:
    case kGrab_Mutation:
    case kGrab_Stalefish:
    case kGrab_FiletOStalefish:
        return 0;
    default:
        return 1;
    }
}

// Whether the rider is the one the game follows (isFocusRider) and hasn't finished.
bool cRiderMetrix::isCommentedOn()
{
    ASSERT(Rider);
    bool result = false;
    cBoarder* rider = Rider;
    if (gApplication.getGame()->isFocusRider(rider->AIIndex)) {
        result = false;
        if (Rider->FinishTime < 0) {
            result = true;
        }
    }
    return result;
}

// The unit's initialised data (retail's values; scripts/check_data.py compares them).

const char* gStrTrickNameTakeoff[4] = { "", "Switch ", "Rail To ", "Rail To Switch " };

const char* gStrTrickNameOrient[4] = { "", "FS ", "BS ", 0 };

const char* gStrTrickNameReps[4] = { "", "", "Double ", "Triple " };

const char* gStrTrickNameFlip[6] = { "", "Front Flip ", "Back Flip ", "Rodeo ", "Misty ", 0 };

const char* gStrTrickNamePostspin[12] = {
    "", "180 ", "360 ", "540 ", "720 ", "900 ", "1080 ", "1260 ", "1440 ", "1620 ", "1800 ", 0,
};

const char* gStrTrickNameLand[4] = { "", "Air", "To Fakie", "To Rail" };

const char* gStrTrickNameMonster[8] = {
    "", "Take a Seat", "Trouble at the Ranch", "Have a Nice Trip", "Look Mom, No Control", "That was Weak",
    "Simply Brutal", "Tumbleina",
};

const char* gStrTrickNameRail[6] = { "", "50/50 Rail ", "Switch 50/50 Rail ", "BS Rail ", "FS Rail ", 0 };

const char* gStrTrickNameRailspin[12] = {
    "", "180 ", "360 ", "540 ", "720 ", "900 ", "1080 ", "1260 ", "1440 ", "1620 ", "1800 ", 0,
};

// Indices into gStrTrickNameSpecial; only the first number of four is one.
unsigned char gKickerSpecial[21][7][4] = {
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 6, 0, 0, 0 }, { 0x10, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x19, 0, 0, 0 }, { 0x23, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x11, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x24, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 7, 0, 0, 0 }, { 0x12, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x1A, 0, 0, 0 }, { 0x25, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 8, 0, 0, 0 }, { 0x13, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x1B, 0, 0, 0 }, { 0x2B, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 9, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x1C, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0xA, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x1D, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x14, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x27, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0xB, 0, 0, 0 }, { 0x15, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x1E, 0, 0, 0 }, { 0x28, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x16, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x29, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0xC, 0, 0, 0 }, { 0x17, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x1F, 0, 0, 0 }, { 0x2A, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0xD, 0, 0, 0 }, { 0x18, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x20, 0, 0, 0 }, { 0x2B, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0xE, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x21, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0xF, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x22, 0, 0, 0 }, { 0, 0, 0, 0 } },
};

unsigned char gWallSpecial[21][7][4] = {
    { { 0, 0, 0, 0 }, { 2, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 2, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 1, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 5, 0, 0, 0 }, { 6, 0, 0, 0 }, { 0x10, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x19, 0, 0, 0 }, { 0x23, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x11, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x24, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 7, 0, 0, 0 }, { 0x12, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x1A, 0, 0, 0 }, { 0x25, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 8, 0, 0, 0 }, { 0x13, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x1B, 0, 0, 0 }, { 0x2B, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 9, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x1C, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0xA, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x1D, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 1, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 3, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x14, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x27, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0xB, 0, 0, 0 }, { 0x15, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x1E, 0, 0, 0 }, { 0x28, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x16, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x29, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0xC, 0, 0, 0 }, { 0x17, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x1F, 0, 0, 0 }, { 0x2A, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0xD, 0, 0, 0 }, { 0x18, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x20, 0, 0, 0 }, { 0x2B, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0xE, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x21, 0, 0, 0 }, { 0, 0, 0, 0 } },
    { { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0xF, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x22, 0, 0, 0 }, { 0, 0, 0, 0 } },
};

const char* gStrTrickNameSpin[12] = {
    "", "180 ", "360 ", "540 ", "720 ", "900 ", "1080 ", "1260 ", "1440 ", "1620 ", "1800 ", 0,
};

const char* gStrTrickNameSpecial[94] = {
    "", "Crippler ", "Egg Flip ", "Mc Twist ", "Haakon Flip ", "Wetcat ", "Full On ", "Breakdancer ",
    "Scratch Artist ", "Famous ", "DJ ", "Mindless ", "Banzai ", "Shiny ", "Torpedo ", "Twister ", "Nose Picker ",
    "Horrifying ", "Gross ", "Backwash ", "Ambulance Trip ", "Ligament ", "Cartilage ", "Hospitalized ",
    "Life Insurance ", "Tripped Out ", "Plain Brown Wrapper ", "Brown Bag ", "Lunch Box ", "Grab Bag ",
    "Crippled Squirrel ", "Montezuma ", "Homesick ", "Double Jointed ", "Spider ", "Chunks ", "Heimlich ",
    "Gargle ", "Sick ", "Shell Cracker ", "Deathwish ", "Iron Lung ", "Multiple Fracture ", "Roadkill ",
    "Blind Date ", "Weird Uncle ", "QA Social Life ", "Pants Down ", "Hobomotion ", "Bucktooth ", "Tee Hee ",
    "Baby Brudda ", "Game Breaker ", "Return of the Ex ", "Tatoo ", "1-900-4-FLIP ", "Salesman ", "1-800-4-FLIP ",
    "Crybaby ", "Dun Dishes ", "Keep on Truckin ", "Redneck ", "Daymaker ", "Sensai ", "Little Friend ",
    "Pretty Boy ", "Lo Rider ", "Grub ", "L8R Werk ", "Nicky Nicky ", "Vixen ", "Klinger ", "Neutered ", "Meow ",
    "Will Back Flip for Food ", "Spank ", "The White Bomb ", "Executive Design ", "Beans and Beer ",
    "Canadian Beer ", "Trippy Duuuude ", "Litterbox ", "Pants Down 2 ", "Baby Taker ", "Out Runem ",
    "Shoulda Pulled Over ", "Pants Down 3 ", "Unwanted Shower ", "Present for Boss ", "Classy ",
    "Future Endeavors ", "The Ultimate Cheeze ", "???", 0,
};

const char* gStrTrickNameGrab[54] = {
    "", "Canadian Bacon ", "Canadian BACK Bacon ", "Chicken Salad ", "RUBBER Chicken Salad ", "Crail ",
    "HOLY Crail ", "Cross ", "Cross THE ROAD ", "Experimental ", "UNETHICAL Experimental ", "Flying Squirrel ",
    "SKINNED Flying Squirrel ", "Iguana ", "Iguana KABOB ", "Indy ", "SINFUL Indy ", "Japan ", "MADE IN Japan ",
    "Lein ", "MEAN Lein ", "Melancholy ", "GLEEFUL Melancholy ", "Method ", "Method MADNESS ", "Mute ",
    "MUTATION ", "Nosegrab ", "NOSEBLEED ", "Nuclear ", "Nuclear REACTOR ", "Roast Beef ", "Roast Beef JERKY ",
    "Rocket ", "Rocket BOOSTER ", "Seatbelt ", "BUCKLED Seatbelt ", "Skunk ", "FUNKY Skunk ", "Slob ",
    "TOTAL Slob ", "Spaghetti ", "MEATBALLED Spaghetti ", "Stiffy ", "IFFY Stiffy ", "Stalefish ",
    "FILET O'Stalefish ", "Stalemaskey ", "FRESH Stalemaskey ", "Swiss Cheese ", "RIPE Swiss Cheese ", "Tailgrab ",
    "Tail WAG ", "Combo Grab ",
};

// The unit's small variables.
const char* gStrTrickNameTolate[2] = {"", "To Late "};
float gWipeoutBoost[1] = { -0.0f };
} // namespace ssx::online::ssx1::ride
