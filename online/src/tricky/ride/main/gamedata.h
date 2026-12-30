// Copied from SSX Tricky's decomp (main/gamedata.h, with what it needs of main/raceopening.h): changed only to run in SSX Online (// ONLINE:); what a race asks of it.
#ifndef RIDE_MAIN_GAMEDATA_H
#define RIDE_MAIN_GAMEDATA_H

#include "riding.h"
#include "ai/riderstats.h"

namespace ssx::online::tricky::ride {
// Descriptive names, both. A rider's number is an index into gRiderRecords, which has the names; RIDER_COUNT also stands for
// none.
// The constants of tEntryValue aren't known; those here only give the range of the values that occur.
// Descriptive names: what a rider is to another one. Each has one friend and one rival.
enum tRelation { RELATION_NEUTRAL, RELATION_FRIEND, RELATION_RIVAL };
typedef int tEntryValue; // ONLINE: only the trick set is one here

enum { kMaxRiders = 132 }; // descriptive name: the most riders a race has

// Descriptive names: how a rider gets on with another one of the race (cAggressionManager's tAggressionRelation).
struct tOpinion {
    /* 0x0 */ signed char Anger; // 0 to 100
    /* 0x1 */ unsigned char MaxAnger;
    /* 0x2 */ unsigned int AngerLimit : 8;
    /* 0x3 */ unsigned char Relation; // a tRelation
};

// The three kinds of board. The names are those of EA's texts for them (kCharBoardBX, ..Freestyle, ..Alpine).
enum tBoardKind {
    kBoard_BX = 0,
    kBoard_Freestyle = 1,
    kBoard_Alpine = 2,
};

// The indices of tRosterEntry::Stats. Acceleration, Braking, Collision, Edging, Landing, Speed, Spin and Trick are SSX
// 3's words (cBEStatInterface's getters, which the same functions call); the others are descriptive. Nothing uses 1 and
// 14. kStatAttributes makes the four stats the player sees of them. Each is 0 to 255, and the code that uses one turns
// it into a factor: ability * range / 255 + the least.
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

// An entry of the roster: 0x84 bytes at 0x27E0.
// Descriptive name: One rider of the race as they were set up.
class tRosterEntry {
public:
    // Descriptive name: the rider the entry is for.
    tRiderId getRider() const { return Rider; }

    /* 0x00 */ int Index; // descriptive name: its place in the roster, -1 when unused
    /* 0x04 */ char Name[0xA]; // descriptive name
    // Descriptive name: the rider's sixteen abilities, 0 to 255.
    /* 0x0E */ unsigned char Stats[kNumAbilities];
    // Descriptive name: The rider's weight, from which getMass works out the mass.
    /* 0x1E */ unsigned char Weight;
    // Descriptive name: what the rider thinks of each of the riders at the start.
    /* 0x20 */ tOpinion Opinions[kMaxRiders];
    // Descriptive name: Which rider it is.
    /* 0x38 */ tRiderId Rider;
    /* 0x3C */ tRiderId AnimRider;
    // Descriptive name: rides with the right foot in front, so starts with IsRidingFakie set.
    /* 0x40 */ bool IsGoofy;
    // Descriptive name: The kind of the rider's board.
    /* 0x44 */ tBoardKind BoardKind;
    // Which of its files each of these is loaded from.
    /* 0x48 */ tEntryValue BoardTexture;
    /* 0x4C */ tEntryValue SuitTexture;
    /* 0x50 */ tEntryValue BodyModel;
    /* 0x54 */ tEntryValue HeadTexture;
    /* 0x58 */ tEntryValue HeadModel;
    // Descriptive name: which of the sets of trick inputs in kTrickInputs the rider uses.
    /* 0x5C */ tEntryValue TrickSet;
    // Descriptive name: The scale the rider's model and spheres are drawn and tested with.
    /* 0x60 */ float Scale;
    // Descriptive name: The number of the rider's voice for the speech.
    /* 0x64 */ unsigned char Speaker;
    // Descriptive name: The id of the player's slot, negative for a computer rider.
    /* 0x65 */ signed char SlotId;
    /* 0x66 */ signed char Unknown66; // this and the next are always -1; only func_0011CAC0 of cBoarder asks for it
    /* 0x67 */ signed char Unknown67; // see above
    /* 0x68 */ signed char Slot; // descriptive name: the number of the player's slot, -1 for none
    // Descriptive name: the number of the button map file the player's pad is set up from.
    /* 0x6C */ int PadConfig;
    // Descriptive name: What the boost power bar holds at the start of the race.
    /* 0x70 */ float StartBoost;
    // Descriptive name: the player's rank, 0 to 9. getTrickGrade picks its thresholds by it.
    /* 0x74 */ int Rank;
    /* 0x78 */ bool WalksWithoutBoard;
    /* 0x7C */ bool Unknown7C; // copied from gUnusedRiderFlag, which nothing sets; nothing reads it
    /* 0x80 */ tEntryValue CheatCharacter;
};

enum { kNumStats = 4, kNumBoards = 12, kNumTrickBookPages = 6 };

// An entry of the table at 0x331EA8 (0x38 bytes).
// Descriptive name: A rider's fixed data: name, abilities and weight.
class tRiderRecord {
public:
    /* 0x00 */ tRiderId Rider;
    /* 0x04 */ const char* Name; // the rider's name
    /* 0x08 */ const char* Prefix;
    /* 0x0C */ unsigned char Stats[kNumAbilities]; // averaged into the four stats (averageStats)
    /* 0x1C */ unsigned char StatScale[kNumStats];
    /* 0x20 */ unsigned char Weight;
    /* 0x24 */ float Scale;
    /* 0x28 */ bool IsGoofy;
    /* 0x2C */ int TrickSet;
    /* 0x30 */ tEntryValue Unknown30; // the number of the rider up to Elise, 7 for all after her; copied to tRiderSetup
    /* 0x34 */ unsigned char Speaker;
};

// Descriptive name: One line of a course's table of records.
class tRecordEntry {
public:
    // Descriptive name: the name of the player who holds the record.
    /* 0x00 */ char Name[0xC];
    // Descriptive name: the rider the record was made with.
    /* 0x0C */ int Rider;
    // Descriptive name: The record itself: a time or a number of points.
    /* 0x10 */ int Value;
};
// Descriptive name: A course's table of five records of one kind.
class tRecordTable {
public:
    /* 0x00 */ tRecordEntry Entries[5];
    /* 0x64 */ int Count;
    /* 0x68 */ int HighestIsBest;
    /* 0x6C */ bool AreTimes; // the values are times
};

// Descriptive name: the trick book of a rider: 30 tricks on six pages of five. Each complete page opens something.
class tTrickBook {
public:
    // Descriptive name: whether a trick of the book is done.
    int isDone(int trick);
    // Descriptive name: whether every trick of a page is done.
    int isPageComplete(int page);
    // Descriptive name: how many tricks of a page are done.
    int countDoneOnPage(int page);
    // Descriptive name: the first page that isn't complete.
    int countCompletePages();
    // Descriptive name: the first trick that isn't done, -1 if all are.
    int getFirstNotDone();

    /* 0x0 */ int Rider;
    /* 0x4 */ int Unknown04; // a bit for each trick, too: isDone tests both, but nothing sets one here
    /* 0x8 */ int Done; // a bit for each trick
    /* 0xC */ int IsComplete; // set once the prize for the whole book has been given
};

// Descriptive names: the venues, after the records of gVenueRecords they index.
enum tVenue {
    kVenueNone = -1,
    kVenueGaribaldi = 0,
    kVenueSnowdream = 1,
    kVenueElysiumAlps = 2,
    kVenueMesablanca = 3,
    kVenueMerquryCity = 4,
    kVenueAlohaIceJam = 5,
    kVenuePipedream = 6,
    kVenueUntracked = 7,
    kVenueTokyoMegaplex = 8,
    kVenueBigAirDome = 9,
    kVenueTrickTutorial = 10,
    kVenueAlaska = 11,
    kVenueFe = 12
};

// The game's modes. The names are from the game's own table, kGameModeNames (fe/fe3dstate.cpp), only their spelling is
// ours. Nothing in the game reads the table, but what the code does for each mode fits its name there, such as the
// pictures of getModePictureName. An enum for the same reason as tVenue; the enum's own name is descriptive.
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

// Descriptive names, after EA's texts for the three entries (kFEHelp_Easy and on).
enum tDifficulty {
    kDifficultyEasy = 0,
    kDifficultyMedium = 1,
    kDifficultyHard = 2,
};

// The heats of a circuit race, after the game's titles for them (kOvNextRaceQuarterFinal and on).
enum tHeat {
    kHeat_QuarterFinal = 0,
    kHeat_SemiFinal = 1,
    kHeat_Final = 2,
    kHeat_None = 3 // a single event
};

// Descriptive name: Who takes part in a race, and its settings.
class tRaceRoster {
public:
    // Descriptive names.
    int getCourse() const { return Course; }
    int getMode() const { return Mode; }
    // Descriptive name.
    int getCount() const { return Count; }

    /* 0x000 */ int Count; // the number of entries
    /* 0x004 */ tRosterEntry Entries[kMaxRiders];
    // Descriptive name: the course the event is on, an index into gVenueRecords.
    /* 0x31C */ tVenue Course;
    // Descriptive name: the game mode.
    /* 0x320 */ tGameMode Mode;
    // Descriptive name: A seed for the random numbers, chosen when the race is set up.
    /* 0x324 */ int RandomSeed;
    /* 0x328 */ int AIRandomSeed; // another
    /* ONLINE */ int Laps = 0; // ridden after the first line is crossed, 0 on a course without laps
    // Descriptive name: The first time in the course's records when the race is loaded, which the race's times are
    // compared with.
    /* 0x32C */ int TimeToBeat;
    /* 0x330 */ int HeatAndCourse; // the tHeat in the low 16 bits, the place of the course in the circuit in the high ones
    // Descriptive name: the checksum of the roster, taken with this word zero.
    /* 0x334 */ int Checksum;
    // Descriptive name: the difficulty chosen for a race, 0 to 2.
    /* 0x338 */ int Difficulty;
};

// descriptive name
struct tBoardInfo {
    /* 0x00 */ const char* Name; // the board's name
    /* 0x04 */ int Index; // its index among the rider's boards
    /* 0x08 */ tBoardKind Kind; // which of the three tables of kTrickInputs the board uses
    /* 0x0C */ int PointsToOpen;
    /* 0x10 */ unsigned char Bonuses[kNumStats]; // for each stat
};

// Descriptive name: One record per rider, indexed by the rider's number.
extern tRiderRecord gRiderRecords[];
// Descriptive name: The board records, by rider and board ([][12]).
extern tBoardInfo gBoardInfo[][kNumBoards];

// Descriptive name: a rider's record.
inline const tRiderRecord& riderRecord(int rider)
{
    return gRiderRecords[rider];
}

// Descriptive name: the record of one of a rider's boards.
inline const tBoardInfo& riderBoard(int rider, int board)
{
    return gBoardInfo[rider][board];
}

// Descriptive name: which page of the book a trick is on.
int getPage(int trick);
int getPageSize(int page);
// Descriptive name: the first trick of a page of the book.
int getFirstOfPage(int page);

// Descriptive names: the three record lists of a course (tCourseRecords).
enum tRecordList {
    kRecordList_Race,
    kRecordList_Showoff,
    kRecordList_TimedRace
};

// Descriptive name: The game's options, players, roster and results. ONLINE: the race's roster, and of the rest what riding
// asks: there are no saved players here, so nobody has a trick book, and nothing is a new record until the event is over.
class cGameData {
public:
    tRaceRoster* getRoster() { return &Roster; }
    int findSlot(int id) { return id; }
    tTrickBook* getTrickBook(int id) { return &Book; }
    int* getNewTricks(int id) { return &NewTricks; }
    tRecordTable* getRecords(int list, int course = 0) { return &Records; }
    bool hasLastOutfit(int id) { return false; }
    // ONLINE: fills an entry as cRosterFiller::setupPlayer and setupComputer do (main/riderstats.cpp).
    void setupEntry(int index, int rider, int board, bool isGoofy, float amount, bool isPlayer, bool levelBoards);
    void setupCheatCharacter(int index);

    tRaceRoster Roster = {};
    tTrickBook Book = { 0, 0, 0x3FFFFFFF, 1 }; // every trick is done, so none is new
    int NewTricks = 0;
    tRecordTable Records = {};
};

// Descriptive name: A course's fixed data: its name and its files.
class tVenueRecord {
public:
    /* 0x00 */ int Venue; // the id cModelNameList finds the model by
    /* 0x04 */ const char* Name; // the name the venue screen shows
    /* 0x08 */ const char* CapitalName;
    /* 0x0C */ int ShowoffTime; // descriptive name: the time a showoff starts with, in hundredths of a second
    /* 0x10 */ const char* ShortName; // a string read by setTitleString
    /* 0x14 */ const char* ModelFile; // the model's file name
    /* 0x18 */ int Unknown18; // 5 for every course, 0 for the front end; nothing reads it
};

extern tVenueRecord gVenueRecords[];

} // namespace ssx::online::tricky::ride

#endif /* RIDE_MAIN_GAMEDATA_H */
