// Copied from SSX Tricky's decomp (ai/ridermetrix.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/motionstates.h"
#include "ai/boarder.h"
#include "outside.h"
#include "math/eamath.h"

#include <stdio.h>
#include "ai/boarderhandler.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
// Descriptive name: which of the colours for a score it gets (ui/hudoverlay.cpp, whose table has the colours too).
static int getScoreColour(int points, void*)
{
    static const float kPoints[6] = { 0.0f, 1001.0f, 2501.0f, 4001.0f, 7501.0f, 11501.0f };
    for (int i = 5; i >= 0; i--) {
        if (points >= kPoints[i]) {
            return i;
        }
    }
    return 0;
}

struct tARGB;

#include "ai/ridermetrix_data.inc"

void gGenTrickName(char* destBuf, const tTrickNameDef* name)
{
    sprintf(destBuf, "%s%s%s%s%s%s%s%s%s%s%s%s%s%s",
            gStrTrickNameRail[name->rail], gStrTrickNameRailspin[name->railSpin], gStrTrickNameTakeoff[name->takeoff],
            gStrTrickNameOrient[name->orient], gStrTrickNameSpin[name->spin], gStrTrickNameReps[name->reps],
            gStrTrickNameFlip[name->flip], gStrTrickNameSpecial[name->special], gStrTrickNamePostspin[name->postSpin],
            gStrTrickNameGrab[name->grab], gStrTrickNameTolate[name->toLate], gStrTrickNameGrab[name->lateGrab],
            gStrTrickNameLand[name->land], gStrTrickNameMonster[name->monster]);
}

cRiderMetrix::cRiderMetrix()
{
    Rider = 0;
    reset();
    evReset();
}

float cRiderMetrix::getCurTrickPower()
{
    float power = CurTrickPower * 0.6786545f;
    return power < 0.0f ? 0.0f : power;
}

int cRiderMetrix::getCurTrickPointsWithMult()
{
    float power = CurTrickPointMult * CurTrickPower * 0.6786545f;
    if (power < 0.0f) {
        return 0;
    }
    // Rounded to tens.
    int points = EA::Math::floatToInt(power * 10000.0f + 5.0f);
    return points - points % 10;
}

int cRiderMetrix::getCurTrickPoints()
{
    float power = CurTrickPower * 0.6786545f;
    if (power < 0.0f) {
        return 0;
    }
    int points = EA::Math::floatToInt(power * 10000.0f + 5.0f);
    return points - points % 10;
}

char* cRiderMetrix::getShownTrickName(int* isRepeat)
{
    *isRepeat = 0;
    tRiderScoreEvent* event = Events;
    for (int i = 0; i < kNumHUDfx; i++, event++) {
        int type = event->Type;
        *isRepeat = type == kHFX_RepeatTrickName;
        if (*isRepeat || type == kHFX_TrickName) {
            return LastTrickName;
        }
    }
    return 0;
}

// Descriptive name: gives a grade for the points it takes a rider of each rank, from rank 0, the best, to rank 9.
#define GIVE_GRADE(grade, points0, points1, points2, points3, points4, points5, points6, points7, points8, points9) \
    if (rank == 0 && points >= points0) {                                                                           \
        return grade;                                                                                               \
    }                                                                                                               \
    if (rank == 1 && points >= points1) {                                                                           \
        return grade;                                                                                               \
    }                                                                                                               \
    if (rank == 2 && points >= points2) {                                                                           \
        return grade;                                                                                               \
    }                                                                                                               \
    if (rank == 3 && points >= points3) {                                                                           \
        return grade;                                                                                               \
    }                                                                                                               \
    if (rank == 4 && points >= points4) {                                                                           \
        return grade;                                                                                               \
    }                                                                                                               \
    if (rank == 5 && points >= points5) {                                                                           \
        return grade;                                                                                               \
    }                                                                                                               \
    if (rank == 6 && points >= points6) {                                                                           \
        return grade;                                                                                               \
    }                                                                                                               \
    if (rank == 7 && points >= points7) {                                                                           \
        return grade;                                                                                               \
    }                                                                                                               \
    if (rank == 8 && points >= points8) {                                                                           \
        return grade;                                                                                               \
    }                                                                                                               \
    if (rank == 9 && points >= points9) {                                                                           \
        return grade;                                                                                               \
    }

int cRiderMetrix::getTrickGrade()
{
    int points = getCurTrickPointsWithMult();
    int rank = Rider->Entry->Rank;
    GIVE_GRADE(0, 50000, 48000, 46000, 44000, 42000, 40000, 38000, 36000, 34000, 32000)
    GIVE_GRADE(1, 40000, 38000, 36000, 34000, 32000, 30000, 28000, 26000, 24000, 22000)
    // Rank 2 takes more than rank 1 here, as in the original game.
    GIVE_GRADE(2, 30000, 28000, 36000, 24000, 22000, 20000, 18000, 16000, 14000, 12000)
    GIVE_GRADE(3, 20000, 18000, 16000, 14000, 12000, 10000, 8000, 6000, 4000, 2000)
    GIVE_GRADE(4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
    return 5;
}

void cRiderMetrix::reset()
{
    MEM_fill(&Totals, 0, sizeof(Totals));
    Totals.BestTrickPoints = -1;
    tRiderScoreEvent* event = Events;
    for (int i = 0; i < kNumHUDfx; i++, event++) {
        event->Type = kHFX_None;
    }
    MEM_fill(RecentTricks, 0, sizeof(RecentTricks));
    ScoreIsZero = 0;
    NextRecentTrick = 0;
    CurGrabPowerPerTick = CurTrickPointMult = 1.0f;
}

float cRiderMetrix::evReset()
{
    int points = getCurTrickPointsWithMult();
    if (points > 0) {
        addHUDfx(kHFX_LosePoints, points, 0, 1.5f);
    }
    resetCurTrick();
    Totals.NumCombos = 0;
    Totals.NumResets++;
    return -0.11997082f;
}

float cRiderMetrix::evAddPoints(int points)
{
    Totals.AwardPoints += points;
    addHUDfx(kHFX_AwardPoints, points, 0, 2.5f);
    if (points == 500) {
        Totals.Awards500++;
    }
    if (points == 2000) {
        Totals.Awards2000++;
    }
    if (points == 5000) {
        Totals.Awards5000++;
    }
    return 0.04001183f;
}

void cRiderMetrix::addTimeBonus(float seconds)
{
    addHUDfx(kHFX_TimeBonus, EA::Math::floatToInt(seconds), 0, 2.5f);
    if (EA::Math::floatToInt(seconds) == 1) {
        Totals.TimeBonuses1++;
    }
    if (EA::Math::floatToInt(seconds) == 5) {
        Totals.TimeBonuses5++;
    }
    if (EA::Math::floatToInt(seconds) == 10) {
        Totals.TimeBonuses10++;
    }
}

void cRiderMetrix::evCheckpoint(int isShowoff, float timeOrLead)
{
    if (isShowoff) {
        addHUDfx(kHFX_CheckpointTime, EA::Math::floatToInt(timeOrLead), 0, 2.5f);
    } else {
        addHUDfx(kHFX_CheckpointLead, EA::Math::floatToInt(-timeOrLead), 0, 5.0f);
    }
}

void cRiderMetrix::showLapsLeft(int laps)
{
    if (laps >= 2) {
        addHUDfx(kHFX_LapsLeft, laps, 0, 2.5f);
    }
}

void cRiderMetrix::func_00155CC8()
{
}

void cRiderMetrix::evCollectMultiplier(float multiplier)
{
    if (EA::Math::floatToInt(multiplier) == 2) {
        Totals.Multipliers2++;
    }
    if (EA::Math::floatToInt(multiplier) == 3) {
        Totals.Multipliers3++;
    }
    if (EA::Math::floatToInt(multiplier) == 5) {
        Totals.Multipliers5++;
    }
    if (multiplier > CurTrickPointMult) {
        addHUDfx(kHFX_TrickMultiplier, EA::Math::floatToInt(multiplier), 0, -1.0f);
        CurTrickPointMult = multiplier;
    }
}

void cRiderMetrix::evFrag()
{
    Totals.NumFrags++;
    addHUDfx(kHFX_Frag, 0, 0, 2.1f);
}

void cRiderMetrix::addSpeed(float speed)
{
    Totals.SumSpeedKmh += speed * 0.036000002f; // from centimetres a second
    Totals.SumTick += 1.0f;
}

void cRiderMetrix::evSpin(int angle)
{
    CurTrickSpinAng = angle;
    int rounded = roundToHalfTurn(angle < 0 ? -angle : angle);
    if (rounded > CurTrickBestSpin) {
        CurTrickBestSpin = rounded;
        CurTrickPower += 0.06995432f;
    }
}

void cRiderMetrix::evFlip(int angle)
{
    CurTrickFlipAng = angle;
    int rounded = roundToHalfTurn(angle < 0 ? -angle : angle);
    if (rounded > CurTrickBestFlip && rounded % 360 == 0) {
        CurTrickBestFlip = rounded;
        CurTrickPower += 0.24998979f;
    }
}

// Descriptive name: sets the power a grab earns for each tick it is held, by its animation.
static inline void setPowerOfAnim(cRiderMetrix& metrix, int anim)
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
        metrix.CurGrabPowerPerTick = 2.0f;
        break;
    case kAID_T_CROSS:
    case kAID_T_EXPERIMENT:
    case kAID_TW_FLYINGSQUIRREL:
    case kAID_TW_STIFFY:
        metrix.CurGrabPowerPerTick = 2.5f;
        break;
    case kAID_T_FLYINGSQUIRREL:
    case kAID_T_STIFFY:
        metrix.CurGrabPowerPerTick = 1.25f;
        break;
    case kAID_T_INDY:
    case kAID_T_METHOD:
    case kAID_T_MUTE:
    case kAID_T_STALEFISH:
        metrix.CurGrabPowerPerTick = 1.0f;
        break;
    case kAID_T_JAPAN:
    case kAID_T_LEIN:
    case kAID_T_NUCLEAR:
    case kAID_T_ROASTBEEF:
    case kAID_T_SEATBELTAIR:
        metrix.CurGrabPowerPerTick = 1.5f;
        break;
    case kAID_T_NOSEGRAB:
    case kAID_T_TAILGRAB:
        metrix.CurGrabPowerPerTick = 1.75f;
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
        metrix.CurGrabPowerPerTick = 4.0f;
        break;
    case kAID_TW_CROSS:
    case kAID_TW_EXPERIMENT:
        metrix.CurGrabPowerPerTick = 5.0f;
        break;
    case kAID_TW_JAPAN:
    case kAID_TW_LEIN:
    case kAID_TW_NUCLEAR:
    case kAID_TW_ROASTBEEF:
    case kAID_TW_SEATBELTAIR:
        metrix.CurGrabPowerPerTick = 3.0f;
        break;
    case kAID_TW_NOSEGRAB:
    case kAID_TW_TAILGRAB:
        metrix.CurGrabPowerPerTick = 3.5f;
        break;
    case kAID_frUT_MTINDY:
    case kAID_frUT_MTMETHOD:
    case kAID_frUT_MTMUTE:
    case kAID_frUT_MTSTALEFISH:
    case kAID_frUT_SKINDY:
    case kAID_frUT_SKMETHOD:
    case kAID_frUT_SKMUTE:
    case kAID_frUT_SKSTALEFISH:
    case kAID_frUT_OTINDY:
    case kAID_frUT_OTMETHOD:
    case kAID_frUT_OTMUTE:
    case kAID_frUT_OTSTALEFISH:
    case kAID_bxUT_MTINDY:
    case kAID_bxUT_MTMETHOD:
    case kAID_bxUT_MTMUTE:
    case kAID_bxUT_MTSTALEFISH:
    case kAID_bxUT_SKINDY:
    case kAID_bxUT_SKMETHOD:
    case kAID_bxUT_SKMUTE:
    case kAID_bxUT_SKSTALEFISH:
    case kAID_bxUT_OTINDY:
    case kAID_bxUT_OTMETHOD:
    case kAID_bxUT_OTMUTE:
    case kAID_bxUT_OTSTALEFISH:
    case kAID_exUT_MTINDY:
    case kAID_exUT_MTMETHOD:
    case kAID_exUT_MTMUTE:
    case kAID_exUT_MTSTALEFISH:
    case kAID_exUT_SKINDY:
    case kAID_exUT_SKMETHOD:
    case kAID_exUT_SKMUTE:
    case kAID_exUT_SKSTALEFISH:
    case kAID_exUT_OTINDY:
    case kAID_exUT_OTMETHOD:
    case kAID_exUT_OTMUTE:
    case kAID_exUT_OTSTALEFISH:
        metrix.CurGrabPowerPerTick = 18.0f;
        break;
    case kAID_frUT_SIGEDD:
    case kAID_frUT_SIGKAO:
    case kAID_bxUT_SIGLUT:
    case kAID_frUT_SIGMAC:
    case kAID_bxUT_SIGMOB:
    case kAID_bxUT_SIGZOE:
    case kAID_frUT_SIGJP:
    case kAID_bxUT_SIGELI:
    case kAID_bxUT_SIGPSY:
    case kAID_frUT_SIGSEE:
    case kAID_exUT_SIGBRO:
    case kAID_exUT_SIGMAR:
        metrix.CurGrabPowerPerTick = 20.0f;
        break;
    }
}

// A grab that follows another in the same trick scores more.
void cRiderMetrix::evGrabHold(int anim)
{
    int count;
    for (count = 0; count < kMaxGrabs; count++) {
        if (CurTrickGrabList[count] == kGrab_None) {
            break;
        }
    }
    CurGrabHoldTicks = 0;
    CurTrickPower += (count + 1) * 0.04249751f;
    setPowerOfAnim(*this, anim);
}

void cRiderMetrix::setGrabPower(int anim)
{
    setPowerOfAnim(*this, anim);
}

// Descriptive names: which grab or uber trick an animation shows.
#define GRAB(anim, name) \
    case anim:           \
        grab = name;     \
        break;
#define UBER_TRICK(anim, name) \
    case anim:                 \
        grab = name;           \
        isUber = true;         \
        break;

void cRiderMetrix::evReleaseGrab(int anim, float seconds)
{
    if (CurGrabHoldTicks >= 0) {
        bool isUber = false;
        int grab = kGrab_None;
        switch (anim) {
        GRAB(kAID_T_CANADIAN, kGrab_CanadianBacon)
        GRAB(kAID_T_CHICKENSALAD, kGrab_ChickenSalad)
        GRAB(kAID_T_CRAIL, kGrab_Crail)
        GRAB(kAID_T_CROSS, kGrab_Cross)
        GRAB(kAID_T_EXPERIMENT, kGrab_Experimental)
        GRAB(kAID_T_FLYINGSQUIRREL, kGrab_FlyingSquirrel)
        GRAB(kAID_T_IGUANA, kGrab_Iguana)
        GRAB(kAID_T_INDY, kGrab_Indy)
        GRAB(kAID_T_JAPAN, kGrab_Japan)
        GRAB(kAID_T_LEIN, kGrab_Lein)
        GRAB(kAID_T_MELANCHOLY, kGrab_Melancholy)
        GRAB(kAID_T_METHOD, kGrab_Method)
        GRAB(kAID_T_MUTE, kGrab_Mute)
        GRAB(kAID_T_NOSEGRAB, kGrab_Nosegrab)
        GRAB(kAID_T_NUCLEAR, kGrab_Nuclear)
        GRAB(kAID_T_ROASTBEEF, kGrab_RoastBeef)
        GRAB(kAID_T_ROCKET, kGrab_Rocket)
        GRAB(kAID_T_SEATBELTAIR, kGrab_Seatbelt)
        GRAB(kAID_T_SKUNK, kGrab_Skunk)
        GRAB(kAID_T_SLOBAIR, kGrab_Slob)
        GRAB(kAID_T_SPAGHETTI, kGrab_Spaghetti)
        GRAB(kAID_T_STIFFY, kGrab_Stiffy)
        GRAB(kAID_T_STALEFISH, kGrab_Stalefish)
        GRAB(kAID_T_STALEMASKY, kGrab_Stalemaskey)
        GRAB(kAID_T_SWISSCHEESE, kGrab_SwissCheese)
        GRAB(kAID_T_TAILGRAB, kGrab_Tailgrab)
        GRAB(kAID_TW_CANADIAN, kGrab_CanadianBackBacon)
        GRAB(kAID_TW_CHICKENSALAD, kGrab_RubberChickenSalad)
        GRAB(kAID_TW_CRAIL, kGrab_HolyCrail)
        GRAB(kAID_TW_CROSS, kGrab_CrossTheRoad)
        GRAB(kAID_TW_EXPERIMENT, kGrab_UnethicalExperimental)
        GRAB(kAID_TW_FLYINGSQUIRREL, kGrab_SkinnedFlyingSquirrel)
        GRAB(kAID_TW_IGUANA, kGrab_IguanaKabob)
        GRAB(kAID_TW_INDY, kGrab_SinfulIndy)
        GRAB(kAID_TW_JAPAN, kGrab_MadeInJapan)
        GRAB(kAID_TW_LEIN, kGrab_MeanLein)
        GRAB(kAID_TW_MELANCHOLY, kGrab_GleefulMelancholy)
        GRAB(kAID_TW_METHOD, kGrab_MethodMadness)
        GRAB(kAID_TW_MUTE, kGrab_Mutation)
        GRAB(kAID_TW_NOSEGRAB, kGrab_Nosebleed)
        GRAB(kAID_TW_NUCLEAR, kGrab_NuclearReactor)
        GRAB(kAID_TW_ROASTBEEF, kGrab_RoastBeefJerky)
        GRAB(kAID_TW_ROCKET, kGrab_RocketBooster)
        GRAB(kAID_TW_SEATBELTAIR, kGrab_BuckledSeatbelt)
        GRAB(kAID_TW_SKUNK, kGrab_FunkySkunk)
        GRAB(kAID_TW_SLOBAIR, kGrab_TotalSlob)
        GRAB(kAID_TW_SPAGHETTI, kGrab_MeatballedSpaghetti)
        GRAB(kAID_TW_STIFFY, kGrab_IffyStiffy)
        GRAB(kAID_TW_STALEFISH, kGrab_FiletOStalefish)
        GRAB(kAID_TW_STALEMASKY, kGrab_FreshStalemaskey)
        GRAB(kAID_TW_SWISSCHEESE, kGrab_RipeSwissCheese)
        GRAB(kAID_TW_TAILGRAB, kGrab_TailWag)
        UBER_TRICK(kAID_frUT_MTINDY, kGrab_CanCan)
        UBER_TRICK(kAID_frUT_MTMETHOD, kGrab_HeelClicker)
        UBER_TRICK(kAID_frUT_MTMUTE, kGrab_CliffHanger)
        UBER_TRICK(kAID_frUT_MTSTALEFISH, kGrab_SuperMan)
        UBER_TRICK(kAID_frUT_SKINDY, kGrab_SadSack)
        UBER_TRICK(kAID_frUT_SKMETHOD, kGrab_HandInHand)
        UBER_TRICK(kAID_frUT_SKMUTE, kGrab_PaddleWheel)
        UBER_TRICK(kAID_frUT_SKSTALEFISH, kGrab_Scooter)
        UBER_TRICK(kAID_frUT_OTINDY, kGrab_GutBuster)
        UBER_TRICK(kAID_frUT_OTMETHOD, kGrab_Magician)
        UBER_TRICK(kAID_frUT_OTMUTE, kGrab_ProperPropeller)
        UBER_TRICK(kAID_frUT_OTSTALEFISH, kGrab_BodyBoard)
        UBER_TRICK(kAID_bxUT_MTINDY, kGrab_NacNac)
        UBER_TRICK(kAID_bxUT_MTMETHOD, kGrab_Indian)
        UBER_TRICK(kAID_bxUT_MTMUTE, kGrab_BarHop)
        UBER_TRICK(kAID_bxUT_MTSTALEFISH, kGrab_Nothing)
        UBER_TRICK(kAID_bxUT_SKINDY, kGrab_Blender)
        UBER_TRICK(kAID_bxUT_SKMETHOD, kGrab_Judo)
        UBER_TRICK(kAID_bxUT_SKMUTE, kGrab_Footloose)
        UBER_TRICK(kAID_bxUT_SKSTALEFISH, kGrab_Benihana)
        UBER_TRICK(kAID_bxUT_OTINDY, kGrab_TheRake)
        UBER_TRICK(kAID_bxUT_OTMETHOD, kGrab_FrogHop)
        UBER_TRICK(kAID_bxUT_OTMUTE, kGrab_Torpedo)
        UBER_TRICK(kAID_bxUT_OTSTALEFISH, kGrab_NearMiss)
        UBER_TRICK(kAID_exUT_MTINDY, kGrab_Cordova)
        UBER_TRICK(kAID_exUT_MTMETHOD, kGrab_HartAttack)
        UBER_TRICK(kAID_exUT_MTMUTE, kGrab_Mulisha)
        UBER_TRICK(kAID_exUT_MTSTALEFISH, kGrab_LazyBoy)
        UBER_TRICK(kAID_exUT_SKINDY, kGrab_Madonna)
        UBER_TRICK(kAID_exUT_SKMETHOD, kGrab_Airwalk)
        UBER_TRICK(kAID_exUT_SKMUTE, kGrab_IronCross)
        UBER_TRICK(kAID_exUT_SKSTALEFISH, kGrab_Dervish)
        UBER_TRICK(kAID_exUT_OTINDY, kGrab_TripleH)
        UBER_TRICK(kAID_exUT_OTMETHOD, kGrab_FloorBoard)
        UBER_TRICK(kAID_exUT_OTMUTE, kGrab_CoffinRoll)
        UBER_TRICK(kAID_exUT_OTSTALEFISH, kGrab_StuntMan)
        UBER_TRICK(kAID_frUT_SIGEDD, kGrab_Worm)
        UBER_TRICK(kAID_frUT_SIGKAO, kGrab_PirouetteGrind)
        UBER_TRICK(kAID_bxUT_SIGLUT, kGrab_BroncoBuster)
        UBER_TRICK(kAID_frUT_SIGMAC, kGrab_WalkingTheDog)
        UBER_TRICK(kAID_bxUT_SIGMOB, kGrab_SuperManBarspin)
        UBER_TRICK(kAID_bxUT_SIGZOE, kGrab_PommelMe)
        UBER_TRICK(kAID_frUT_SIGJP, kGrab_HeadSpin2Poseur)
        UBER_TRICK(kAID_bxUT_SIGELI, kGrab_LaLaLaLockStep)
        UBER_TRICK(kAID_bxUT_SIGPSY, kGrab_Guillotine)
        UBER_TRICK(kAID_frUT_SIGSEE, kGrab_SoulGrind)
        UBER_TRICK(kAID_exUT_SIGBRO, kGrab_Hang10Backflip)
        UBER_TRICK(kAID_exUT_SIGMAR, kGrab_AerialSpock540)
        }
        addGrab(grab);
        if (isUber) {
            CurTrickNumUbers++;
        } else {
            CurTrickNumGrabs++;
        }
        float time = CurGrabHoldTicks * (1.0f / 60.0f);
        CurTrickTotalGrabHoldSec += time;
        CurTrickMaxGrabHoldSec = time < CurTrickMaxGrabHoldSec ? CurTrickMaxGrabHoldSec : time;
        CurTrickPower += seconds * 0.04500384f * CurGrabPowerPerTick;
        CurGrabHoldTicks = -1;
    }
}

// Ends the trick that is being made, without its points, and starts another one in the air.
float cRiderMetrix::evLateSpin(int isFakie)
{
    tTrickNameDef trick;
    if (buildTrickName(&trick, 0, isFakie, 0)) {
        addTrick(&trick, addToHistory(&trick) > 0);
    }
    CurTrickSpinAng = 0;
    CurTrickFlipAng = 0;
    CurTrickBestSpin = 0;
    CurTrickBestFlip = 0;
    Unknown40 = 0;
    InitTrickRailslideMode = 0;
    CurGrabHoldTicks = -1;
    CurTrickRailTicks = -1;
    MEM_fill(CurTrickGrabList, 0, sizeof(CurTrickGrabList));
    evTakeoff(isFakie, 0, 0, 1);
    return 0.0f;
}

// A takeoff from a rail ends the trick on the rail first.
float cRiderMetrix::evTakeoff(int isFakie, int railslideMode, int isPipe, int isLateSpin)
{
    if (isCommentedOn()) {
        gpBXAudio->TrickSpeechAccepted = 1;
        gpBXAudio->NumTrickNamesSaid = 0;
    }
    float score = 0.0f;
    // The rail was a trick of its own: name it, score it, and start the next one.
    if (InitTrickRailslideMode) {
        CurTrickSpinAng = roundToHalfTurn(CurTrickSpinAng);
        int halfTurns = CurTrickSpinAng / 180;
        int spins = halfTurns < 0 ? -halfTurns : halfTurns;
        float time = CurTrickRailTicks * (1.0f / 60.0f);
        Totals.NumRails++;
        Totals.RailTime += time;
        if (time > Totals.BiggestRailTime) {
            Totals.BiggestRailTime = time;
        }
        if (time > 1.0f) {
            Totals.NumCombos++;
        }
        tTrickNameDef trick;
        MEM_fill(&trick, 0, sizeof(trick));
        trick.rail = railslideMode; // eTrickNameRail has the numbers of eRailslideMode, but calls FS what that calls BS
        trick.railSpin = spins;
        addTrick(&trick, 0);
        checkTrickGoals(&trick);
        score = getCurTrickPower();
        int points = getCurTrickPointsWithMult();
        if (points > 0) {
            addHUDfx(kHFX_EarnPoints, points, getCurTrickPoints(), 2.5f);
            Totals.TotalPoints += points;
            if (points > Totals.BestTrickPoints) {
                Totals.BestTrickPoints = points;
                Totals.BestTrick = trick;
            }
        }
        resetCurTrick();
        if (isFakie) {
            CurTrickPointMult = 1.3f;
        } else {
            CurTrickPointMult = 1.0f;
        }
    }
    if (CurTrickAirTicks < 0) {
        CurTrickAirTicks = 0;
    }
    InitTrickIsFakie = isFakie;
    InitTrickIsPipe = isPipe;
    InitTrickRailslideMode = railslideMode;
    InitTrickIsLateSpin = isLateSpin;
    LateSpinHasPoints = isLateSpin && getCurTrickPointsWithMult() > 0;
    return score;
}

void cRiderMetrix::func_00156898()
{
    if (!Unknown40) {
        Unknown40 = 1;
    }
}

int cRiderMetrix::getComboPoints(int count)
{
    switch (count) {
    case 0:
    case 1:
        return 0;
    case 2:
        return 4000;
    case 3:
        return 8000;
    case 4:
        return 12000;
    default:
        return 16000;
    }
}

int cRiderMetrix::getComboCount(int points)
{
    switch (points) {
    case 4000:
        return 2;
    case 8000:
        return 3;
    case 12000:
        return 4;
    case 16000:
        return 5;
    default:
        return 0;
    }
}

int cRiderMetrix::getAirTimeBonus(float seconds)
{
    int points = 0;
    if (seconds >= 4.0f) {
        points = static_cast<int>(seconds - 4.0f + 1.0f) * 1000;
    }
    return points;
}

// Ends a trick: names it, scores it and clears the state for the next one.
float cRiderMetrix::evLand(int railslideMode, int isFakie, int isPipe)
{
    tTrickNameDef trick;
    int repeats = 0;
    int named = buildTrickName(&trick, railslideMode, isFakie, isPipe);
    if (named) {
        Totals.NumCombos++;
        if (InitTrickRailslideMode) {
            CurTrickPower += 0.19997726f;
        }
        if (railslideMode) {
            CurTrickPower += 0.18001097f;
        }
        if (!InitTrickIsLateSpin) {
            repeats = addToHistory(&trick);
        }
        addTrick(&trick, repeats > 0);
        checkTrickGoals(&trick);
        if (trick.land == kLand_ToRail || trick.takeoff == kTakeoff_RailTo ||
            trick.takeoff == kTakeoff_RailToSwitch || trick.toLate == 1 || LateSpinHasPoints) {
            func_00155CC8();
        }
    } else {
        repeats = 0;
        if (LateSpinHasPoints) {
            func_00155CC8();
        }
    }
    // Behind the finish line nothing counts any more.
    if (Rider->FinishTime >= 0) {
        resetCurTrick();
        CurTrickPointMult = 1.0f;
        return 0.0f;
    }
    // The power and the points go down with every repeat among the last tricks. The points for a combo and for a long time in
    // the air come on top.
    int divisor = repeats + 1;
    float score = getCurTrickPower() / divisor;
    Totals.SpinDegs += CurTrickSpinAng < 0 ? -CurTrickSpinAng : CurTrickSpinAng;
    Totals.FlipDegs += CurTrickFlipAng < 0 ? -CurTrickFlipAng : CurTrickFlipAng;
    Totals.GrabTime += CurTrickTotalGrabHoldSec;
    Totals.NumGrabs += CurTrickNumGrabs;
    Totals.NumUberTricks += CurTrickNumUbers;
    Totals.BiggestGrabTime =
        CurTrickMaxGrabHoldSec < Totals.BiggestGrabTime ? Totals.BiggestGrabTime : CurTrickMaxGrabHoldSec;
    int points = getCurTrickPointsWithMult() / divisor;
    if (trick.land != kLand_ToRail) {
        if (Totals.NumCombos >= 2) {
            points += getComboPoints(Totals.NumCombos);
            addHUDfx(kHFX_EarnComboPoints, getComboPoints(Totals.NumCombos), 0, 2.2f);
        }
        Totals.NumCombos = 0;
    }
    float time = CurTrickAirTicks * (1.0f / 60.0f);
    if (time > 0.0f) {
        Totals.AirTime += time;
        if (time > Totals.BiggestAirTime) {
            Totals.BiggestAirTime = time;
        }
        int bonus = getAirTimeBonus(time);
        if (bonus > 0) {
            addHUDfx(kHFX_EarnAirTimePoints, bonus, 0, 2.2f);
            points += bonus;
        }
    }
    if (points > 0) {
        if (repeats > 0) {
            addHUDfx(kHFX_EarnRepeatPoints, points, getCurTrickPoints(), 2.5f);
        } else {
            addHUDfx(kHFX_EarnPoints, points, getCurTrickPoints(), 2.5f);
        }
        Totals.TotalPoints += points;
        int level = getScoreColour(points, 0);
        if (level >= 0) {
            Totals.TricksAtLevel[level]++;
        }
        Totals.NumTricksLanded++;
    }
    if (named && points > Totals.BestTrickPoints) {
        Totals.BestTrickPoints = points;
        Totals.BestTrick = trick;
    }
    // On a rail the next trick has begun already, and its time goes on.
    if (railslideMode) {
        int ticks = CurTrickRailTicks;
        resetCurTrick();
        CurTrickRailTicks = ticks + 1;
    } else {
        resetCurTrick();
    }
    InitTrickRailslideMode = railslideMode;
    CurTrickPointMult = 1.0f;
    return score;
}

float cRiderMetrix::evWipeout(int isDeath)
{
    Totals.NumCombos = 0;
    if (isDeath) {
        Totals.NumDeaths++;
        addHUDfx(kHFX_Death, 0, 0, 1.5f);
    } else {
        Totals.NumWipeouts++;
    }
    int points = getCurTrickPointsWithMult();
    if (points > 0) {
        addHUDfx(kHFX_LosePoints, points, 0, 1.5f);
    }
    resetCurTrick();
    return -0.09999456f;
}

// One frame: advances the counters, scores the time in the air or on a rail and ends the events that are over.
void cRiderMetrix::update()
{
    if (!tickFrame60()) { // PORT: it counts 60ths of a second (ps2/tick.h)
        if (ScoreIsZero) {
            Totals.TotalPoints = 0;
        }
        return;
    }
    if (CurTrickAirTicks >= 0) {
        CurTrickAirTicks++;
    }
    if (CurGrabHoldTicks >= 0) {
        CurGrabHoldTicks++;
        CurTrickPower += CurGrabPowerPerTick * 0.00075006403f;
    }
    if (CurTrickRailTicks >= 0) {
        CurTrickRailTicks++;
        float speed = ~Rider->Velocity;
        float scale = 1.0f;
        // Slower than 800 they earn less, below 50 nothing.
        if (speed < 800.0f) {
            if (speed < 50.0f) {
                speed = 0.0f;
            }
            scale = speed / (3200.0f - speed * 3.0f);
        }
        CurTrickPower += scale * 0.0025006225f;
    }
    if (Unknown40 > 0) {
        Unknown40++;
    }
    for (int i = 0; i < kNumHUDfx; i++) {
        tRiderScoreEvent* event = &Events[i];
        if (event->Type != kHFX_None && event->Duration > 0.0f) {
            event->Time += 1.0f / 60.0f;
            if (event->Time >= event->Duration) {
                event->Type = kHFX_None;
            }
        }
    }
    if (ScoreIsZero) {
        Totals.TotalPoints = 0;
    }
}

void cRiderMetrix::resetCurTrick()
{
    CurTrickSpinAng = 0;
    CurTrickFlipAng = 0;
    CurTrickBestSpin = 0;
    CurTrickBestFlip = 0;
    CurTrickPower = 0.0f;
    Unknown40 = 0;
    InitTrickRailslideMode = 0;
    CurTrickTotalGrabHoldSec = 0.0f;
    CurTrickMaxGrabHoldSec = 0.0f;
    CurTrickNumGrabs = 0;
    CurTrickNumUbers = 0;
    CurGrabHoldTicks = -1;
    CurTrickRailTicks = -1;
    CurTrickAirTicks = -1;
    CurTrickPointMult = 1.0f;
    MEM_fill(CurTrickGrabList, 0, sizeof(CurTrickGrabList));
    removeHUDfx(kHFX_TrickMultiplier);
}

void cRiderMetrix::addTrick(const tTrickNameDef* trick, int isRepeat)
{
    LastTrick = *trick;
    gGenTrickName(LastTrickName, trick);
    if (isCommentedOn()) {
        if (isRepeat && gGameData.Roster.Mode != kGameModeLesson) {
            SayRepeatedTrick(gpBXAudio, Rider);
        } else {
            gpBXAudio->SayTrick(Rider, trick, getCurTrickPointsWithMult());
        }
    }
    if (isRepeat) {
        addHUDfx(kHFX_RepeatTrickName, 0, 0, 3.0002961f);
    } else {
        addHUDfx(kHFX_TrickName, 0, 0, 3.0002961f);
    }
}

int cRiderMetrix::roundToHalfTurn(int angle)
{
    int rest = angle % 180;
    if (rest < -90) {
        angle = angle - (rest + 180);
    } else if (rest > 90) {
        angle = angle + (180 - rest);
    } else {
        angle -= rest;
    }
    return angle;
}

void cRiderMetrix::addGrab(int grab)
{
    for (int i = 0; i < kMaxGrabs; i++) {
        if (CurTrickGrabList[i] == kGrab_None) {
            CurTrickGrabList[i] = grab;
            break;
        }
        if (CurTrickGrabList[i] == grab) {
            if (i == kMaxGrabs - 1 || CurTrickGrabList[i + 1] == kGrab_None) {
                CurTrickGrabList[i] = grab;
                break;
            }
        }
    }
}

int cRiderMetrix::addToHistory(const tTrickNameDef* trick)
{
    // A name is two words of bit fields, compared a word at a time: the grabs and spins, then the moves on the board.
    const unsigned int* words = ps2_ptr_cast<const unsigned int*>(trick);
    unsigned int grabs = words[0];
    unsigned int moves = words[1];
    int count = 0;
    for (int i = 0; i < kNumRecentTricks; i++) {
        const unsigned int* last = ps2_ptr_cast<const unsigned int*>(&RecentTricks[i]);
        unsigned int lastGrabs = last[0];
        unsigned int lastMoves = last[1];
        if (lastGrabs == grabs && lastMoves == moves && trick->lateGrab != kGrab_Combo && trick->special != kSpecial_Unnamed) {
            count++;
        }
    }
    RecentTricks[NextRecentTrick] = *trick;
    NextRecentTrick = (NextRecentTrick + 1) % kNumRecentTricks;
    return count;
}

void cRiderMetrix::removeHUDfx(int type)
{
    for (int i = 0; i < kNumHUDfx; i++) {
        tRiderScoreEvent* event = &Events[i];
        if (event->Type == type) {
            event->Type = kHFX_None;
        }
    }
}

// A new name or multiplier takes the place of the old one; the others take a free place.
void cRiderMetrix::addHUDfx(int type, int value, int basePoints, float duration)
{
    int index = -1;
    float best = 1.0f; // never lowered: of those still running, the last one goes
    if (type == kHFX_TrickName || type == kHFX_RepeatTrickName) {
        for (int i = 0; i < kNumHUDfx; i++) {
            if (Events[i].getType() == kHFX_TrickName || Events[i].getType() == kHFX_RepeatTrickName) {
                index = i;
                break;
            }
        }
    }
    if (type == kHFX_TrickMultiplier) {
        for (int i = 0; i < kNumHUDfx; i++) {
            if (Events[i].Type == kHFX_TrickMultiplier) {
                index = i;
                break;
            }
        }
    }
    if (index < 0) {
        for (int i = 0; i < kNumHUDfx; i++) {
            if (Events[i].Type == kHFX_None) {
                index = i;
                break;
            }
            if (Events[i].getProgress() < best) {
                index = i;
            }
        }
    }
    Events[index].set(type, value, basePoints, duration);
    SayScoreEvent(gpBXAudio, Rider, type, value);
}

int cRiderMetrix::buildTrickName(tTrickNameDef* trick, int railslideMode, int isFakie, int isPipe)
{
    const int kOffAxisSpins = 3; // the half turns that go with each flip of a rodeo or a misty
    MEM_fill(trick, 0, sizeof(*trick));
    // Seen from the rider: the other way round when they started backwards.
    if (InitTrickIsFakie) {
        CurTrickSpinAng = -CurTrickSpinAng;
    }
    if (InitTrickRailslideMode == kRSM_BS) {
        CurTrickFlipAng = -CurTrickFlipAng;
    }
    CurTrickSpinAng = roundToHalfTurn(CurTrickSpinAng);
    CurTrickFlipAng = roundToHalfTurn(CurTrickFlipAng);
    // How many flips and half turns, whichever way.
    int fullTurns = CurTrickFlipAng / 360;
    int flips = fullTurns < 0 ? -fullTurns : fullTurns;
    int halfTurns = CurTrickSpinAng / 180;
    int spins = halfTurns < 0 ? -halfTurns : halfTurns;
    int unnamed = 0;
    int offAxis = 0;
    int spinRow = spins;
    int flipColumn = flips;
    // How many of the flips have one and a half spins to go with them, as a rodeo and a misty do? Counts both down, and then
    // takes them back.
    while (flips > 0 && spins >= kOffAxisSpins) {
        flips--;
        spins -= kOffAxisSpins;
        offAxis++;
    }
    flips = flipColumn;
    spins = spinRow;
    // Their row and column in the tables. Too many of them lead out of the tables.
    if (CurTrickSpinAng > 0 || spins > kMaxNamedSpins) {
        spinRow = spins + kMaxNamedSpins;
    }
    if (CurTrickFlipAng < 0 || flipColumn > kMaxNamedFlips) {
        flipColumn += kMaxNamedFlips;
    }
    int grabs; // how many there were
    for (grabs = 0; grabs < kMaxGrabs; grabs++) {
        if (CurTrickGrabList[grabs] == kGrab_None) {
            break;
        }
    }
    if (InitTrickRailslideMode) {
        if (InitTrickIsFakie) {
            trick->takeoff = kTakeoff_RailToSwitch;
        } else {
            trick->takeoff = kTakeoff_RailTo;
        }
    } else if (InitTrickIsLateSpin) {
        trick->takeoff = kTakeoff_Late;
    } else if (InitTrickIsFakie) {
        trick->takeoff = kTakeoff_Switch;
    }
    // Some spins with flips have a name of their own, others in a pipe than elsewhere. More than ten spins or three flips have
    // none.
    if (spinRow < kNumSpinRows && flipColumn < kNumFlipColumns) {
        if (InitTrickIsPipe && isPipe) {
            trick->special = gWallSpecial[spinRow][flipColumn];
        } else {
            trick->special = gKickerSpecial[spinRow][flipColumn];
        }
    } else {
        unnamed = 1;
    }
    // The rest is put together: the side, the spin or the flip and what is left of the spin, the landing and the grabs.
    if (trick->special == kSpecial_None) {
        if (spins > 0) {
            if (CurTrickSpinAng > 0) {
                trick->orient = kOrient_BS;
            } else {
                trick->orient = kOrient_FS;
            }
        }
        if (flips == 0) {
            trick->spin = spins;
        }
        trick->reps = flips;
        if (flips > 0) {
            if (offAxis > 0 && offAxis == flips) {
                if (CurTrickFlipAng > 0) {
                    trick->flip = kFlip_Misty;
                } else {
                    trick->flip = kFlip_Rodeo;
                }
            } else {
                if (CurTrickFlipAng > 0) {
                    trick->flip = kFlip_Front;
                } else {
                    trick->flip = kFlip_Back;
                }
            }
        }
    }
    if (flips > 0 && spins != flips * kOffAxisSpins && spins <= kMaxNamedSpins) {
        trick->postSpin = spins;
    }
    if (railslideMode) {
        trick->land = kLand_ToRail;
    } else if (trick->special == kSpecial_None && (offAxis == 0 || trick->postSpin != 0)) {
        if (isFakie && !InitTrickIsFakie) {
            trick->land = kLand_ToFakie;
        } else if (spins == 0 && flips == 0 && grabs > 0) {
            trick->land = kLand_Air;
        }
    }
    if (grabs > 0) {
        trick->grab = CurTrickGrabList[0];
        if (grabs >= 2) {
            trick->toLate = 1;
            if (grabs == 2) {
                trick->lateGrab = CurTrickGrabList[1];
            } else {
                trick->lateGrab = kGrab_Combo;
            }
        }
    }
    if (unnamed) {
        MEM_fill(trick, 0, sizeof(*trick));
        trick->special = kSpecial_Unnamed;
    }
    return flips > 0 || spins > 0 || grabs > 0;
}

const char* cRiderMetrix::getTrickName()
{
    return LastTrickName;
}

void cRiderMetrix::checkTrickGoals(const tTrickNameDef* trick)
{
    cReplay* replay = cAppMan::TheAppMan->Game->Replay;
    if (replay && replay->isPlayback()) {
        return;
    }
    int slot = Rider->Entry->SlotId;
    if (slot < 0) {
        return;
    }
    bool isNew = false;
    tTrickBook* book = gGameData.getTrickBook(slot);
    if (cAppMan::TheAppMan->Game->LessonMan) {
        if (isSameTrick(trick,
                        &getTrickDef(book->Rider, cAppMan::TheAppMan->Game->LessonMan->Trick)->Name)) {
            cAppMan::TheAppMan->Game->LessonMan->markTrickDone();
        } else {
            cAppMan::TheAppMan->Game->LessonMan->onWrongTrick();
        }
        return;
    }
    // Only the tricks of the page the player has got to count.
    for (int i = 0; i < TRICKS_PER_RIDER; i++) {
        if (isSameTrick(trick, &getTrickDef(book->Rider, i)->Name)) {
            int bit = 1 << i;
            if (!(book->Done & bit) && !(book->Unknown04 & bit) && getPage(i) == book->countCompletePages()) {
                isNew = true;
                *gGameData.getNewTricks(Rider->Entry->SlotId) |= bit;
                book->Done |= bit;
            }
        }
    }
    if (isNew) {
        addHUDfx(kHFX_TrickGoal, 0, 0, 1.2f);
        gpBXAudio->PlayTrickGoalSound();
    }
}

// The rail, takeoff, land, orient and toLate don't count.
bool cRiderMetrix::isSameTrick(const tTrickNameDef* a, const tTrickNameDef* b)
{
    if (a->special == b->special && a->grab == b->grab && a->lateGrab == b->lateGrab && a->spin == b->spin
        && a->postSpin == b->postSpin && a->flip == b->flip && a->reps == b->reps) {
        return true;
    }
    return false;
}

int cRiderMetrix::isCommentedOn()
{
    return cAppMan::TheAppMan->Game->isFocusRider(Rider->AIIndex) && Rider->FinishTime < 0;
}

} // namespace ssx::online::tricky::ride
