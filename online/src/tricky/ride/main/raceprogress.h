// Copied from SSX Tricky's decomp (main/raceprogress.h): changed only to run in SSX Online (// ONLINE:); a showoff's medals.
#ifndef RIDE_MAIN_RACEPROGRESS_H
#define RIDE_MAIN_RACEPROGRESS_H

#include "main/gamedata.h"

namespace ssx::online::tricky::ride {
enum { kUntrackedGold = 200000, kUntrackedSilver = 140000, kUntrackedBronze = 100000 }; // PORT
enum tMedal { kMedalGold = 0, kMedalSilver = 1, kMedalBronze = 2, kMedalNone = 3 };

// Descriptive name: the tMedal for a score on a course.
int getShowoffMedal(int score, int course);

} // namespace ssx::online::tricky::ride

#endif /* RIDE_MAIN_RACEPROGRESS_H */
