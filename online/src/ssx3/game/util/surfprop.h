// Copied from SSX 3 (the decomp's src/util/surfprop.h), the names only.
#ifndef UTIL_SURFPROP_H
#define UTIL_SURFPROP_H

#include "vector.h"

namespace ssx::online::ssx3::game {

// The kinds of surface a rider can be on (PSP names and values).
enum eSurfaceType {
    eST_Undefined = -1,
    eST_Default = 0,
    eST_Snow_Packed = 0,
    eST_Snow_Loose = 1,
    eST_Snow_Powder = 2,
    eST_Snow_DeepPowder = 3,
    eST_Ice_Surface = 4,
    eST_Water_Surface = 5,
    eST_Slush_Surface = 6,
    eST_Rock_Surface = 7,
    eST_Gravel_Surface = 8,
    eST_Wood_Surface = 9,
    eST_Metal_Surface = 10,
    eST_Glass_Surface = 11,
    eST_Sand_Surface = 12,
    eST_Impassable = 13,
    eST_BlackIce = 14,
    eST_Grass = 15,
    eST_Pavement = 16,
    eST_Concrete = 17,
    eST_Rock_WipeOut = 18,
    eST_Num = 19,
};

} // namespace ssx::online::ssx3::game

#endif
