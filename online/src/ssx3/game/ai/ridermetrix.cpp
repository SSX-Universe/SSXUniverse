// Copied from SSX 3 (the decomp's src/ai/ridermetrix.cpp).
#include "common.h"
#include "outside.h"
#include "ai/trickname.h"
#include <stdio.h>
#include "ai/ridermetrix.h"
#include "eamath.h"
#include "ai/rider.h"
#include "be/beintbagt.h"
#include "wscript/wscriptman.h"
#include "ai/riderhandler.h"

namespace ssx::online::ssx3::game {

// The trick name parts gGenTrickName joins, indexed by the fields of a tTrickNameDef. Their short strings
// (8 bytes or less) and gStrTrickNameTolate land in .sdata, the rest of the strings in .rodata.
const char* gStrTrickNameTakeoff[8] = {
    "", "Switch ", "Rail To ", "Rail To Switch ", "Late ", "Nose Press To ", "Tail Press To ", 0,
};
const char* gStrTrickNameOrient[4] = {
    "", "FS ", "BS ", 0,
};
const char* gStrTrickNameSpin[16] = {
    "", "180 ", "360 ", "540 ", "720 ", "900 ", "1080 ", "1260 ", "1440 ", "1620 ", "1800 ", "1980 ", "2160 ",
    "2340 ", "2520 ", 0,
};
const char* gStrTrickNameReps[6] = {
    "", "", "Double ", "Triple ", "Quad ", "5x ",
};
const char* gStrTrickNameFlip[6] = {
    "", "Front Flip ", "Back Flip ", "Rodeo ", "Misty ", 0,
};
const char* gStrTrickNameSpecial[56] = {
    "", "???", "Crippler ", "Egg Flip ", "Mc Twist ", "Haakon Flip ", "Wetcat ", "Full On ", "Breakdancer ",
    "Scratch Artist ", "Famous ", "DJ ", "Mindless ", "Banzai ", "Shiny ", "Torpedo ", "Twister ",
    "Nose Picker ", "Horrifying ", "Gross ", "Backwash ", "Ambulance Trip ", "Ligament ", "Cartilage ",
    "Hospitalized ", "Life Insurance ", "Tripped Out ", "Plain Brown Wrapper ", "Brown Bag ", "Lunch Box ",
    "Grab Bag ", "Crippled Squirrel ", "Montezuma ", "Homesick ", "Double Jointed ", "Spider ", "Chunks ",
    "Heimlich ", "Gargle ", "Sick ", "Shell Cracker ", "Deathwish ", "Iron Lung ", "Multiple Fracture ",
    "Roadkill ", "Cheesy McQueen ", "Disco Dancer ", "Bento Box ", "Side of Fries ", "Washer Drier ",
    "Tasty Mix ", "Funkadelic ", "Dizzy Dene ", "Big Toe ", "Flip A Nator ", 0,
};
const char* gStrTrickNamePostspin[16] = {
    "", "180 ", "360 ", "540 ", "720 ", "900 ", "1080 ", "1260 ", "1440 ", "1620 ", "1800 ", "1980 ", "2160 ",
    "2340 ", "2520 ", 0,
};
// "Air" is a named array, not a literal: ai/ai's D_00459D70 (with ControlStateNames) points at it too.
char D_004A0FD8[] = "Air";
const char* gStrTrickNameLand[6] = {
    "", D_004A0FD8, "To Fakie", "To Rail", "To Nose Press", "To Tail Press",
};
const char* gStrTrickNameRail[6] = {
    "", "50/50 Rail ", "Switch 50/50 Rail ", "FS Rail ", "BS Rail ", "Bonk ",
};
const char* gStrTrickNameRailspin[12] = {
    "", "180 ", "360 ", "540 ", "720 ", "900 ", "1080 ", "1260 ", "1440 ", "1620 ", "1800 ", 0,
};
const char* gStrTrickNameTolate[2] = { "", "To Late " };
const char* gStrTrickNameGrab[86] = {
    "", "Combo Grab ", "", "Indy ", "Method ", "Mute ", "Stalefish ", "Nosegrab ", "Tailgrab ", "Stiffy ",
    "Chicken Salad ", "Lein ", "Melancholy ", "Seatbelt ", "Shifty ", "Spaghetti ", "Stalemasky ",
    "Swiss Cheese ", "", "SINFUL Indy ", "Method MADNESS ", "MUTATION ", "FILET O'Stalefish ", "NOSEBLEED ",
    "Tail WAG ", "IFFY Stiffy ", "RUBBER Chicken Salad ", "MEAN Lein ", "GLEEFUL Melancholy ",
    "BUCKLED Seatbelt ", "NIFTY Shifty ", "MEATBALLED Spaghetti ", "FRESH Stalemasky ", "RIPE Swiss Cheese ",
    "", "Springer ", "Tricky Flicky ", "G-Money ", "Superman ", "Smithereen ", "Torpedo ", "Extended Play ",
    "Can Opener ", "Mattrickulater ", "Karolicker ", "Judo ", "dnL BOOST ", "Reach Around ", "Mahogany ",
    "jib O ", "Indian ", "Hand in Hand ", "Kort Martial ", "Clean Sweep ", "Counter Point ", "Bar Hop ",
    "SSXorcist ", "dnL FlipIt ", "Katana ", "Amazing Spenco ", "Jay Tear ", "Morgan Grinder ", "Slinger ",
    "Svelton ", "Lukeloo ", "Big Unit ", "Kickin A ", "Madonna ", "Vacation ", "Footloose ", "Trickitello ",
    "Acrobat ", "Superman Barspin ", "Capo ", "Banger ", "Pommel Me ", "Walking the Dog ", "Sugar Rush ",
    "LaLaLa Lock Step ", "Pirouette Grind ", "Guillotine ", "Dirt Nap ", "Old School Funk ", "Nibbler ",
    "Ball O Fun ", 0,
};
const char* gStrTrickNameUberGrind[6] = {
    "", "Handstand ", "Edge Grind ", "Butt Stand ", "Foot Surf ", 0,
};
const char* gStrTrickNameHandplant[4] = {
    "", "Handplant ", "Handspring ", 0,
};
const char* gStrTrickNamePress[16] = {
    "", "Nose Press ", "Tail Press ", "Nose Slide ", "Tail Slide ", "Nose Butter ", "Tail Butter ",
    "Nose Butter the Muffin ", "Tail Butter the Muffin ", "Nose Butter Pressident ",
    "Tail Butter Pressident ", "Nose Butter Buddha ", "Tail Butter Buddha ", "Butter ", "Like Butter ",
    "Sweet Butter ",
};
const char* gStrTrickNameMonster[26] = {
    "", "Da Housecat ", "Aphrodite ", "Thrice ", "Swollen Member ", "Yellowcard ", "Alpine Star ", "MxPx ",
    "Ultimate dnL BOOST ", "Black Eyed Pea ", "Deepsky ", "Basement Jaxx ", "Fischerspooner ",
    "Chemical Brother ", "X-Executioner ", "Ultimate dnL FlipIt ", "Juana's Addicion ", "Audio Bully ",
    "Finger 11 ", "N.E.R.D. Fly or Die ", "Overseer ", "Stoneage ", "Autopilot Off ", "The Automator ",
    "Placebo ", 0,
};

// The special trick for each spin and flip count, off a kicker and off a wall.
unsigned char gKickerSpecial[29][11] = {
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 7, 45, 0, 0, 0, 26, 50 },
    { 0, 0, 0, 0, 7, 45, 0, 0, 0, 26, 50 },
    { 0, 0, 0, 19, 7, 45, 0, 0, 38, 26, 50 },
    { 0, 0, 0, 19, 7, 45, 0, 0, 38, 26, 50 },
    { 0, 8, 10, 19, 17, 46, 27, 29, 38, 36, 49 },
    { 0, 8, 10, 19, 17, 46, 27, 29, 38, 36, 49 },
    { 0, 8, 10, 19, 17, 46, 27, 29, 38, 36, 49 },
    { 0, 8, 10, 20, 17, 46, 27, 29, 44, 36, 49 },
    { 0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48 },
    { 0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48 },
    { 0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48 },
    { 0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 22, 52, 0, 0, 0, 42, 53 },
    { 0, 0, 0, 0, 22, 52, 0, 0, 0, 42, 53 },
    { 0, 0, 0, 21, 22, 52, 0, 0, 40, 42, 53 },
    { 0, 0, 0, 21, 22, 52, 0, 0, 40, 42, 53 },
    { 0, 13, 14, 21, 23, 51, 32, 33, 40, 43, 54 },
    { 0, 13, 14, 21, 23, 51, 32, 33, 40, 43, 54 },
    { 0, 13, 14, 21, 23, 51, 32, 33, 40, 43, 54 },
    { 0, 13, 14, 16, 23, 51, 32, 33, 41, 43, 54 },
    { 0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39 },
    { 0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39 },
    { 0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39 },
    { 0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39 }
};

unsigned char gWallSpecial[29][11] = {
    { 0, 3, 0, 0, 0, 0, 3, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 7, 45, 0, 0, 0, 26, 50 },
    { 0, 0, 0, 0, 7, 45, 0, 0, 0, 26, 50 },
    { 0, 6, 0, 19, 7, 45, 0, 0, 38, 26, 50 },
    { 0, 0, 0, 19, 7, 45, 0, 0, 38, 26, 50 },
    { 0, 8, 10, 19, 17, 46, 27, 29, 38, 36, 49 },
    { 0, 8, 10, 19, 17, 46, 27, 29, 38, 36, 49 },
    { 0, 8, 10, 19, 17, 46, 27, 29, 38, 36, 49 },
    { 0, 8, 10, 20, 17, 46, 27, 29, 44, 36, 49 },
    { 0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48 },
    { 0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48 },
    { 0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48 },
    { 0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48 },
    { 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 4, 0, 0, 22, 52, 0, 0, 0, 42, 53 },
    { 0, 0, 0, 0, 22, 52, 0, 0, 0, 42, 53 },
    { 0, 0, 0, 21, 22, 52, 0, 0, 40, 42, 53 },
    { 0, 0, 0, 21, 22, 52, 0, 0, 40, 42, 53 },
    { 0, 13, 14, 21, 23, 51, 32, 33, 40, 43, 54 },
    { 0, 13, 14, 21, 23, 51, 32, 33, 40, 43, 54 },
    { 0, 13, 14, 21, 23, 51, 32, 33, 40, 43, 54 },
    { 0, 13, 14, 16, 23, 51, 32, 33, 41, 43, 54 },
    { 0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39 },
    { 0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39 },
    { 0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39 },
    { 0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39 }
};

// The monster tricks: id, points, and the parts a trick needs to count as one (see docs/unnamed_symbols.md).
tMonsterTrick gMonsterComboTable[24] = {
    { 1, 10000, 1, 3, 0, 0, 0, 37, 0 },
    { 2, 10000, 0, 0, 3, 2, 0, 38, 0 },
    { 3, 10000, 1, 0, 1, 3, 4, 39, 0 },
    { 4, 10000, 2, 4, 0, 0, 0, 40, 0 },
    { 5, 10000, 2, 5, 0, 0, 0, 43, 0 },
    { 6, 20000, 1, 0, 2, 2, 3, 44, 0 },
    { 7, 10000, 0, 0, 1, 2, 0, 7, 45 },
    { 8, 20000, 1, 0, 1, 3, 4, 46, 0 },
    { 9, 10000, 2, 5, 0, 0, 0, 49, 0 },
    { 10, 10000, 1, 5, 0, 0, 0, 50, 4 },
    { 11, 20000, 2, 0, 1, 4, 5, 51, 0 },
    { 12, 20000, 2, 0, 1, 2, 2, 52, 6 },
    { 13, 20000, 0, 0, 2, 2, 0, 55, 5 },
    { 14, 30000, 1, 0, 3, 2, 1, 56, 0 },
    { 15, 20000, 1, 0, 2, 1, 2, 57, 3 },
    { 16, 20000, 2, 4, 0, 0, 0, 3, 58 },
    { 17, 10000, 1, 6, 0, 0, 0, 61, 0 },
    { 18, 20000, 2, 0, 1, 2, 2, 62, 0 },
    { 19, 30000, 1, 0, 1, 4, 4, 63, 7 },
    { 20, 30000, 0, 0, 3, 2, 0, 7, 64 },
    { 21, 20000, 2, 0, 2, 2, 1, 67, 0 },
    { 22, 20000, 0, 0, 2, 2, 0, 68, 30 },
    { 23, 20000, 2, 2, 0, 0, 0, 30, 69 },
    { 24, 20000, 2, 3, 0, 0, 0, 3, 70 },
};

// This unit's .sdata string literals (global char arrays in retail; decompiled code refers to some by their D_
// names, so they stay defined).
char D_004A1070[] = "%d";
char D_004A1078[] = "cHUDFX";

const char* getGrabTrickName(int grab)
{
    return gStrTrickNameGrab[grab];
}

// Appends a string to the name being built (the terminator is written once, at the end).
#define APPEND_TRICK_NAME(str)                                                                                        \
    s = (str);                                                                                                        \
    while (*s != 0) {                                                                                                 \
        *d++ = *s++;                                                                                                  \
    }

// Builds a trick's display name from the string of each of its parts. The buffer size isn't checked.
void gGenTrickName(char* destBuf, const tTrickNameDef* name, int bufSize)
{
    char* d = destBuf;
    const char* s;
    APPEND_TRICK_NAME(gStrTrickNameRail[name->rail]);
    APPEND_TRICK_NAME(gStrTrickNameRailspin[name->railSpin]);
    APPEND_TRICK_NAME(gStrTrickNameTakeoff[name->takeoff]);
    APPEND_TRICK_NAME(gStrTrickNameOrient[name->orient]);
    APPEND_TRICK_NAME(gStrTrickNameSpin[name->spin]);
    APPEND_TRICK_NAME(gStrTrickNameReps[name->reps]);
    APPEND_TRICK_NAME(gStrTrickNameFlip[name->flip]);
    APPEND_TRICK_NAME(gStrTrickNameSpecial[name->special]);
    APPEND_TRICK_NAME(gStrTrickNamePostspin[name->postSpin]);
    APPEND_TRICK_NAME(gStrTrickNameGrab[name->grab]);
    APPEND_TRICK_NAME(gStrTrickNameTolate[name->toLate]);
    APPEND_TRICK_NAME(gStrTrickNameGrab[name->lateGrab]);
    APPEND_TRICK_NAME(gStrTrickNameUberGrind[name->uberGrind]);
    APPEND_TRICK_NAME(gStrTrickNameHandplant[name->handplant]);
    APPEND_TRICK_NAME(gStrTrickNamePress[name->press]);
    APPEND_TRICK_NAME(gStrTrickNameLand[name->land]);
    APPEND_TRICK_NAME(gStrTrickNameMonster[name->monster]);
    *d = 0;
}
#undef APPEND_TRICK_NAME

void gGenMonsterTrickReqName(char* name, int id, int size)
{
    for (int i = 0; i < 24; i++) {
        if (gMonsterComboTable[i].monster == id) {
            tTrickNameDef trick;
            MEM_fill(&trick, 0, sizeof(trick));
            trick.orient = gMonsterComboTable[i].orient;
            trick.spin = gMonsterComboTable[i].spin;
            trick.reps = gMonsterComboTable[i].reps;
            trick.flip = gMonsterComboTable[i].flip;
            trick.postSpin = gMonsterComboTable[i].postSpin;
            trick.grab = gMonsterComboTable[i].grab;
            trick.lateGrab = gMonsterComboTable[i].lateGrab;
            if (trick.lateGrab != 0) {
                trick.toLate = 1;
            }
            gGenTrickName(name, &trick, size);
            return;
        }
    }
    name[0] = 0;
}

cHUDFX::cHUDFX()
{
    ID = kHFX_Null;
}

// Frees the effect once it has lasted MaxDecay seconds; -1 means it never fades.
void cHUDFX::update()
{
    if (ID != kHFX_Null && MaxDecay != -1.0f)
    {
        CurDecay += TICK_DT;
        if (CurDecay >= MaxDecay)
        {
            expire();
        }
    }
}

void cHUDFX::copyDispStr(const char* text)
{
    char* dest = DisplayStr;
    if (text)
    {
        while (*text)
        {
            *dest++ = *text++;
        }
    }
    *dest = 0;
}

void cHUDFX::set(eHUDFXID id, const char* text, float decay, int data)
{
    copyDispStr(text);
    ID = id;
    MaxDecay = decay;
    Data = data;
    CurDecay = 0.0f;
    DisplayInt = 0;
}

// gGenIntStr in the PSP build; inlined on PS2.
static inline const char* gGenIntStr(int value)
{
    static char buffer[16];
    sprintf(buffer, "%d", value);
    return buffer;
}

void cHUDFX::set(eHUDFXID id, int value, float decay, int data)
{
    copyDispStr(gGenIntStr(value));
    DisplayInt = value;
    ID = id;
    MaxDecay = decay;
    Data = data;
    CurDecay = 0.0f;
}

// Like set(), but the effect never fades and starts partway through its animation.
void cHUDFX::setAsync(eHUDFXID id, const char* text, float decay, int data)
{
    copyDispStr(text);
    ID = id;
    MaxDecay = -1.0f;
    Data = data;
    CurDecay = -decay;
    DisplayInt = 0;
}

// Like set(), but the effect never fades and starts partway through its animation.
void cHUDFX::setAsync(eHUDFXID id, int value, float decay, int data)
{
    copyDispStr(gGenIntStr(value));
    DisplayInt = value;
    ID = id;
    CurDecay = -decay;
    Data = data;
    MaxDecay = -1.0f;
}

cRiderMetrix::cRiderMetrix()
{
    Rider = 0;
    HUDfx = 0;
    NumHUDfx = 0;
    mPointsTotalInitial = 0;
    mPointsMultiplier = 1.0f;
    reset();
}

cRiderMetrix::~cRiderMetrix()
{
    if (HUDfx)
    {
        delete[] HUDfx;
    }
}

// ONLINE: everybody who rides on this machine gets HUD effects, not only riders with a view: others may watch them.
void cRiderMetrix::linkToRider(cRider* rider)
{
    Rider = rider;
    if (!rider->Elsewhere)
    {
        NumHUDfx = 44;
        cHUDFX*& list = HUDfx;
        list = new cHUDFX[NumHUDfx];
        for (int i = 0; i < NumHUDfx; i++)
        {
            HUDfx[i].setSlotID(i);
        }
    }
}

void cRiderMetrix::resetHUDfx()
{
    if (HUDfx)
    {
        for (int i = 0; i < NumHUDfx; i++)
        {
            HUDfx[i].ID = kHFX_Null;
        }
    }
}

// The set of active effects is cached as a bit set until the effects change.
bool cRiderMetrix::hasActiveHUDfx(eHUDFXID id)
{
    if (!HUDfx)
    {
        return false;
    }
    if (IsActiveFXListCacheInvalid)
    {
        if (HUDfx)
        {
            for (int i = 0; i < NumHUDfx; i++)
            {
                if (HUDfx[i].ID != kHFX_Null)
                {
                    ActiveFXListCache[(HUDfx[i].ID & ~31) >> 5] |= 1 << HUDfx[i].ID;
                }
            }
        }
        IsActiveFXListCacheInvalid = false;
    }
    // The word that holds the bit, addressed by its byte offset.
    char* words = reinterpret_cast<char*>(ActiveFXListCache);
    return (*reinterpret_cast<unsigned int*>(words + ((id & ~31) >> 3)) & (1 << id)) != 0;
}

void cRiderMetrix::setInitialPointsTotal(int total)
{
    int previous = mPointsTotalInitial;
    mPointsTotalInitial = total;
    Totals.TotalPoints += total - previous;
}

void cRiderMetrix::reset()
{
    resetTotals();
    resetHUDfx();
    MEM_fill(TrickHistory, 0, sizeof(TrickHistory));
    TrickHistoryPtr = 0;
    resetCurTrick();
    resetComboChain();
    CurAvgSpeedCPS = 0.0f;
    ComboResetDelay = -1.0f;
    MEM_fill(ActiveFXListCache, 0, sizeof(ActiveFXListCache));
    IsActiveFXListCacheInvalid = true;
}

void cRiderMetrix::resetTotals()
{
    MEM_fill(&Totals, 0, sizeof(Totals));
    Totals.BestTrickPoints = -1;
    Totals.TotalPoints = mPointsTotalInitial;
}

void cRiderMetrix::resetComboChain()
{
    removeHUDfx(kHFX_PotentialComboPoints);
    NumCombos = 0;
    ComboPoints = 0;
    ComboResetDelay = -1.0f;
}

// Each link of the chain adds 0.05 to the multiplier on its points, between 0.5 and 2.
void cRiderMetrix::addToComboChain(int points)
{
    if (points > 0)
    {
        int numCombos = ++NumCombos;
        float multiplier = (numCombos + 10.0f) * 0.05f;
        float lowest = 0.5f;
        float highest = 2.0f;
        float clamped = multiplier >= lowest ? (ps2_min(multiplier, highest)) : lowest;
        ComboResetDelay = -1.0f;
        ComboPoints += static_cast<int>(points * clamped);
        if (HUDfx)
        {
            int shownPoints = 0;
            if (!HUDfx[kHFX_PotentialComboPoints].isFree())
            {
                shownPoints = HUDfx[kHFX_PotentialComboPoints].DisplayInt;
            }
            HUDfx[kHFX_PotentialComboPoints].setAsync(kHFX_PotentialComboPoints, shownPoints, 0.0f, numCombos);
        }
    }
}

void cRiderMetrix::cancelComboChainReset()
{
    ComboResetDelay = -1.0f;
}

void cRiderMetrix::delayComboChainReset(float delay)
{
    ComboResetDelay = EA::Math::fMax(ComboResetDelay, delay);
}

void cRiderMetrix::earnComboChain()
{
    if (NumCombos >= 2 && ComboPoints > 0)
    {
        Totals.TotalPoints += ComboPoints;
        Totals.NumComboChainLinks += NumCombos;
        if (ComboPoints > Totals.BestComboPoints)
        {
            Totals.BestComboPoints = ComboPoints;
        }
        if (NumCombos > Totals.LongestCombo)
        {
            Totals.LongestCombo = NumCombos;
        }
        if (!gDoCashAward())
        {
            addHUDfx(kHFX_EarnComboPoints, ComboPoints, 1.5f, NumCombos);
            addHUDfx(kHFX_CashOrPointsAdded, ComboPoints, 0.7f, 0);
        }
        else
        {
            evAddCash(kCashSource_Combo, gPointsToCash(ComboPoints));
        }
    }
    resetComboChain();
}

void cRiderMetrix::resetCurTrick()
{
    CurTrickPower = 0.0f;
    CurTrickPointMult = 1.0f;
    CurTrickStylePower = 0.0f;
    InitTrickIsFakie = false;
    InitTrickIsPipe = false;
    InitTrickIsLateSpin = false;
    InitTrickRailslideMode = 0;
    InitTrickPressMode = 0;
    CurTrickRailslideMode = 0;
    CurTrickRailslideDist = -1.0f;
    CurTrickPressMode = 0;
    CurTrickPressSec = -1.0f;
    CurTrickAirSec = -1.0f;
    CurTrickSpinAng = 0.0f;
    CurTrickFlipAng = 0.0f;
    CurGrabPowerPerTick = 0.0f;
    CurGrabHoldSec = -1.0f;
    CurTrickTotalGrabHoldSec = 0.0f;
    CurTrickMaxGrabHoldSec = 0.0f;
    CurTrickNumGrabs = 0;
    CurTrickNumTweaks = 0;
    CurTrickNumUbers = 0;
    CurTrickNumSuperUbers = 0;
    CurTrickIsUber = false;
    CurTrickUberGrind = kTN_UBERGRIND_NULL;
    CurTrickUberGrindHoldSec = -1.0f;
    CurTrickNumUberGrinds = 0;
    CurTrickHandplantHoldSec = -1.0f;
    CurTrickHandplant = kTN_HANDPLANT_NULL;
    CurTrickNumHandplants = 0;
    CurTrickBonusPoints = 0;
    CurTrickBigAirBonusLevel = 0;
    CurTrickLongGrabBonusLevel = 0;
    CurTrickLongPressBonusLevel = 0;
    CurTrickLongPlantBonusLevel = 0;
    CurTrickLongRailBonusLevel = 0;
    MEM_fill(CurTrickGrabList, 0, sizeof(CurTrickGrabList));
}

float cRiderMetrix::getCurTrickPower() const
{
    return CurTrickPower;
}

// Rounded down to a multiple of 10.
int cRiderMetrix::getCurTrickStyleSubPoints() const
{
    int points = static_cast<int>(CurTrickStylePower * 10000.0f + 5.0f);
    return points - points % 10;
}

// Rounded down to a multiple of 10.
int cRiderMetrix::getCurTrickPoints() const
{
    int points = static_cast<int>(mPointsMultiplier * CurTrickPower * 10000.0f + 5.0f);
    return points - points % 10;
}

// Rounded down to a multiple of 10.
int cRiderMetrix::getCurTrickPointsWithMult() const
{
    int points = static_cast<int>(mPointsMultiplier * CurTrickPointMult * CurTrickPower * 10000.0f + 5.0f);
    return points - points % 10;
}

// Effects below kHFX_UniqueFXNum have their own slot; the others share the slots after it.
void cRiderMetrix::removeHUDfx(eHUDFXID id)
{
    if (HUDfx)
    {
        if (id < kHFX_UniqueFXNum)
        {
            HUDfx[id].ID = kHFX_Null;
        }
        else
        {
            for (int i = kHFX_UniqueFXNum + 1; i < NumHUDfx; i++)
            {
                if (HUDfx[i].ID == id)
                {
                    HUDfx[i].ID = kHFX_Null;
                }
            }
        }
    }
}

// A shared effect takes a free slot, or else the one closest to fading out.
int cRiderMetrix::allocHUDfx(eHUDFXID id)
{
    if (id < kHFX_UniqueFXNum)
    {
        return id;
    }
    int best = -1;
    float bestDecay = 1.0f;
    for (int i = kHFX_UniqueFXNum + 1; i < NumHUDfx; i++)
    {
        if (HUDfx[i].isFree())
        {
            return i;
        }
        float decay = HUDfx[i].CurDecay / HUDfx[i].MaxDecay;
        if (decay < bestDecay)
        {
            bestDecay = decay;
            best = i;
        }
    }
    return best;
}

int cRiderMetrix::addHUDfx(eHUDFXID id, const char* text, float decay, int data)
{
    if (!HUDfx)
    {
        return -1;
    }
    int slot = allocHUDfx(id);
    HUDfx[slot].set(id, text, decay, data);
    return slot;
}

int cRiderMetrix::addHUDfx(eHUDFXID id, int value, float decay, int data)
{
    if (!HUDfx)
    {
        return -1;
    }
    int slot = allocHUDfx(id);
    HUDfx[slot].set(id, value, decay, data);
    return slot;
}

// Runs the combo timer, scores the held parts of the trick and keeps the speed statistics, once a tick.
void cRiderMetrix::update()
{
    float speed = ~Rider->Velocity;
    float dt = Rider->TimeWarp * TICK_DT;
    if (ComboResetDelay >= 0.0f && Rider->getMotionState() == 0 && Rider->getControlState() != 1)
    {
        ComboResetDelay -= dt;
        if (ComboResetDelay <= 0.0f)
        {
            earnComboChain();
        }
    }
    if (CurTrickAirSec >= 0.0f)
    {
        CurTrickAirSec += dt;
        CurTrickBonusPoints += updateBonusLevelAndCalcPoints(CurTrickBigAirBonusLevel, CurTrickAirSec, kBigAirBonusDB,
                                                             kHFX_EarnAirTimePoints);
    }
    if (CurGrabHoldSec >= 0.0f)
    {
        CurGrabHoldSec += dt;
        CurTrickPower += CurGrabPowerPerTick;
        CurTrickBonusPoints += updateBonusLevelAndCalcPoints(CurTrickLongGrabBonusLevel, CurGrabHoldSec,
                                                             kLongGrabBonusDB, kHFX_EarnLongGrabPoints);
    }
    if (CurTrickRailslideDist >= 0.0f)
    {
        float dist = speed * dt;
        CurTrickRailslideDist += dist;
        CurTrickPower += dist * (0.5f * (1.0f / 10000.0f));
        if (Rider->getUp().z < 0.0f)
        {
            CurTrickStylePower += dist * (2.0f * (1.0f / 10000.0f));
        }
        CurTrickBonusPoints += updateBonusLevelAndCalcPoints(CurTrickLongRailBonusLevel, CurTrickRailslideDist,
                                                             kLongRailBonusDB, kHFX_EarnLongRailPoints);
    }
    if (CurTrickPressSec >= 0.0f)
    {
        CurTrickPressSec += dt;
        CurTrickPower += dt * (100.0f * (1.0f / 10000.0f));
        CurTrickBonusPoints += updateBonusLevelAndCalcPoints(CurTrickLongPressBonusLevel, CurTrickPressSec,
                                                             kLongPressBonusDB, kHFX_EarnLongPressPoints);
    }
    if (CurTrickUberGrindHoldSec >= 0.0f)
    {
        CurTrickUberGrindHoldSec += dt;
        CurTrickPower += dt * (500.0f * (1.0f / 10000.0f));
    }
    if (CurTrickHandplantHoldSec >= 0.0f)
    {
        CurTrickHandplantHoldSec += dt;
        CurTrickPower += dt * (500.0f * (1.0f / 10000.0f));
        CurTrickBonusPoints += updateBonusLevelAndCalcPoints(CurTrickLongPlantBonusLevel, CurTrickHandplantHoldSec,
                                                             kLongPlantBonusDB, kHFX_EarnLongHandplantPoints);
    }
    CurAvgSpeedCPS = CurAvgSpeedCPS * tickKeep(0.9f) + speed * tickPart(0.1f);
    Totals.SumSpeedCPS += speed;
    Totals.SumTick += 1.0f;
    if (CurAvgSpeedCPS > Totals.MaxAvgSpeedCPS)
    {
        Totals.MaxAvgSpeedCPS = CurAvgSpeedCPS;
    }
    if (speed > Totals.MaxSpeedCPS)
    {
        Totals.MaxSpeedCPS = speed;
    }
    updateStaticHUD();
    if (HUDfx)
    {
        for (int i = 0; i < NumHUDfx; i++)
        {
            HUDfx[i].update();
        }
    }
    memset(ActiveFXListCache, 0, sizeof(ActiveFXListCache));
    IsActiveFXListCacheInvalid = true;
    cAudioInterface::bxAudio()->SetCurTrickPower(Rider, CurTrickPower);
}

int AITick(); // the AI tick count

// Refreshes the effects that stay on screen: the trick in progress, the spin dial and zones, the boost and uber
// meters, the combo, the points and the cash.
void cRiderMetrix::updateStaticHUD()
{
    const float kPi = 3.141593f;
    if (!HUDfx)
    {
        return;
    }
    int trickPoints = getCurTrickPoints();
    if (trickPoints > 0)
    {
        addHUDfx(kHFX_PotentialPoints, trickPoints, -1.0f, calcTrickLevel(trickPoints));
        if (Rider->getViewIndex() >= 0) // ONLINE
        {
            cAudioInterface::bxAudio()->PointsEvent(Rider, trickPoints);
        }
    }
    if (Rider->getControlState() == CS_Wipeout && Rider->RiderHandler->canRecover())
    {
        HUDfx[kHFX_WipeoutRecover].setAsync(kHFX_WipeoutRecover, 0,
                                            ps2_min(Rider->RiderHandler->RecoverPercent, 1.0f), 0);
    }
    else
    {
        removeHUDfx(kHFX_WipeoutRecover);
    }
    removeHUDfx(kHFX_StyleZoneR);
    removeHUDfx(kHFX_StyleZoneUR);
    removeHUDfx(kHFX_StyleZoneU);
    removeHUDfx(kHFX_StyleZoneUL);
    removeHUDfx(kHFX_StyleZoneL);
    removeHUDfx(kHFX_StyleZoneDL);
    removeHUDfx(kHFX_StyleZoneD);
    removeHUDfx(kHFX_StyleZoneDR);
    if (Rider->getControlState() != CS_Prewind && Rider->getControlState() != CS_Spin)
    {
        removeHUDfx(kHFX_StyleMeter);
        removeHUDfx(kHFX_StylePointer);
        removeHUDfx(kHFX_StyleMultiplier);
        removeHUDfx(kHFX_StyleLabel);
    }
    else
    {
        bool noInput = false;
        float inputAngle;
        if (Rider->getControlState() == CS_Prewind)
        {
            inputAngle = Rider->RiderHandler->cPrewindControl::getFlipSpinInputAng(noInput);
        }
        else
        {
            inputAngle = Rider->RiderHandler->cSpinControl::getFlipSpinInputAng(noInput);
        }
        if (noInput)
        {
            removeHUDfx(kHFX_StylePointer);
        }
        else
        {
            float wobble = EA::Math::fCos(AITick() * (kPi / 30.0f));
            float dial = inputAngle * (1.0f / 6.2831855f) + wobble * 0.03f;
            if (dial < 0.0f)
            {
                dial += 1.0f;
            }
            if (!HUDfx[kHFX_StylePointer].isFree())
            {
                float shown = HUDfx[kHFX_StylePointer].CurDecay / HUDfx[kHFX_StylePointer].MaxDecay;
                float delta = shown - dial;
                if (delta > 0.5f)
                {
                    dial = rateslide(shown - 1.0f, dial, 2.0f * TICK_DT);
                    if (dial < 0.0f)
                    {
                        dial += 1.0f;
                    }
                }
                else if (delta < -0.5f)
                {
                    dial = rateslide(shown + 1.0f, dial, 2.0f * TICK_DT);
                    if (dial > 1.0f)
                    {
                        dial -= 1.0f;
                    }
                }
                else
                {
                    dial = rateslide(shown, dial, 2.0f * TICK_DT);
                }
            }
            HUDfx[kHFX_StylePointer].setAsync(kHFX_StylePointer, 0, dial, 0);
        }
        if (Rider->getControlState() == CS_Prewind)
        {
            if (noInput)
            {
                removeHUDfx(kHFX_StyleMeter);
            }
            else
            {
                addHUDfx(kHFX_StyleMeter, 0, -1.0f, 0);
            }
        }
        else
        {
            bool noSpin = false;
            float spinAngle = Rider->RiderHandler->getFlipSpinAng(noSpin);
            if (noSpin)
            {
                removeHUDfx(kHFX_StyleMeter);
                removeHUDfx(kHFX_StylePointer);
                removeHUDfx(kHFX_StyleMultiplier);
                removeHUDfx(kHFX_StyleLabel);
            }
            else
            {
                addHUDfx(kHFX_StyleMeter, 0, -1.0f, 0);
                eHUDFXID invertZone1 = kHFX_Null;
                eHUDFXID invertZone2 = kHFX_Null;
                eHUDFXID offAxisZone1 = kHFX_Null;
                eHUDFXID offAxisZone2 = kHFX_Null;
                eHUDFXID zone;
                if (EA::Math::fAbs(spinAngle) > kPi * 0.875f)
                {
                    zone = kHFX_StyleZoneR;
                }
                else if (spinAngle > kPi * 0.625f)
                {
                    zone = kHFX_StyleZoneDR;
                    invertZone1 = kHFX_StyleZoneDL;
                    invertZone2 = kHFX_StyleZoneD;
                    offAxisZone1 = kHFX_StyleZoneUR;
                    offAxisZone2 = kHFX_StyleZoneR;
                }
                else if (spinAngle > kPi * 0.375f)
                {
                    zone = kHFX_StyleZoneD;
                }
                else if (spinAngle > kPi * 0.125f)
                {
                    zone = kHFX_StyleZoneDL;
                    invertZone1 = kHFX_StyleZoneDR;
                    invertZone2 = kHFX_StyleZoneD;
                    offAxisZone1 = kHFX_StyleZoneUL;
                    offAxisZone2 = kHFX_StyleZoneL;
                }
                else if (spinAngle < -(kPi * 0.625f))
                {
                    zone = kHFX_StyleZoneUR;
                    invertZone1 = kHFX_StyleZoneUL;
                    invertZone2 = kHFX_StyleZoneU;
                    offAxisZone1 = kHFX_StyleZoneDR;
                    offAxisZone2 = kHFX_StyleZoneR;
                }
                else if (spinAngle < -(kPi * 0.375f))
                {
                    zone = kHFX_StyleZoneU;
                }
                else if (spinAngle < -(kPi * 0.125f))
                {
                    zone = kHFX_StyleZoneUL;
                    invertZone1 = kHFX_StyleZoneUR;
                    invertZone2 = kHFX_StyleZoneU;
                    offAxisZone1 = kHFX_StyleZoneDL;
                    offAxisZone2 = kHFX_StyleZoneL;
                }
                else
                {
                    zone = kHFX_StyleZoneL;
                }
                float invertScale = Rider->RiderHandler->getInvertScale();
                float offAxisScale = Rider->RiderHandler->getOffAxisScale();
                HUDfx[zone].setAsync(zone, 0, 1.0f, 0);
                if (invertZone1 != kHFX_Null)
                {
                    HUDfx[invertZone1].setAsync(invertZone1, 0, invertScale, 1);
                }
                if (invertZone2 != kHFX_Null)
                {
                    HUDfx[invertZone2].setAsync(invertZone2, 0, invertScale, 1);
                }
                if (offAxisZone1 != kHFX_Null)
                {
                    HUDfx[offAxisZone1].setAsync(offAxisZone1, 0, offAxisScale, 2);
                }
                if (offAxisZone2 != kHFX_Null)
                {
                    HUDfx[offAxisZone2].setAsync(offAxisZone2, 0, offAxisScale, 2);
                }
                int shownLabel = 0;
                if (!HUDfx[kHFX_StyleLabel].isFree())
                {
                    shownLabel = HUDfx[kHFX_StyleLabel].Data;
                }
                int label = 0;
                if (!noInput)
                {
                    float diff = minradian(spinAngle - inputAngle);
                    float styleMult = 0.0f;
                    float absDiff = EA::Math::fAbs(diff);
                    if (absDiff > kPi * 0.875f)
                    {
                        addHUDfx(kHFX_StyleLabel, "STALLED!", -1.0f, 1);
                        label = 1;
                        if (EA::Math::fAbs(spinAngle) > kPi * 0.875f || EA::Math::fAbs(spinAngle) < kPi * 0.125f)
                        {
                            styleMult = 1.0f;
                        }
                        else
                        {
                            styleMult = 2.0f;
                            if (EA::Math::fAbs(spinAngle) > kPi * 0.375f && EA::Math::fAbs(spinAngle) < kPi * 0.625f)
                            {
                                styleMult = 5.0f;
                            }
                        }
                    }
                    else if (absDiff > kPi * 0.375f)
                    {
                        float side = diff * spinAngle;
                        if ((side > 0.0f && EA::Math::fAbs(spinAngle) > kPi * 0.5f) || (side < 0.0f && EA::Math::fAbs(spinAngle) < kPi * 0.5f))
                        {
                            if (offAxisScale > 0.1f)
                            {
                                addHUDfx(kHFX_StyleLabel, "OFF-AXIS!", -1.0f, 2);
                                styleMult = 3.0f;
                                label = 2;
                            }
                        }
                        else if (invertScale > 0.1f)
                        {
                            addHUDfx(kHFX_StyleLabel, "INVERTED!", -1.0f, 3);
                            styleMult = 2.0f;
                            label = 3;
                        }
                    }
                    else if (absDiff > kPi * 0.125f)
                    {
                        float absInput = EA::Math::fAbs(inputAngle);
                        if (absInput < kPi * 0.25f || absInput > kPi * 0.75f)
                        {
                            addHUDfx(kHFX_StyleLabel, "LATE SPIN!", -1.0f, 4);
                            styleMult = 1.0f;
                            label = 4;
                        }
                        else
                        {
                            styleMult = 2.0f;
                            addHUDfx(kHFX_StyleLabel, "LATE FLIP!", -1.0f, 5);
                            label = 5;
                        }
                    }
                    if (styleMult == 0.0f)
                    {
                        removeHUDfx(kHFX_StyleMultiplier);
                        removeHUDfx(kHFX_StyleLabel);
                    }
                    else
                    {
                        addHUDfx(kHFX_StyleMultiplier, static_cast<int>(styleMult), -1.0f, 0);
                        if (Rider->getViewIndex() >= 0) // ONLINE: as in the game, where the others have no dial
                        {
                            CurTrickStylePower += styleMult * (0.05f * TICK_DT);
                        }
                        if (label != shownLabel)
                        {
                            int stylePoints = getCurTrickStyleSubPoints();
                            int bonusPoints = CurTrickBonusPoints + stylePoints;
                            HUDfx[kHFX_PotentialBonusPoints].setAsync(kHFX_PotentialBonusPoints, bonusPoints, 0.0f,
                                                                      stylePoints);
                        }
                    }
                }
            }
        }
    }
    float potentialPower;
    if (HUDfx[kHFX_PotentialPower].isFree())
    {
        potentialPower = Rider->BoostPowerBar;
    }
    else
    {
        float boost = Rider->BoostPowerBar;
        float target;
        if (Rider->mBoostMode != kBOOST_Off)
        {
            target = boost + CurTrickPower;
        }
        else
        {
            target = boost;
        }
        potentialPower = rateslide(HUDfx[kHFX_PotentialPower].CurDecay / HUDfx[kHFX_PotentialPower].MaxDecay, ps2_min(target, 1.0f), TICK_DT);
    }
    float currentPower;
    if (HUDfx[kHFX_CurrentPower].isFree())
    {
        currentPower = Rider->BoostPowerBar;
    }
    else
    {
        currentPower = rateslide(HUDfx[kHFX_CurrentPower].CurDecay / HUDfx[kHFX_CurrentPower].MaxDecay, Rider->BoostPowerBar, TICK_DT);
    }
    HUDfx[kHFX_PotentialPower].setAsync(kHFX_PotentialPower, 0, potentialPower, 0);
    HUDfx[kHFX_CurrentPower].setAsync(kHFX_CurrentPower, 0, currentPower, 0);
    if (!Rider->UberState)
    {
        removeHUDfx(kHFX_BuildUber);
    }
    else
    {
        if (HUDfx[kHFX_BuildUber].isFree())
        {
            HUDfx[kHFX_BuildUber].setAsync(kHFX_BuildUber, 0, 0.0f, 0);
        }
        int level = (ps2_min(Rider->UberState, 10)) - 1;
        float shown = HUDfx[kHFX_BuildUber].CurDecay / HUDfx[kHFX_BuildUber].MaxDecay;
        float percent = rateslide(shown, ps2_min((level * (1.0f / 9.0f)), 1.0f),
                                  0.4f * TICK_DT);
        HUDfx[kHFX_BuildUber].setAsync(kHFX_BuildUber, 0, percent, level);
    }
    int ubersLeft = 10 - (ps2_min(Rider->UberState, 10));
    if ((CurTrickIsUber || CurTrickNumUbers) && ubersLeft > 0)
    {
        int numUbers = CurTrickNumUbers;
        if (CurTrickIsUber)
        {
            numUbers++;
        }
        numUbers = ps2_min(numUbers, ubersLeft);
        if (HUDfx[kHFX_AirUber].isFree())
        {
            HUDfx[kHFX_AirUber].setAsync(kHFX_AirUber, 0, 0.0f, 0);
            cAudioInterface::bxAudio()->StartUberSpin(Rider);
        }
        float shown = HUDfx[kHFX_AirUber].CurDecay / HUDfx[kHFX_AirUber].MaxDecay;
        float percent = rateslide(shown, ps2_min((numUbers * (1.0f / 9.0f)), 1.0f),
                                  TICK_DT);
        HUDfx[kHFX_AirUber].setAsync(kHFX_AirUber, 0, percent, numUbers);
    }
    else
    {
        if (!HUDfx[kHFX_AirUber].isFree())
        {
            cAudioInterface::bxAudio()->EndUberSpin(Rider);
        }
        removeHUDfx(kHFX_AirUber);
    }
    if (HUDfx[kHFX_UberState].isFree())
    {
        if (Rider->UberStateSec > 0.0f)
        {
            HUDfx[kHFX_UberState].setAsync(kHFX_UberState, 0, 0.0f, 0);
            cAudioInterface::bxAudio()->MaxPowerEvent(Rider);
        }
    }
    else
    {
        float shown = HUDfx[kHFX_UberState].CurDecay / HUDfx[kHFX_UberState].MaxDecay;
        if (shown == 1.0f && Rider->UberStateSec == 0.0f)
        {
            removeHUDfx(kHFX_UberState);
            cAudioInterface::bxAudio()->LoseMaxPowerEvent(Rider);
        }
        else
        {
            HUDfx[kHFX_UberState].setAsync(kHFX_UberState, 0,
                                           rateslide(shown, 1.0f - Rider->UberStateSec * 0.05f, TICK_DT),
                                           ps2_min(Rider->UberState, 11));
        }
    }
    HUDfx[kHFX_TotalPoints].setAsync(kHFX_TotalPoints, Totals.TotalPoints, 0.0f, 0);
    cHUDFX* combo = &HUDfx[kHFX_PotentialComboPoints];
    if (!combo->isFree())
    {
        int comboPoints = ComboPoints;
        int shownPoints = HUDfx[kHFX_PotentialComboPoints].DisplayInt;
        float shown = HUDfx[kHFX_PotentialComboPoints].CurDecay / HUDfx[kHFX_PotentialComboPoints].MaxDecay;
        int points = rateslide(shownPoints, comboPoints, static_cast<int>(tickStep(70.0f)));
        combo->setAsync(kHFX_PotentialComboPoints, points,
                                                  rateslide(shown, 1.0f, TICK_DT), NumCombos);
        if (ComboResetDelay < 0.0f)
        {
            HUDfx[kHFX_PotentialComboPoints].AdditionalData = 4;
        }
        else
        {
            HUDfx[kHFX_PotentialComboPoints].AdditionalData =
                static_cast<int>(ComboResetDelay * (196.0f * (1.0f / 60.0f)));
        }
    }
    int stylePoints = getCurTrickStyleSubPoints();
    cHUDFX* bonus = &HUDfx[kHFX_PotentialBonusPoints];
    int bonusPoints = CurTrickBonusPoints + stylePoints;
    if (!bonus->isFree())
    {
        float percent;
        if (HUDfx[kHFX_PotentialBonusPoints].DisplayInt - HUDfx[kHFX_PotentialBonusPoints].Data == CurTrickBonusPoints)
        {
            percent = rateslide(HUDfx[kHFX_PotentialBonusPoints].CurDecay / HUDfx[kHFX_PotentialBonusPoints].MaxDecay, 1.0f, TICK_DT);
        }
        else
        {
            percent = 0.0f;
        }
        bonus->setAsync(kHFX_PotentialBonusPoints, bonusPoints, percent, stylePoints);
    }
    else if (bonusPoints > 0)
    {
        bonus->setAsync(kHFX_PotentialBonusPoints, bonusPoints, 0.0f, stylePoints);
    }
    cBEEconInterface* economy = static_cast<cBEEconInterface*>(cBE::getBE()->getInterface(kInt_Economy));
    int cash = economy->getMoney(Rider->getAIIndex());
    HUDfx[kHFX_TotalCash].setAsync(kHFX_TotalCash, cash, 0.0f, 0);
    cHUDFX* trickMultiplier = &HUDfx[kHFX_TrickMultiplier];
    if (!trickMultiplier->isFree())
    {
        int multiplier = HUDfx[kHFX_TrickMultiplier].DisplayInt;
        float percent = rateslide(HUDfx[kHFX_TrickMultiplier].CurDecay / HUDfx[kHFX_TrickMultiplier].MaxDecay, 1.0f, TICK_DT);
        trickMultiplier->setAsync(kHFX_TrickMultiplier, multiplier, percent, 0);
    }
}

// Writes the trick's display name into name.
void gGenTrickName(char* name, const tTrickNameDef* trick, int size);

void cRiderMetrix::addTrick(const tTrickNameDef* trick, bool repeat)
{
    char name[256];
    gGenTrickName(name, trick, 255);
    addHUDfx(kHFX_TrickName, name, 3.0f, repeat);
    cWScriptMan::TheWScriptMan->eventTrick(trick);
}

// Records a grab in the first free slot; a repeat of the grab just before a free slot isn't recorded again.
void cRiderMetrix::addGrab(eTrickNameGrab grab)
{
    for (int i = 0; i < 3; i++)
    {
        if (CurTrickGrabList[i] == kGrab_None)
        {
            CurTrickGrabList[i] = grab;
            break;
        }
        if (CurTrickGrabList[i] == grab && i < 2 && CurTrickGrabList[i + 1] == kGrab_None)
        {
            CurTrickGrabList[i] = grab;
            break;
        }
    }
}

// gIsSameTrick in the PSP build; inlined on PS2.
static inline bool gIsSameTrick(const tTrickNameDef* a, const tTrickNameDef* b)
{
    const unsigned char* bytesA = reinterpret_cast<const unsigned char*>(a);
    const unsigned char* bytesB = reinterpret_cast<const unsigned char*>(b);
    int size = sizeof(tTrickNameDef);
    while (size--)
    {
        if (*bytesA != *bytesB)
        {
            return false;
        }
        bytesA++;
        bytesB++;
    }
    return true;
}

// Returns how many of the last ten tricks were the same. Rail, press and handplant tricks aren't recorded.
int cRiderMetrix::addToHistory(const tTrickNameDef* trick)
{
    if (InitTrickIsLateSpin || CurTrickRailslideMode || CurTrickUberGrind || CurTrickHandplant || CurTrickPressMode)
    {
        return 0;
    }
    int count = 0;
    if (trick->lateGrab != 1 && trick->special != 1)
    {
        for (int i = 0; i < 10; i++)
        {
            if (gIsSameTrick(trick, &TrickHistory[i]))
            {
                count++;
            }
        }
    }
    TrickHistory[TrickHistoryPtr] = *trick;
    TrickHistoryPtr++;
    TrickHistoryPtr %= 10;
    return count;
}

// Awards the next bonus level once value reaches its target; a negative target ends the table.
int cRiderMetrix::updateBonusLevelAndCalcPoints(int& level, float value, const tHoldBonusDB* bonuses, eHUDFXID id)
{
    float target = bonuses[level].minTarget;
    if (target < 0.0f || !(target <= value))
    {
        return 0;
    }
    int points = static_cast<int>(bonuses[level].points * mPointsMultiplier + 0.5f);
    level++;
    removeHUDfx(kHFX_EarnAirTimePoints);
    removeHUDfx(kHFX_EarnLongRailPoints);
    removeHUDfx(kHFX_EarnLongPressPoints);
    removeHUDfx(kHFX_EarnLongHandplantPoints);
    removeHUDfx(kHFX_EarnLongGrabPoints);
    addHUDfx(id, points, 1.5f, static_cast<int>(target));
    return points;
}

int cRiderMetrix::calcTrickLevel(int points) const
{
    if (points < 1000)
    {
        return 0;
    }
    if (points < 2500)
    {
        return 1;
    }
    if (points < 4000)
    {
        return 2;
    }
    if (points < 7500)
    {
        return 3;
    }
    if (points < 11500)
    {
        return 4;
    }
    return 5;
}

// Returns the boost the reset costs.
float cRiderMetrix::evReset(bool automatic)
{
    Totals.TotalPointsLostToResets += losePoints();
    resetCurTrick();
    resetComboChain();
    Totals.NumResets++;
    return automatic ? Rider->BoostPowerBar * -0.7f : Rider->BoostPowerBar * -0.1f;
}

float cRiderMetrix::evFinishRace()
{
    earnComboChain();
    return 0.0f;
}

float cRiderMetrix::evFrag()
{
    Totals.NumFrags++;
    addHUDfx(kHFX_Frag, 0, 1.5f, 0);
    return 1.0f;
}

float cRiderMetrix::evCollectMultiplier(float multiplier)
{
    Totals.NumMultipliers++;
    if (HUDfx && multiplier > CurTrickPointMult)
    {
        HUDfx[kHFX_TrickMultiplier].setAsync(kHFX_TrickMultiplier, static_cast<int>(multiplier), 0.0f, 0);
        CurTrickPointMult = multiplier;
    }
    return 0.0f;
}

float cRiderMetrix::evCheckpoint(int checkpoint)
{
    if (Rider->isHuman())
    {
        cGameModeMan* gameMode = SSXApp->getGameManager();
        if (gameMode->riderCheckpointHit(Rider->getAIIndex(), checkpoint))
        {
            addHUDfx(kHFX_CheckpointTime, checkpoint, 2.5f, 0);
            bool speak = Rider->Human && Rider->Local;
            if (speak)
            {
                cAudioInterface::bxAudio()->PlayCheckpointSpeech(Rider, 1);
            }
        }
    }
    return 0.0f;
}

float cRiderMetrix::evSplitTime(int time)
{
    addHUDfx(kHFX_SplitTime, time, 5.0f, 0);
    return 0.0f;
}

float cRiderMetrix::evSplitPoints(int points)
{
    addHUDfx(kHFX_SplitPoints, points, 5.0f, 0);
    return 0.0f;
}

float cRiderMetrix::evAddPoints(int points)
{
    int total = static_cast<int>(points * mPointsMultiplier + 0.5f);
    if (!gDoCashAward())
    {
        addHUDfx(kHFX_EarnPoints, total, 2.5f, 0);
        addHUDfx(kHFX_CashOrPointsAdded, total, 0.7f, 0);
    }
    else
    {
        evAddCash(kCashSource_Points, gPointsToCash(total));
    }
    Totals.TotalPoints += total;
    return 0.0f;
}

float cRiderMetrix::evGrabHold(eTrickNameGrab grab)
{
    cBEBAGTInterface* bagt = static_cast<cBEBAGTInterface*>(cBE::getBE()->getInterface(kInt_BAGT));
    float power = bagt->getGrabPoints(grab) * (1.0f / 10000.0f);
    float powerPerTick = bagt->getGrabPointsPerSec(grab) * (TICK_DT * (1.0f / 10000.0f));
    CurTrickPower += power;
    CurGrabPowerPerTick = powerPerTick;
    if (CurGrabHoldSec < 0.0f)
    {
        CurGrabHoldSec = 0.0f;
    }
    if (grab >= kGrab_FirstUber)
    {
        CurTrickIsUber = true;
    }
    cancelComboChainReset();
    return 0.0f;
}

float cRiderMetrix::evReleaseGrab(eTrickNameGrab grab)
{
    addGrab(grab);
    if (grab >= kGrab_FirstUber)
    {
        CurTrickNumUbers++;
        if (Rider->UberState >= eUS_SuperUber)
        {
            CurTrickNumSuperUbers++;
        }
    }
    else if (grab >= kGrab_FirstTweak)
    {
        CurTrickNumTweaks++;
    }
    else
    {
        CurTrickNumGrabs++;
    }
    CurTrickTotalGrabHoldSec += CurGrabHoldSec;
    CurTrickMaxGrabHoldSec = EA::Math::fMax(CurGrabHoldSec, CurTrickMaxGrabHoldSec);
    CurGrabHoldSec = -1.0f;
    CurTrickIsUber = false;
    return 0.0f;
}

// A full half turn is worth 500 points; the power for the previous angle is replaced by the new one.
float cRiderMetrix::evSpin(float angle)
{
    // 500 / 10000 / pi, one ulp under the float quotient.
    const float powerPerRadian = 0.0159154925f;
    CurTrickPower -= EA::Math::fAbs(CurTrickSpinAng) * powerPerRadian;
    CurTrickSpinAng = angle;
    CurTrickPower += EA::Math::fAbs(angle) * powerPerRadian;
    CurTrickPower = ps2_max(CurTrickPower, 0.0f); // GNU max operator (max.s)
    return 0.0f;
}

// A full half turn is worth 900 points; the power for the previous angle is replaced by the new one.
float cRiderMetrix::evFlip(float angle)
{
    // 900 / 10000 / pi, three ulps under the float quotient.
    const float powerPerRadian = 0.0286478847f;
    CurTrickPower -= EA::Math::fAbs(CurTrickFlipAng) * powerPerRadian;
    CurTrickFlipAng = angle;
    CurTrickPower += EA::Math::fAbs(angle) * powerPerRadian;
    CurTrickPower = ps2_max(CurTrickPower, 0.0f); // GNU max operator (max.s)
    return 0.0f;
}

float cRiderMetrix::evRailSpin(float angle, int railslideMode)
{
    CurTrickRailslideMode = railslideMode;
    return evSpin(angle);
}

float cRiderMetrix::evUberGrindStart(eTrickNameUberGrind uberGrind, int railslideMode)
{
    InitTrickRailslideMode = railslideMode;
    CurTrickRailslideMode = railslideMode;
    CurTrickUberGrindHoldSec = 0.0f;
    CurTrickUberGrind = uberGrind;
    CurTrickIsUber = true;
    return CurTrickUberGrindHoldSec;
}

// Scores the trick, then carries the air time and rail state into the next one.
float cRiderMetrix::evUberGrindEnd(int railslideMode)
{
    float railslideDist = CurTrickRailslideDist;
    float airSec = CurTrickAirSec;
    CurTrickNumUbers++;
    CurTrickNumUberGrinds++;
    float result = earnNameAndPoints(false, false, 0, 0, false);
    resetCurTrick();
    InitTrickRailslideMode = railslideMode;
    CurTrickRailslideMode = railslideMode;
    CurTrickRailslideDist = railslideDist;
    CurTrickAirSec = airSec;
    return result;
}

float cRiderMetrix::evPressStart(int pressMode)
{
    CurTrickPressSec = ps2_max(CurTrickPressSec, 0.0f);
    InitTrickPressMode = pressMode;
    CurTrickPressMode = pressMode;
    cancelComboChainReset();
    return 0.0f;
}

// Scores the trick, then carries the air time and rail state into the next one.
float cRiderMetrix::evPressEnd()
{
    float railslideDist = CurTrickRailslideDist;
    float airSec = CurTrickAirSec;
    int railslideMode = CurTrickRailslideMode;
    float result = earnNameAndPoints(false, false, railslideMode, 0, airSec >= 0.0f);
    resetCurTrick();
    InitTrickRailslideMode = railslideMode;
    CurTrickRailslideMode = railslideMode;
    CurTrickRailslideDist = railslideDist;
    CurTrickAirSec = airSec;
    return result;
}

// A pivot counts as another half turn of spin.
float cRiderMetrix::evPressPivot(int pressMode)
{
    CurTrickPressMode = pressMode;
    return evSpin(CurTrickSpinAng + EA::Math::kPi);
}

float cRiderMetrix::evWipeout(bool death)
{
    if (death)
    {
        Totals.NumDeaths++;
        addHUDfx(kHFX_Death, 0, 1.5f, 0);
    }
    else
    {
        Totals.NumWipeouts++;
    }
    float result = 0.0f;
    Totals.TotalPointsLostToWipeouts += losePoints();
    if (getCurTrickPoints() > 0)
    {
        result = -0.25f;
    }
    resetCurTrick();
    resetComboChain();
    return result;
}

float cRiderMetrix::evWipeoutRecover(bool recovered)
{
    float result;
    if (recovered)
    {
        addHUDfx(kHFX_EarnWipeoutRecover, 0, 1.5f, 0);
        result = 0.1f;
    }
    else
    {
        result = 0.0f;
    }
    return result;
}

float cRiderMetrix::evHandplantStart(eTrickNameHandplant handplant)
{
    CurTrickPower += 0.049999997f; // retail 0x3D4CCCCC, one ulp under 0.05f
    CurTrickHandplant = handplant;
    CurTrickAirSec = -1.0f;
    CurTrickHandplantHoldSec = 0.0f;
    cancelComboChainReset();
    return 0.0f;
}

float cRiderMetrix::evHandplantEnd()
{
    CurTrickNumHandplants++;
    float result = earnNameAndPoints(false, false, 0, 0, true);
    resetCurTrick();
    CurTrickAirSec = 0.0f;
    return result;
}

// Names the trick so far; what follows is scored as a new late-spin trick.
float cRiderMetrix::evLateSpin(bool isFakie)
{
    earnName(false, false, 0, 0);
    if (CurTrickPower > 0.0f)
    {
        InitTrickIsFakie = isFakie;
        CurTrickSpinAng = 0.0f;
        CurTrickFlipAng = 0.0f;
        InitTrickIsPipe = false;
        InitTrickRailslideMode = 0;
        InitTrickPressMode = 0;
        CurGrabHoldSec = -1.0f;
        InitTrickIsLateSpin = true;
        MEM_fill(CurTrickGrabList, 0, sizeof(CurTrickGrabList));
    }
    cancelComboChainReset();
    return 0.0f;
}

float cRiderMetrix::evLand(bool isFakie, bool isPipe, int railslideMode, int pressMode)
{
    if (railslideMode && CurTrickPower > 0.0f)
    {
        CurTrickPower += 0.13f;
    }
    eTrickNameUberGrind uberGrind = CurTrickUberGrind;
    float result = earnNameAndPoints(isFakie, isPipe, railslideMode, pressMode, false);
    resetCurTrick();
    InitTrickIsFakie = isFakie;
    InitTrickIsPipe = isPipe;
    InitTrickRailslideMode = railslideMode;
    InitTrickPressMode = pressMode;
    if (railslideMode)
    {
        CurTrickRailslideMode = railslideMode;
        CurTrickRailslideDist = 0.0f;
    }
    if (pressMode)
    {
        CurTrickPressMode = pressMode;
        CurTrickPressSec = 0.0f;
    }
    if (uberGrind)
    {
        CurTrickUberGrind = uberGrind;
        CurTrickIsUber = true;
        CurTrickUberGrindHoldSec = 0.0f;
    }
    return result;
}

// Leaving the ground off an uber grind keeps the trick going; otherwise the ground trick is scored.
float cRiderMetrix::evTakeoff(bool isFakie, bool isPipe)
{
    float result = 0.0f;
    eTrickNameUberGrind uberGrind = CurTrickUberGrind;
    int railslideMode = CurTrickRailslideMode;
    int pressMode = CurTrickPressMode;
    if (uberGrind)
    {
        CurTrickSpinAng = 0.0f;
        CurTrickRailslideDist = -1.0f;
        CurTrickRailslideMode = 0;
    }
    else
    {
        result = earnNameAndPoints(false, false, 0, 0, true);
        resetCurTrick();
    }
    InitTrickRailslideMode = railslideMode;
    InitTrickPressMode = pressMode;
    InitTrickIsPipe = isPipe;
    InitTrickIsFakie = isFakie;
    CurTrickAirSec = 0.0f;
    return result;
}

float cRiderMetrix::evAddCash(eRiderMetrixCashSource source, int amount)
{
    if (amount == 0)
    {
        return 0.0f;
    }
    if (SSXApp->getGame()->getReplay()->isPlayback())
    {
        return 0.0f;
    }
    cBERewardInterface* reward = static_cast<cBERewardInterface*>(cBE::getBE()->getInterface(kInt_Reward));
    reward->awardUserCash(Rider->getAIIndex(), amount);
    addHUDfx(kHFX_CashOrPointsAdded, amount, 0.7f, 0);
    switch (source)
    {
        case kCashSource_Collectible:
            addHUDfx(kHFX_EarnCollectible, amount, 1.5f, amount);
            break;
        case kCashSource_Points:
            addHUDfx(kHFX_EarnBonusCash, amount, 2.5f, 0);
            break;
        case kCashSource_TrickPoints:
            addHUDfx(kHFX_EarnTrickPointCash, amount, 2.5f, 0);
            break;
        case kCashSource_Combo:
            addHUDfx(kHFX_EarnComboCash, amount, 2.5f, NumCombos);
            break;
        case kCashSource_Mission:
            break;
    }
    return 0.0f;
}

float cRiderMetrix::evAutoResetSurface()
{
    addHUDfx(kHFX_WrongWay, "Wrong Way!", 1.5f, 0);
    return 0.0f;
}

// A danger level change is worth nothing (compare evAutoResetSurface).
float cRiderMetrix::evDangerLevelChange(int level)
{
    return 0.0f;
}

// PS2 only: no PSP counterpart sits between evDangerLevelChange and evMissionStart. Worth nothing.
float cRiderMetrix::evDangerFail()
{
    return 0.0f;
}

float cRiderMetrix::evMissionStart()
{
    addHUDfx(kHFX_MissionStart, 0, 1.0f, 0);
    return 0.0f;
}

float cRiderMetrix::evMissionSuccess(int points, int cash)
{
    addHUDfx(kHFX_MissionSuccess, points, 1.5f, 0);
    evAddCash(kCashSource_Mission, points);
    return 0.0f;
}

// Names the trick so far; a monster trick also earns its points.
void cRiderMetrix::earnName(bool isFakie, bool isPipe, int railslideMode, int pressMode)
{
    tTrickNameDef trick;
    if (buildTrickName(trick, isFakie, isPipe, railslideMode, pressMode))
    {
        int points = checkForMonsterTrick(trick);
        if (points > 0)
        {
            CurTrickPower += points * (1.0f / 10000.0f);
            addHUDfx(kHFX_EarnMonsterTrick, points, 1.5f, 0);
            cAudioInterface::bxAudio()->LandedMonsterCombo(Rider);
        }
        addTrick(&trick, addToHistory(&trick) > 0);
    }
}

// gRound180 in the PSP build; inlined on PS2. Rounds an angle in degrees to a half turn.
static inline int gRound180(int degrees)
{
    int rest = degrees % 180;
    if (rest < -90)
    {
        return degrees - rest - 180;
    }
    if (rest > 90)
    {
        return degrees - rest + 180;
    }
    return degrees - rest;
}

// Banks the trick in progress into the totals and shows its points; returns the boost it earns.
// Repeating a recent trick divides both.
float cRiderMetrix::earnNameAndPoints(bool isFakie, bool isPipe, int railslideMode, int pressMode, bool isTakeoff)
{
    removeHUDfx(kHFX_PotentialPoints);
    removeHUDfx(kHFX_PotentialBonusPoints);
    removeHUDfx(kHFX_TrickMultiplier);
    removeHUDfx(kHFX_EarnAirTimePoints);
    removeHUDfx(kHFX_EarnLongRailPoints);
    removeHUDfx(kHFX_EarnLongPressPoints);
    removeHUDfx(kHFX_EarnLongHandplantPoints);
    removeHUDfx(kHFX_EarnLongGrabPoints);
    if (SSXApp->getGame()->getAI()->isRaceFinished())
    {
        return 0.0f;
    }
    tTrickNameDef trick;
    bool named = buildTrickName(trick, isFakie, isPipe, railslideMode, pressMode);
    float boost = 0.0f;
    if (getCurTrickPoints() > 0)
    {
        int repeats = 0;
        if (named)
        {
            int monsterPoints = checkForMonsterTrick(trick);
            if (monsterPoints > 0)
            {
                CurTrickPower += monsterPoints * (1.0f / 10000.0f);
                addHUDfx(kHFX_EarnMonsterTrick, monsterPoints, 1.5f, 0);
                cAudioInterface::bxAudio()->LandedMonsterCombo(Rider);
            }
            repeats = addToHistory(&trick);
            addTrick(&trick, repeats > 0);
        }
        int divisor = repeats + 1;
        int trickPoints = getCurTrickPoints();
        int points = getCurTrickPointsWithMult();
        int level = calcTrickLevel(trickPoints);
        int stylePoints = getCurTrickStyleSubPoints();
        addToComboChain(trickPoints / divisor);
        boost = getCurTrickPower() / divisor;
        points /= divisor;
        points -= points % 10;
        Totals.TotalPoints += points + stylePoints;
        Totals.TotalStylePoints += stylePoints;
        Totals.NumTricksLanded++;
        Totals.TricksAtLevel[level]++;
        if (trickPoints > Totals.BestTrickPoints)
        {
            Totals.BestTrickPoints = trickPoints;
            Totals.BestTrick = trick;
        }
        int spin = gRound180(static_cast<int>(CurTrickSpinAng * (180.0f / EA::Math::kPi)));
        int flip = gRound180(static_cast<int>(CurTrickFlipAng * (180.0f / EA::Math::kPi)));
        Totals.SpinDegs += abs(spin);
        Totals.FlipDegs += abs(flip);
        Totals.GrabTime += CurTrickTotalGrabHoldSec;
        Totals.NumGrabs += CurTrickNumGrabs;
        Totals.NumHandplants += CurTrickNumHandplants;
        if (CurTrickNumUbers > 0)
        {
            cAudioInterface::bxAudio()->LandedUberTrick(Rider, CurTrickNumUbers, Totals.NumUberTricks);
        }
        Totals.NumUberTricks += CurTrickNumUbers;
        Totals.NumSuperUberTricks += CurTrickNumSuperUbers;
        Totals.NumUberGrindTricks += CurTrickNumUberGrinds;
        Totals.BiggestAirTime = ps2_max(CurTrickAirSec, Totals.BiggestAirTime);
        Totals.BiggestGrabTime = ps2_max(CurTrickMaxGrabHoldSec, Totals.BiggestGrabTime);
        Totals.BiggestRailDist = ps2_max(CurTrickRailslideDist, Totals.BiggestRailDist);
        Totals.BiggestHandplantTime = ps2_max(CurTrickHandplantHoldSec, Totals.BiggestHandplantTime);
        Totals.TotalPoints += CurTrickBonusPoints;
        int total = points + CurTrickBonusPoints + stylePoints;
        if (!gDoCashAward())
        {
            if (repeats > 0)
            {
                addHUDfx(kHFX_EarnRepeatPoints, total, 2.5f, level);
            }
            else
            {
                addHUDfx(kHFX_EarnPoints, total, 2.5f, level);
            }
            addHUDfx(kHFX_CashOrPointsAdded, total, 0.7f, 0);
        }
        else
        {
            evAddCash(kCashSource_TrickPoints, gPointsToCash(total));
        }
    }
    // A rail or press carries the combo on.
    if (!isTakeoff)
    {
        if (railslideMode || pressMode)
        {
            return boost;
        }
    }
    else if (CurTrickRailslideMode || CurTrickPressMode)
    {
        return boost;
    }
    if (CurTrickPower > 0.0f || ComboResetDelay < 0.0f)
    {
        delayComboChainReset(1.5f);
    }
    return boost;
}

// Shows what a wipeout or reset throws away; returns the trick points lost.
int cRiderMetrix::losePoints()
{
    int points = getCurTrickPoints();
    if (points > 0)
    {
        removeHUDfx(kHFX_PotentialPoints);
        addHUDfx(kHFX_LosePoints, points, 1.5f, 0);
    }
    if (ComboPoints > 0)
    {
        removeHUDfx(kHFX_PotentialComboPoints);
        addHUDfx(kHFX_LoseComboBonusPoints, ComboPoints, 1.5f, 0);
    }
    int bonus = CurTrickBonusPoints + getCurTrickStyleSubPoints();
    if (bonus > 0)
    {
        removeHUDfx(kHFX_PotentialBonusPoints);
        removeHUDfx(kHFX_EarnLongRailPoints);
        removeHUDfx(kHFX_EarnAirTimePoints);
        removeHUDfx(kHFX_EarnLongPressPoints);
        removeHUDfx(kHFX_EarnLongHandplantPoints);
        removeHUDfx(kHFX_EarnLongGrabPoints);
        addHUDfx(kHFX_LoseBonusPoints, bonus, 1.5f, 0);
    }
    removeHUDfx(kHFX_TrickMultiplier);
    return points;
}

// The special-trick id for each spin and flip count, off a kicker or in a pipe.
extern unsigned char gKickerSpecial[29][11];
extern unsigned char gWallSpecial[29][11];

// Packs the trick in progress into trick; returns false if there is nothing to name.
bool cRiderMetrix::buildTrickName(tTrickNameDef& trick, bool isFakie, bool isPipe, int railslideMode, int pressMode)
{
    MEM_fill(&trick, 0, sizeof(trick));
    if (CurTrickUberGrind)
    {
        trick.rail = InitTrickRailslideMode;
        trick.uberGrind = CurTrickUberGrind;
        if (railslideMode)
        {
            trick.land = 3;
        }
        return true;
    }
    if (InitTrickIsFakie)
    {
        CurTrickSpinAng = -CurTrickSpinAng;
    }
    if (CurTrickRailslideMode == 4)
    {
        CurTrickFlipAng = -CurTrickFlipAng;
    }
    int spinDegrees = gRound180(static_cast<int>(CurTrickSpinAng * (180.0f / EA::Math::kPi)));
    int flipDegrees = gRound180(static_cast<int>(CurTrickFlipAng * (180.0f / EA::Math::kPi)));
    int flips = abs(flipDegrees / 360);
    int spins = abs(spinDegrees / 180);
    if (CurTrickPressMode)
    {
        if (spins >= 2)
        {
            int press;
            if (spins < 12)
            {
                press = 13;
                if (spins >= 6)
                {
                    press = 14;
                }
            }
            else
            {
                press = 15;
            }
            trick.press = press;
        }
        else if (spins == 1 && CurTrickPressSec >= 3.0f)
        {
            if (CurTrickPressMode == spins)
            {
                trick.press = CurTrickPressSec < 12.0f
                    ? (CurTrickPressSec < 9.0f ? (CurTrickPressSec >= 6.0f ? 7 : 5) : 9)
                    : 11;
            }
            else
            {
                trick.press = CurTrickPressSec < 12.0f
                    ? (CurTrickPressSec < 9.0f ? (CurTrickPressSec >= 6.0f ? 8 : 6) : 10)
                    : 12;
            }
        }
        else
        {
            if (CurTrickPressMode == 1)
            {
                trick.press = CurTrickRailslideMode ? 3 : 1;
            }
            else
            {
                trick.press = CurTrickRailslideMode == 0 ? 2 : 4;
            }
            trick.railSpin = spins < 11 ? spins : 10;
        }
        return true;
    }
    if (CurTrickRailslideMode)
    {
        if (CurTrickRailslideDist <= 50.0f)
        {
            trick.rail = 5;
        }
        else
        {
            trick.rail = CurTrickRailslideMode;
            trick.railSpin = spins < 11 ? spins : 10;
            if (Rider->IsGoofyStance)
            {
                if (CurTrickRailslideMode == 1)
                {
                    trick.rail = 2;
                }
                else if (CurTrickRailslideMode == 2)
                {
                    trick.rail = 1;
                }
            }
        }
        return true;
    }
    // Each corkscrew is a flip with three half turns of spin.
    int spinIndex = spins;
    int flipIndex = flips;
    int corks = 0;
    while (flips > 0 && spins >= 3)
    {
        flips--;
        spins -= 3;
        corks++;
    }
    flips = flipIndex;
    spins = spinIndex;
    if (spinDegrees > 0 || spins >= 15)
    {
        spinIndex = spins + 14;
    }
    if (flipDegrees < 0 || flips >= 6)
    {
        flipIndex = flips + 5;
    }
    int numGrabs;
    for (numGrabs = 0; numGrabs < 3 && CurTrickGrabList[numGrabs] != 0; numGrabs++)
    {
    }
    if (InitTrickPressMode == 1)
    {
        trick.takeoff = 5;
    }
    else if (InitTrickPressMode == 2)
    {
        trick.takeoff = 6;
    }
    else if (InitTrickRailslideMode)
    {
        if (InitTrickIsFakie)
        {
            trick.takeoff = 3;
        }
        else
        {
            trick.takeoff = 2;
        }
    }
    else if (InitTrickIsLateSpin)
    {
        trick.takeoff = 4;
    }
    else if (InitTrickIsFakie)
    {
        trick.takeoff = 1;
    }
    if (spinIndex < 29 && flipIndex < 11)
    {
        if (InitTrickIsPipe && isPipe)
        {
            trick.special = gWallSpecial[spinIndex][flipIndex];
        }
        else
        {
            trick.special = gKickerSpecial[spinIndex][flipIndex];
        }
    }
    else
    {
        MEM_fill(&trick, 0, sizeof(trick));
        trick.special = 1;
        return true;
    }
    if (!trick.special)
    {
        if (spins > 0)
        {
            if (spinDegrees > 0)
            {
                trick.orient = 2;
            }
            else
            {
                trick.orient = 1;
            }
        }
        if (!flips)
        {
            trick.spin = spins;
        }
        trick.reps = flips;
        if (flips > 0)
        {
            if (corks > 0 && corks == flips)
            {
                if (CurTrickFlipAng > 0.0f)
                {
                    trick.flip = 4;
                }
                else
                {
                    trick.flip = 3;
                }
            }
            else
            {
                if (CurTrickFlipAng > 0.0f)
                {
                    trick.flip = 1;
                }
                else
                {
                    trick.flip = 2;
                }
            }
        }
    }
    if (flips > 0 && spins != flips * 3 && spins < 15)
    {
        trick.postSpin = spins;
    }
    if (pressMode == 1)
    {
        trick.land = 4;
    }
    else if (pressMode == 2)
    {
        trick.land = 5;
    }
    else if (railslideMode)
    {
        trick.land = 3;
    }
    else if (!trick.special && (!corks || trick.postSpin))
    {
        if (isFakie && !InitTrickIsFakie)
        {
            trick.land = 2;
        }
        else if (!spins && !flips && numGrabs > 0)
        {
            trick.land = 1;
        }
    }
    if (numGrabs > 0)
    {
        trick.grab = CurTrickGrabList[0];
        if (numGrabs > 1)
        {
            trick.toLate = 1;
            if (numGrabs == 2)
            {
                trick.lateGrab = CurTrickGrabList[1];
            }
            else
            {
                trick.lateGrab = 1;
            }
        }
    }
    if (CurTrickHandplant)
    {
        trick.handplant = CurTrickHandplant;
    }
    return flips > 0 || spins > 0 || numGrabs > 0 || CurTrickHandplant;
}

// A trick that is a monster trick is renamed to it; returns its points, or 0.
int cRiderMetrix::checkForMonsterTrick(tTrickNameDef& trick)
{
    for (int i = 0; i < 24; i++)
    {
        if (trick.orient == gMonsterComboTable[i].orient && trick.spin == gMonsterComboTable[i].spin
            && trick.reps == gMonsterComboTable[i].reps && trick.flip == gMonsterComboTable[i].flip
            && trick.postSpin == gMonsterComboTable[i].postSpin && trick.grab == gMonsterComboTable[i].grab
            && trick.lateGrab == gMonsterComboTable[i].lateGrab)
        {
            MEM_fill(&trick, 0, sizeof(trick));
            trick.monster = gMonsterComboTable[i].monster;
            return gMonsterComboTable[i].points;
        }
    }
    return 0;
}

} // namespace ssx::online::ssx3::game
