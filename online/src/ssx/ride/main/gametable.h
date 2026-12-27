// Copied from SSX (2000)'s decomp (main/gametable.h): changed only to run in SSX Online (// ONLINE:); what a race asks of the game's table.
#ifndef RIDE1_MAIN_GAMETABLE_H
#define RIDE1_MAIN_GAMETABLE_H

#include "riding.h"

namespace ssx::online::ssx1::ride {
// The riders, by their place in gRiderRecords (descriptive names, from the records). An enum: retail loads a rider's
// number ahead of earlier stores to ints (raiseStat and lowerStat of cGameData, tRaceRider's constructor).
enum tGameRider {
    kRiderNone = -1,
    kRiderHiro = 0,
    kRiderKaori = 1,
    kRiderJurgen = 2,
    kRiderMac = 3,
    kRiderMoby = 4,
    kRiderZoe = 5,
    kRiderJP = 6,
    kRiderElise = 7,
    kRiderLuther = 8,
    kRiderAnton = 9,
    kRiderClaude = 10,
    kRiderMoses = 11,
    kRiderGuy = 12,
    kRiderSpike = 13,
    kRiderMike = 14,
    kRiderRon = 15,
    kRiderTroy = 16,
    kRiderWilly = 17,
    kRiderPolly = 18,
    kRiderMacy = 19,
    kRiderMolly = 20,
    kRiderChase = 21,
    kRiderSaskia = 22,
    kRiderRuby = 23
};

enum tRiderStance { kStanceRegular, kStanceGoofy };
// The kinds of board (SSX Tricky's names; those of the boards in gBoardInfo tell the same).
enum tBoardKind { kBoard_BX = 0, kBoard_Freestyle = 1, kBoard_Alpine = 2 };
enum tTrickInputs { kTrickInputs0 }; // the table of kTrickInputs a rider's tricks use
enum tRiderModel {
    kRiderModelNone = -1,
    // The heads (HeadModelId; descriptive names): each rider has two.
    kHead_Hiro = 0,
    kHead_Kaori = 1,
    kHead_Jurgen = 2,
    kHead_Mac = 3,
    kHead_Moby = 4,
    kHead_Zoe = 5,
    kHead_JP = 6,
    kHead_Elise = 7,
    kHead_Hiro2 = 8,
    kHead_Kaori2 = 9,
    kHead_Jurgen2 = 10,
    kHead_Mac2 = 11,
    kHead_Moby2 = 12,
    kHead_Zoe2 = 13,
    kHead_JP2 = 14,
    kHead_Elise2 = 15
};

// The riders' blood types, after the texts of the rider's details (kBloodTypeNames in fe/fe3dtrackselectscreen).
enum tBloodType {
    kBloodType_APlus = 0,
    kBloodType_BPlus = 1,
    kBloodType_ABPlus = 2,
    kBloodType_OPlus = 3,
    kBloodType_AMinus = 4,
    kBloodType_BMinus = 5,
    kBloodType_ABMinus = 6,
    kBloodType_OMinus = 7
};

// The indices of tRosterEntry::Stats (SSX Tricky's names; the same formulas read the same ones here). Each is 0 to
// 255, and
// the code that uses one turns it into a factor: ability * range / 255 + the least.
enum tRiderAbility {
    kAbility_Acceleration = 0, // the pull to a surface's own speed, and less friction
    kAbility_AirAdjust = 2, // how fast the rider shifts in the air
    kAbility_Braking = 3, // the friction of the brake
    kAbility_Collision = 4, // the mass and the force of a punch
    kAbility_Edging = 5, // how hard an edge digs in
    kAbility_GrabSpeed = 6, // how fast the hand gets to the board
    kAbility_GateStart = 7, // the rocking in the gate and the start from it
    kAbility_Landing = 8, // how steep a landing may be
    kAbility_JumpPop = 9, // how high a jump goes
    kAbility_Prewind = 10, // how fast the prewind goes
    kAbility_Speed = 11, // less friction at high speed
    kAbility_Spin = 12, // how fast spins and flips are
    kAbility_BoostKeep = 13, // how slowly the boost runs out
    kAbility_Trick = 15, // the boost a trick earns; how often a computer rider does one
    kNumAbilities = 16
};

// The four stats that the menus show of them, each the average of some (kStatAverages). Descriptive names, from the texts
// beside the bars.
enum tShownStat { kStat_Edging = 0, kStat_Speed = 1, kStat_Stability = 2, kStat_Tricks = 3, kNumStats = 4 };

// One of the six riders of a race as they were set up (0x68 bytes at 0x127C). SSX Tricky's class and names; its later
// members differ. The enums are because retail's stores of these members don't wait for loads of ints
// (setupRacePlayer).
class tRosterEntry {
public:
    /* 0x00 */ int Index; // its place in the roster, -1 when unused
    /* 0x04 */ char Name[0xA];
    /* 0x0E */ unsigned char Stats[kNumAbilities]; // 0 to 255
    /* 0x1E */ unsigned char Unknown1E; // of the rider's record, 0 for all; nothing reads it
    /* 0x1F */ unsigned char Height; // in centimetres; nothing reads it; descriptive name
    /* 0x20 */ unsigned char Weight; // in kilograms: cBoarder::getMass
    /* 0x24 */ int RiderRecord; // the rider's place in gRiderRecords, a tGameRider; descriptive name
    /* 0x28 */ tRiderStance Goofy; // which foot is in front, IsRidingFakie at the start; descriptive name
    /* 0x2C */ tBoardKind BoardKind;
    // ONLINE: without the files it is loaded from, but for the head, which says whose hair moves how.
    int HeadModelId;
    /* 0x44 */ tTrickInputs TrickSet; // the rider's row of kTrickInputs, and which of the eight's finish clips are used
    /* 0x48 */ float Scale; // the rider's model and spheres are drawn and tested with it
    /* 0x4C */ unsigned char Speaker; // the number of the rider's voice for the speech, 0 for none of the eight
    /* 0x54 */ signed char Rider; // the player's slot, -1 for a computer rider (SSX Tricky's Slot)
    /* 0x55 */ signed char Unknown55; // this and the next are always -1; only cBoarder asks for it
    /* 0x56 */ signed char Unknown56; // see above
    /* 0x5C */ float StartBoost; // what the boost power bar holds at the start of the race
    /* 0x60 */ tBool WalksWithoutBoard;
};

// Descriptive names: the courses, by their place in gVenueRecords (Tricky's enum, with this game's order: the texts of
// the course screen tell the same). An enum, as retail's stores of one move past stores of ints
// (cSelectNextVenueOverlay).
enum tVenue {
    kVenueNone = -1,
    kVenueSnowdream = 0,
    kVenueMesablanca = 1,
    kVenueRamstein = 2, // cut: it has a record, but no files on the disc
    kVenuePipedream = 3,
    kVenueTokyoMegaplex = 4,
    kVenueElysiumAlps = 5,
    kVenueAlohaIceJam = 6,
    kVenueBigAirDome = 7, // cut too: no menu has it
    kVenueMerquryCity = 8,
    kVenueUntracked = 9,
    kVenueWarmUp = 10 // the lessons' course
};

// The game's modes. The names are SSX Tricky's, from its own table of them; this game has no table, but the results'
// titles (getResultsTitle in ui/overlayman.cpp) name the same modes by the same numbers: single event for 2 and 8,
// knockdown for 0, showoff for 3 and 5, freeride for 1, the lessons for 6 and the circuit's rounds for 4. 7 and 9 are
// Tricky's alone. An enum for the same reason as tVenue; each has a mask of venues.
enum tGameMode {
    kGameModePracticeKnockdown = 0,
    kGameModePracticeFreeride = 1,
    kGameModePracticeRace = 2,
    kGameModePracticeShowoff = 3,
    kGameModeCircuitRace = 4,
    kGameModeCircuitShowoff = 5,
    kGameModeLesson = 6,
    kGameModePracticeTimedRace = 7,
    kGameModeDemo = 8,
    kGameModeTest = 9
};

// Descriptive names, from the texts of the difficulty screen (0x1DB to 0x1DD).
enum tDifficulty { kDifficulty_SemiPro = 0, kDifficulty_Pro = 1, kDifficulty_SuperPro = 2 };

// The part of the table from 0x1278, gRoster by its own symbol (0x290 bytes: the replay saves it as one
// block): the race being set up. SSX Tricky's tRaceRoster; the second name of a member is the one Tricky's
// offsets give it, which src/ai still uses.
struct tRaceRoster {
    // Descriptive names.
    int getCourse() const { return Track; }
    int getTrack() const { return Track; }
    int getMode() const { return Mode; }

    int Laps; // ONLINE: of the course, 1 for one that is ridden down once
    /* 0x000 */ int NumPlayers;
    /* 0x004 */ tRosterEntry Players[kMaxRiders];
    /* 0x274 */ tVenue Track;
    /* 0x278 */ tGameMode Mode;
    /* 0x27C */ int RandomSeed; // SSX Tricky's name
    /* 0x280 */ int AIRandomSeed; // SSX Tricky's name
    // The heat in the low half, the course's place in the circuit in the high one (SSX Tricky's name)
    /* 0x284 */ int HeatAndCourse;
    /* 0x288 */ int CheckSum; // of all this, with 0 here, in a saved replay
    /* 0x28C */ int Difficulty; // a tDifficulty (SSX Tricky's name)
};

// A rider's statistics of a race (0x74 bytes): cRiderMetrix keeps them from its 0x60 on. Descriptive names,
// from the text that the result screens show beside each; those from 0x1C to 0x40 and 0x64 are SSX Tricky's, from the
// members of cRiderMetrix (ai/ridermetrix.cpp counts them).
struct tRiderResult {
    /* 0x00 */ int SpinDegrees; // shown divided by 180
    /* 0x04 */ int FlipDegrees; // shown divided by 360
    /* 0x08 */ int NumGrabs;
    /* 0x0C */ int NumRails;
    /* 0x10 */ int TricksLanded;
    /* 0x14 */ int Resets;
    /* 0x18 */ int Wipeouts;
    /* 0x1C */ int AwardPoints; // the points of the icons on the course, and how many of each icon
    /* 0x20 */ int Awards500;
    /* 0x24 */ int Awards2000;
    /* 0x28 */ int Awards5000;
    /* 0x2C */ int TimeBonuses1; // of one second
    /* 0x30 */ int TimeBonuses5;
    /* 0x34 */ int TimeBonuses10;
    /* 0x38 */ int Multipliers2; // of twice the points
    /* 0x3C */ int Multipliers3;
    /* 0x40 */ int Multipliers5;
    /* 0x44 */ int Hits; // riders knocked down (evFrag), and times knocked down
    /* 0x48 */ int Falls;
    /* 0x4C */ float AirTime; // times in seconds
    /* 0x50 */ float GrabTime;
    /* 0x54 */ float RailTime;
    /* 0x58 */ float LongestAir;
    /* 0x5C */ float SpeedSum; // divided by SpeedCount: the average speed shown
    /* 0x60 */ float SpeedCount;
    /* 0x64 */ int BestTrickPoints; // what the trick below scored
    /* 0x68 */ char TrickName[8]; // a tTrickNameDef: what gGenTrickName spells
    /* 0x70 */ int Score;
};

// The entries of gRiderRecords (0x3C bytes each): the riders (SSX Tricky's tRiderRecord and its names).
struct tRiderDef {
    /* 0x00 */ tGameRider Rider;
    /* 0x04 */ const char* Name; // the rider's name
    /* 0x08 */ unsigned char Stats[kNumAbilities]; // up to 100
    /* 0x18 */ unsigned char StatScale[4]; // the most of each shown stat
    /* 0x1C */ unsigned char Unknown1C; // 0 for all
    /* 0x1D */ unsigned char Height; // in centimetres; descriptive name
    /* 0x1E */ unsigned char Weight; // in kilograms
    /* 0x20 */ float Scale;
    /* 0x24 */ tRiderStance Stance;
    /* 0x28 */ tBoardKind BoardKind; // of the riders nobody plays; the eight's comes from the board they ride
    /* 0x2C */ int BoardTextureId; // likewise
    /* 0x30 */ tTrickInputs TrickSet;
    /* 0x34 */ tBloodType BloodType; // O- for the riders nobody plays; descriptive name
    /* 0x38 */ unsigned char Speaker;
};

// gBoardInfo: the eleven boards each rider can have (0xDC bytes a rider; SSX Tricky's tBoardInfo).
struct tBoardInfo {
    /* 0x00 */ const char* Name; // the board's name
    /* 0x04 */ int Index; // its index among the rider's boards
    /* 0x08 */ int Kind; // a tBoardKind: which of the three tables of kTrickInputs the board uses
    /* 0x0C */ int PointsToOpen;
    /* 0x10 */ unsigned char Bonuses[4]; // for each stat
};

struct tRiderBoards {
    /* 0x00 */ tBoardInfo Boards[11];
};

// The courses (SSX Tricky's class; descriptive names).
struct tVenueRecord {
    /* 0x00 */ int Id; // a tVenue: the id cModelNameList finds the model by
    /* 0x04 */ const char* Name;
    /* 0x08 */ const char* CapitalName;
    /* 0x0C */ int ShowoffTime; // the time a showoff starts with, in hundredths
    /* 0x10 */ const char* ShortName;
    /* 0x14 */ const char* ModelFile;
};

// ONLINE: which abilities a stat averages (main/riderstats.cpp).
struct tStatAbilities {
    int Count;
    tRiderAbility Abilities[3];
};

extern tRiderDef gRiderRecords[24];
extern tRiderBoards gBoardInfo[24];
extern tVenueRecord gVenueRecords[11];
// The fifteen grabs of a rider (kIS_...), by trick set and board kind, in the order of cPlayer::setInput's buttons.
extern int kTrickInputs[8][3][15];

class cGameData {
public:
    // defined in main/riderstats
    // ONLINE: a rider's place in the roster, set up as for a player (with one of the rider's boards) or for the computer. rise is
    // how much of the way to 100 a player's stats have been raised, 0 to 1.
    // ONLINE: with levelBoards, their board is as good as the best of theirs of its kind.
    void setupRacePlayer(int index, const tRiderDef* rider, int board, float rise, bool levelBoards);
    void setupRacePlayer(int index, const tRiderDef* rider);
    void averageStats(unsigned char* out, const unsigned char* values);
    tRaceRoster* getRoster() { return &Roster; }

    tRaceRoster Roster = {};
    int IsMetric = 1;
};
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_MAIN_GAMETABLE_H */
