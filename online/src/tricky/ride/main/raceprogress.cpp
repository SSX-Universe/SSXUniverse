// Copied from SSX Tricky's decomp (main/raceprogress.cpp): changed only to run in SSX Online (// ONLINE:); a showoff's medals.
#include "main/raceprogress.h"

namespace ssx::online::tricky::ride {
struct tCourseOrder {
    /* 0x0 */ tVenue Course;
    /* 0x4 */ int MedalLimits[3]; // gold, silver, bronze: a finishing place, or the score that is needed
};
enum { kNumCircuitCourses = 8 };
extern tCourseOrder kShowoffCourseOrder[8];

tCourseOrder* findShowoffOrder(int course, int* index)
{
    for (*index = 0; *index < kNumCircuitCourses; (*index)++) {
        if (kShowoffCourseOrder[*index].Course == course) {
            return &kShowoffCourseOrder[*index];
        }
    }
    return &kShowoffCourseOrder[kNumCircuitCourses - 1];
}

int getShowoffMedal(int score, int course)
{
    // Pipedream isn't one of the circuit's courses, so that kShowoffCourseOrder has no limits for it.
    if (course == kVenuePipedream) {
        if (score >= 800000) {
            return kMedalGold;
        }
        if (score >= 500000) {
            return kMedalSilver;
        }
        if (score >= 250000) {
            return kMedalBronze;
        }
        return kMedalNone;
    }
    if (course == kVenueUntracked) {
        return score >= kUntrackedGold     ? kMedalGold
               : score >= kUntrackedSilver ? kMedalSilver
               : score >= kUntrackedBronze ? kMedalBronze
                                           : kMedalNone;
    }
    int index;
    tCourseOrder* order = findShowoffOrder(course, &index);
    for (int i = 0; i < 3; i++) {
        if (score >= order->MedalLimits[i]) {
            return i;
        }
    }
    return kMedalNone;
}

tCourseOrder kShowoffCourseOrder[8] = {
    { kVenueGaribaldi, { 55000, 40000, 25000 } },
    { kVenueSnowdream, { 95000, 65000, 35000 } },
    { kVenueElysiumAlps, { 225000, 150000, 75000 } },
    { kVenueMesablanca, { 225000, 150000, 75000 } },
    { kVenueMerquryCity, { 275000, 175000, 125000 } },
    { kVenueTokyoMegaplex, { 350000, 225000, 100000 } },
    { kVenueAlohaIceJam, { 175000, 115000, 75000 } },
    { kVenueAlaska, { 500000, 300000, 150000 } },
};

} // namespace ssx::online::tricky::ride
