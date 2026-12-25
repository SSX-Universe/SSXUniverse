// Copied from SSX Tricky's decomp (ai/aggressionmanager.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "main/gamedata.h"
#include "ai/aggressionmanager.h"
#include "ai/boarderhandler.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
// Descriptive name: how one rider gets on with another: the annoyance that leads to anger, the anger at the start and
// the most it can get to (0 to 100), and the relation.
#define SET_RELATION(rider, other, angerLimit, startAnger, maxAnger, relation) \
    Relations[rider][other].AngerLimit = angerLimit;                           \
    Relations[rider][other].StartAnger = startAnger;                           \
    Relations[rider][other].MaxAnger = maxAnger;                               \
    Relations[rider][other].Relation = relation

void cAggressionManager::initRelations()
{
    for (int rider = 0; rider < RIDER_COUNT; rider++) {
        for (int other = 0; other < RIDER_COUNT; other++) {
            SET_RELATION(rider, other, 10, 50, 100, RELATION_NEUTRAL);
        }
    }

    // What they think of Eddie.
    SET_RELATION(RIDER_EDDIE, RIDER_EDDIE, 66, 50, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_KAORI, RIDER_EDDIE, 80, 23, 59, RELATION_NEUTRAL);
    SET_RELATION(RIDER_LUTHER, RIDER_EDDIE, 33, 66, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MAC, RIDER_EDDIE, 80, 28, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MOBY, RIDER_EDDIE, 66, 65, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ZOE, RIDER_EDDIE, 45, 63, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_JP, RIDER_EDDIE, 33, 65, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ELISE, RIDER_EDDIE, 100, 10, 80, RELATION_FRIEND);
    SET_RELATION(RIDER_PSYMON, RIDER_EDDIE, 50, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_SEEIAH, RIDER_EDDIE, 66, 31, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_BRODI, RIDER_EDDIE, 100, 10, 59, RELATION_FRIEND);
    SET_RELATION(RIDER_MARISOL, RIDER_EDDIE, 66, 63, 100, RELATION_NEUTRAL);

    // What they think of Kaori.
    SET_RELATION(RIDER_EDDIE, RIDER_KAORI, 80, 34, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_KAORI, RIDER_KAORI, 100, 50, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_LUTHER, RIDER_KAORI, 100, 61, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MAC, RIDER_KAORI, 100, 11, 79, RELATION_FRIEND);
    SET_RELATION(RIDER_MOBY, RIDER_KAORI, 66, 65, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ZOE, RIDER_KAORI, 66, 28, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_JP, RIDER_KAORI, 60, 65, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ELISE, RIDER_KAORI, 60, 31, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_PSYMON, RIDER_KAORI, 36, 82, 100, RELATION_RIVAL);
    SET_RELATION(RIDER_SEEIAH, RIDER_KAORI, 77, 32, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_BRODI, RIDER_KAORI, 90, 24, 59, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MARISOL, RIDER_KAORI, 66, 28, 100, RELATION_NEUTRAL);

    // What they think of Luther.
    SET_RELATION(RIDER_EDDIE, RIDER_LUTHER, 33, 62, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_KAORI, RIDER_LUTHER, 56, 30, 79, RELATION_NEUTRAL);
    SET_RELATION(RIDER_LUTHER, RIDER_LUTHER, 100, 50, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MAC, RIDER_LUTHER, 33, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MOBY, RIDER_LUTHER, 33, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ZOE, RIDER_LUTHER, 33, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_JP, RIDER_LUTHER, 90, 15, 79, RELATION_FRIEND);
    SET_RELATION(RIDER_ELISE, RIDER_LUTHER, 15, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_PSYMON, RIDER_LUTHER, 50, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_SEEIAH, RIDER_LUTHER, 16, 82, 100, RELATION_RIVAL);
    SET_RELATION(RIDER_BRODI, RIDER_LUTHER, 15, 83, 100, RELATION_RIVAL);
    SET_RELATION(RIDER_MARISOL, RIDER_LUTHER, 33, 68, 100, RELATION_NEUTRAL);

    // What they think of Mac.
    SET_RELATION(RIDER_EDDIE, RIDER_MAC, 85, 30, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_KAORI, RIDER_MAC, 80, 22, 59, RELATION_NEUTRAL);
    SET_RELATION(RIDER_LUTHER, RIDER_MAC, 16, 83, 100, RELATION_RIVAL);
    SET_RELATION(RIDER_MAC, RIDER_MAC, 100, 50, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MOBY, RIDER_MAC, 44, 65, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ZOE, RIDER_MAC, 50, 37, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_JP, RIDER_MAC, 48, 68, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ELISE, RIDER_MAC, 33, 68, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_PSYMON, RIDER_MAC, 50, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_SEEIAH, RIDER_MAC, 50, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_BRODI, RIDER_MAC, 70, 25, 79, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MARISOL, RIDER_MAC, 66, 68, 100, RELATION_NEUTRAL);

    // What they think of Moby.
    SET_RELATION(RIDER_EDDIE, RIDER_MOBY, 16, 82, 100, RELATION_RIVAL);
    SET_RELATION(RIDER_KAORI, RIDER_MOBY, 71, 27, 59, RELATION_NEUTRAL);
    SET_RELATION(RIDER_LUTHER, RIDER_MOBY, 33, 67, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MAC, RIDER_MOBY, 16, 81, 100, RELATION_RIVAL);
    SET_RELATION(RIDER_MOBY, RIDER_MOBY, 66, 60, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ZOE, RIDER_MOBY, 95, 10, 79, RELATION_FRIEND);
    SET_RELATION(RIDER_JP, RIDER_MOBY, 50, 67, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ELISE, RIDER_MOBY, 33, 69, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_PSYMON, RIDER_MOBY, 50, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_SEEIAH, RIDER_MOBY, 87, 22, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_BRODI, RIDER_MOBY, 68, 62, 80, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MARISOL, RIDER_MOBY, 66, 25, 100, RELATION_NEUTRAL);

    // What they think of Zoe.
    SET_RELATION(RIDER_EDDIE, RIDER_ZOE, 66, 63, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_KAORI, RIDER_ZOE, 66, 25, 59, RELATION_NEUTRAL);
    SET_RELATION(RIDER_LUTHER, RIDER_ZOE, 59, 66, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MAC, RIDER_ZOE, 71, 30, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MOBY, RIDER_ZOE, 99, 10, 79, RELATION_FRIEND);
    SET_RELATION(RIDER_ZOE, RIDER_ZOE, 66, 50, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_JP, RIDER_ZOE, 59, 64, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ELISE, RIDER_ZOE, 33, 67, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_PSYMON, RIDER_ZOE, 66, 19, 79, RELATION_FRIEND);
    SET_RELATION(RIDER_SEEIAH, RIDER_ZOE, 59, 69, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_BRODI, RIDER_ZOE, 88, 35, 79, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MARISOL, RIDER_ZOE, 95, 23, 100, RELATION_NEUTRAL);

    // What they think of JP.
    SET_RELATION(RIDER_EDDIE, RIDER_JP, 33, 62, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_KAORI, RIDER_JP, 55, 37, 79, RELATION_NEUTRAL);
    SET_RELATION(RIDER_LUTHER, RIDER_JP, 93, 18, 79, RELATION_FRIEND);
    SET_RELATION(RIDER_MAC, RIDER_JP, 33, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MOBY, RIDER_JP, 16, 83, 100, RELATION_RIVAL);
    SET_RELATION(RIDER_ZOE, RIDER_JP, 16, 83, 100, RELATION_RIVAL);
    SET_RELATION(RIDER_JP, RIDER_JP, 66, 60, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ELISE, RIDER_JP, 33, 65, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_PSYMON, RIDER_JP, 50, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_SEEIAH, RIDER_JP, 33, 65, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_BRODI, RIDER_JP, 60, 50, 79, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MARISOL, RIDER_JP, 33, 63, 100, RELATION_NEUTRAL);

    // What they think of Elise.
    SET_RELATION(RIDER_EDDIE, RIDER_ELISE, 100, 10, 80, RELATION_FRIEND);
    SET_RELATION(RIDER_KAORI, RIDER_ELISE, 62, 27, 79, RELATION_NEUTRAL);
    SET_RELATION(RIDER_LUTHER, RIDER_ELISE, 66, 68, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MAC, RIDER_ELISE, 50, 65, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MOBY, RIDER_ELISE, 50, 65, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ZOE, RIDER_ELISE, 33, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_JP, RIDER_ELISE, 66, 28, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ELISE, RIDER_ELISE, 66, 60, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_PSYMON, RIDER_ELISE, 50, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_SEEIAH, RIDER_ELISE, 28, 65, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_BRODI, RIDER_ELISE, 50, 21, 80, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MARISOL, RIDER_ELISE, 16, 82, 100, RELATION_RIVAL);

    // What they think of Psymon.
    SET_RELATION(RIDER_EDDIE, RIDER_PSYMON, 35, 63, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_KAORI, RIDER_PSYMON, 20, 82, 100, RELATION_RIVAL);
    SET_RELATION(RIDER_LUTHER, RIDER_PSYMON, 50, 40, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MAC, RIDER_PSYMON, 60, 65, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MOBY, RIDER_PSYMON, 66, 68, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ZOE, RIDER_PSYMON, 45, 63, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_JP, RIDER_PSYMON, 50, 66, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ELISE, RIDER_PSYMON, 33, 68, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_PSYMON, RIDER_PSYMON, 66, 60, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_SEEIAH, RIDER_PSYMON, 50, 64, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_BRODI, RIDER_PSYMON, 63, 65, 79, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MARISOL, RIDER_PSYMON, 50, 62, 100, RELATION_NEUTRAL);

    // What they think of Seeiah.
    SET_RELATION(RIDER_EDDIE, RIDER_SEEIAH, 70, 33, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_KAORI, RIDER_SEEIAH, 66, 25, 59, RELATION_NEUTRAL);
    SET_RELATION(RIDER_LUTHER, RIDER_SEEIAH, 57, 69, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MAC, RIDER_SEEIAH, 79, 62, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MOBY, RIDER_SEEIAH, 87, 24, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ZOE, RIDER_SEEIAH, 81, 22, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_JP, RIDER_SEEIAH, 66, 65, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ELISE, RIDER_SEEIAH, 33, 68, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_PSYMON, RIDER_SEEIAH, 50, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_SEEIAH, RIDER_SEEIAH, 66, 50, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_BRODI, RIDER_SEEIAH, 80, 30, 59, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MARISOL, RIDER_SEEIAH, 99, 13, 79, RELATION_FRIEND);

    // What they think of Brodi.
    SET_RELATION(RIDER_EDDIE, RIDER_BRODI, 66, 35, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_KAORI, RIDER_BRODI, 100, 10, 59, RELATION_FRIEND);
    SET_RELATION(RIDER_LUTHER, RIDER_BRODI, 54, 65, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MAC, RIDER_BRODI, 66, 23, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MOBY, RIDER_BRODI, 50, 64, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ZOE, RIDER_BRODI, 66, 33, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_JP, RIDER_BRODI, 16, 82, 100, RELATION_RIVAL);
    SET_RELATION(RIDER_ELISE, RIDER_BRODI, 66, 27, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_PSYMON, RIDER_BRODI, 50, 67, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_SEEIAH, RIDER_BRODI, 66, 26, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_BRODI, RIDER_BRODI, 66, 50, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MARISOL, RIDER_BRODI, 86, 26, 100, RELATION_NEUTRAL);

    // What they think of Marisol.
    SET_RELATION(RIDER_EDDIE, RIDER_MARISOL, 66, 62, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_KAORI, RIDER_MARISOL, 70, 24, 59, RELATION_NEUTRAL);
    SET_RELATION(RIDER_LUTHER, RIDER_MARISOL, 50, 64, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MAC, RIDER_MARISOL, 60, 62, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MOBY, RIDER_MARISOL, 83, 27, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ZOE, RIDER_MARISOL, 75, 23, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_JP, RIDER_MARISOL, 70, 25, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_ELISE, RIDER_MARISOL, 15, 83, 100, RELATION_RIVAL);
    SET_RELATION(RIDER_PSYMON, RIDER_MARISOL, 50, 70, 100, RELATION_NEUTRAL);
    SET_RELATION(RIDER_SEEIAH, RIDER_MARISOL, 100, 10, 79, RELATION_FRIEND);
    SET_RELATION(RIDER_BRODI, RIDER_MARISOL, 80, 24, 59, RELATION_NEUTRAL);
    SET_RELATION(RIDER_MARISOL, RIDER_MARISOL, 66, 50, 100, RELATION_NEUTRAL);
}

// Does nothing, and nothing calls it.
void func_00167D98()
{
}

int cAggressionManager::getStartAnger(int rider, int other)
{
    return Relations[rider][other].StartAnger;
}

int cAggressionManager::getAngerLimit(int rider, int other)
{
    return Relations[rider][other].AngerLimit;
}

int cAggressionManager::getMaxAnger(int rider, int other)
{
    return Relations[rider][other].MaxAnger;
}

tRelation cAggressionManager::getRelation(int rider, int other)
{
    return Relations[rider][other].Relation;
}

int cAggressionManager::getFriend(int rider)
{
    int friendId = RIDER_COUNT;
    for (int other = 0; other < RIDER_COUNT; other++) {
        if (Relations[rider][other].Relation == RELATION_FRIEND) {
            friendId = other;
        }
    }
    return friendId;
}

int cAggressionManager::getRival(int rider)
{
    int rival = RIDER_COUNT;
    for (int other = 0; other < RIDER_COUNT; other++) {
        if (Relations[rider][other].Relation == RELATION_RIVAL) {
            rival = other;
        }
    }
    return rival;
}

void cAggressionManager::setupRoster(int count, tRosterEntry* entries, tPlayerSlot* slots)
{
    for (int i = 0; i < count; i++) {
        for (int j = 0; j < count; j++) {
            int rider = entries[i].Rider;
            int other = entries[j].Rider;
            // ONLINE: nobody remembers a player from an event before
            entries[i].Opinions[j].Anger = getStartAnger(rider, other);
            entries[i].Opinions[j].MaxAnger = getMaxAnger(rider, other);
            entries[i].Opinions[j].AngerLimit = getAngerLimit(rider, other);
            entries[i].Opinions[j].Relation = getRelation(rider, other);
        }
    }
}

// Anger at a friend goes down fastest and at a rival slowest, but never below what it started at.
void cAggressionManager::coolRoster(int count, tRosterEntry* entries)
{
    for (int i = 0; i < count; i++) {
        for (int j = 0; j < count; j++) {
            switch (entries[i].Opinions[j].Relation) {
            case RELATION_FRIEND:
                entries[i].Opinions[j].Anger -= 3;
                break;
            case RELATION_RIVAL:
                entries[i].Opinions[j].Anger -= 1;
                break;
            case RELATION_NEUTRAL:
                entries[i].Opinions[j].Anger -= 2;
                break;
            }
            if (entries[i].Opinions[j].Anger < 0) {
                entries[i].Opinions[j].Anger = 0;
            }
            int startAnger = getStartAnger(entries[i].getRider(), entries[j].getRider());
            if (entries[i].Opinions[j].Anger < startAnger) {
                entries[i].Opinions[j].Anger = startAnger;
            }
        }
    }
}

void cAggressionManager::coolRosterFirstRace(int count, tRosterEntry* entries)
{
    for (int i = 0; i < count; i++) {
        for (int j = 0; j < count; j++) {
            switch (entries[i].Opinions[j].Relation) {
            case RELATION_FRIEND:
                entries[i].Opinions[j].Anger -= 3;
                break;
            case RELATION_RIVAL:
                entries[i].Opinions[j].Anger -= 1;
                break;
            case RELATION_NEUTRAL:
                entries[i].Opinions[j].Anger -= 2;
                break;
            }
            if (entries[i].Opinions[j].Anger < 0) {
                entries[i].Opinions[j].Anger = 0;
            }
            int startAnger = getStartAnger(entries[i].getRider(), entries[j].getRider());
            if (entries[i].Opinions[j].Anger < startAnger) {
                entries[i].Opinions[j].Anger = startAnger;
            }
        }
    }
}

// Does nothing, and nothing calls it.
void func_001682D8()
{
}

} // namespace ssx::online::tricky::ride
