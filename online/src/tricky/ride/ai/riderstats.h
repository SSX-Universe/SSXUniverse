// Copied from SSX Tricky's decomp (ai/riderstats.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_RIDERSTATS_H
#define RIDE_AI_RIDERSTATS_H

#include "riding.h"
#include "ai/trickname.h"

namespace ssx::online::tricky::ride {
// Descriptive file name (the real one isn't known).

// Descriptive names: what a rider is to one of the players, as the rider's record keeps it; 3 is the player's own record.
enum tResultRelation { RESULT_RELATION_NEUTRAL, RESULT_RELATION_FRIEND, RESULT_RELATION_RIVAL, RESULT_RELATION_SELF };

// What a rider has done in the race: kept in cRiderMetrix while it runs, then in the results. Size 0xBC. The names are SSX
// 3's, but for those marked.
struct tRiderStats {
    /* 0x00 */ int SpinDegs; // shown divided by 180
    /* 0x04 */ int FlipDegs; // shown divided by 360
    /* 0x08 */ int NumGrabs;
    /* 0x0C */ int NumRails;
    /* 0x10 */ int NumTricksLanded;
    /* 0x14 */ int NumUberTricks;
    /* 0x18 */ int NumResets;
    /* 0x1C */ int NumWipeouts;
    // Descriptive names, up to Multipliers5: the points of the icons on the course, and how many of each icon.
    /* 0x20 */ int AwardPoints;
    /* 0x24 */ int Awards500;
    /* 0x28 */ int Awards2000;
    /* 0x2C */ int Awards5000;
    /* 0x30 */ int TimeBonuses1; // of one second
    /* 0x34 */ int TimeBonuses5;
    /* 0x38 */ int TimeBonuses10;
    /* 0x3C */ int Multipliers2; // of twice the points
    /* 0x40 */ int Multipliers3;
    /* 0x44 */ int Multipliers5;
    /* 0x48 */ int NumFrags;
    /* 0x4C */ int NumDeaths;
    /* 0x50 */ float AirTime; // seconds
    /* 0x54 */ float GrabTime;
    /* 0x58 */ float RailTime; // descriptive name
    /* 0x5C */ float BiggestAirTime;
    /* 0x60 */ float BiggestGrabTime;
    /* 0x64 */ float BiggestRailTime; // descriptive name
    /* 0x68 */ float SumSpeedKmh; // descriptive name; divided by SumTick it is the average speed
    /* 0x6C */ float SumTick;
    /* 0x70 */ int BestTrickPoints;
    /* 0x74 */ tTrickNameDef BestTrick; // the trick that scored BestTrickPoints
    /* 0x7C */ int TotalPoints;
    /* 0x80 */ int NumCombos; // the tricks in a row, as long as each lands on a rail or starts from one
    /* 0x84 */ int TricksAtLevel[6]; // by the level of their points (getScoreColour)
    // Descriptive names from here on. They are filled in when the riders are ranked.
    /* 0x9C */ tResultRelation Relations[2]; // one per player
    /* 0xA4 */ int AngerBefore[2]; // per player
    /* 0xAC */ int AngerAfter[2];
    /* 0xB4 */ int AttackPoints[2]; // one per player
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_RIDERSTATS_H */
