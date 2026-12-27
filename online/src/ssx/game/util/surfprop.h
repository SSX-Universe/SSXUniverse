// Copied from SSX (2000)'s decomp (util/surfprop.h): changed only to run in SSX Online (// ONLINE:); the kinds only.
// The surfaces a rider can be on, and what each does to him. This game's layout, from main/game's table (cGame::SnowCache);
// the names are SSX Tricky's (util/surfprop.h), whose record has one member more.
#ifndef UTIL_SURFPROP_H
#define UTIL_SURFPROP_H

#include "common.h"

namespace ssx::online::ssx1::game {

// SSX Tricky's names; the numbers agree with this game's tests of them and with the sounds that getSurfaceSound
// (sound/bxaudio) picks: 1 packed snow, 2 loose, 0 and 3 powder, 5 and 6 ice, 9 to 11 rock, 12 wood, 13 metal, 14 glass.
enum eSurfaceType {
    eST_Undefined = -1,
    eST_Reset = 0, // a rider who gets on it is put back on the path
    eST_Snow_Packed = 1,
    eST_Snow_Loose = 2,
    eST_Snow_Powder = 3,
    eST_Snow_DeepPowder = 4,
    eST_Ice_Surface = 5,
    // 6: sounds like ice; nobody lands on it
    // 7, 8
    eST_Rock_Surface = 9,
    eST_Rock_WipeOut = 10, // what a rider is on during a wipeout
    // 11: sounds like rock
    eST_Wood_Surface = 12,
    eST_Metal_Surface = 13,
    eST_Glass_Surface = 14,
    // 15, 16
    eST_NoCollision = 17, // the intersection tests skip it
    eST_Num = 18
};

} // namespace ssx::online::ssx1::game

#endif /* UTIL_SURFPROP_H */
