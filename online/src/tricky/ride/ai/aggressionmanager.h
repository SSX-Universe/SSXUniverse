// Copied from SSX Tricky's decomp (ai/aggressionmanager.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_AGGRESSIONMANAGER_H
#define RIDE_AI_AGGRESSIONMANAGER_H

#include "riding.h"

namespace ssx::online::tricky::ride {
class tRosterEntry;
class tPlayerSlot;

// Descriptive names: how one rider gets on with another. Size 0x10.
struct tAggressionRelation {
    /* 0x0 */ int AngerLimit; // how much annoyance it takes to make the rider angry
    /* 0x4 */ int StartAnger; // the anger before the first race, 0 to 100
    /* 0x8 */ int MaxAnger;   // the most it can get to
    /* 0xC */ tRelation Relation;
};

// Named by its allocation tag "Aggression Manager". Size 0x900.
class cAggressionManager {
public:
    // Descriptive names, all of these.
    void initRelations(); // sets how the riders get on with each other before the first race
    int getStartAnger(int rider, int other);
    int getAngerLimit(int rider, int other);
    int getMaxAnger(int rider, int other);
    tRelation getRelation(int rider, int other);
    int getFriend(int rider);              // the rider's friend, RIDER_COUNT for none
    int getRival(int rider);               // the rider's rival, RIDER_COUNT for none
    // Fills in how each rider of the roster gets on with the others.
    void setupRoster(int count, tRosterEntry* entries, tPlayerSlot* slots);
    // The riders calm down a little between two races.
    void coolRoster(int count, tRosterEntry* entries);
    void coolRosterFirstRace(int count, tRosterEntry* entries); // the same before an event's first race

    /* 0x000 */ tAggressionRelation Relations[RIDER_COUNT][RIDER_COUNT]; // by rider, then by the other rider
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_AGGRESSIONMANAGER_H */
