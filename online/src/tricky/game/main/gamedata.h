// Copied from SSX Tricky's decomp (main/gamedata.h): changed only to run in SSX Online (// ONLINE:); the venues only.
#ifndef MAIN_GAMEDATA_H
#define MAIN_GAMEDATA_H

#include "common.h"

namespace ssx::online::tricky::game {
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

} // namespace ssx::online::tricky::game

#endif /* MAIN_GAMEDATA_H */
