// Copied from SSX Tricky's decomp (util/surfprop.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_UTIL_SURFPROP_H
#define RIDE_UTIL_SURFPROP_H

#include "riding.h"

namespace ssx::online::tricky::ride {
// The kinds of surface a rider can be on, with SSX 3's names (its numbers differ). 1 to 5 have the values SSX 3 gives them in
// initSurfaces; the rest are inferred. 12 to 14 have the board sounds WOOD, METAL and GLASS (data/config/snow.inf); 9 has the
// sound ROCK and gives sparks; 10 has that sound too, is what a rider is on during a wipeout, and nobody lands on it.
// 6, 7, 8, 11, 15 and 16 aren't known.
enum eSurfaceType {
    eST_Undefined = -1,
    eST_Reset = 0, // descriptive name: a rider who gets on it is put back on the path
    eST_Snow_Packed = 1,
    eST_Snow_Loose = 2,
    eST_Snow_Powder = 3,
    eST_Snow_DeepPowder = 4,
    eST_Ice_Surface = 5,
    eST_Rock_Surface = 9,
    eST_Rock_WipeOut = 10,
    eST_Wood_Surface = 12,
    eST_Metal_Surface = 13,
    eST_Glass_Surface = 14,
    eST_NoCollision = 17, // descriptive name: the intersection tests skip it
    eST_Chute = 18, // descriptive names: both have the board sound CHUTE; 19 has the values every surface starts with
    eST_Chute_Plain = 19,
    eST_Num = 20,
};

// The properties of one kind of surface, in centimetres and seconds where no unit is given. Those that SSX 3 has too have its
// names; the others' names are descriptive.
struct tSurfData {
    /* 0x00 */ float Gravity;
    // The friction against slipping sideways: a constant share, one that grows with the speed and one with its square.
    /* 0x04 */ float SlipFriction;
    /* 0x08 */ float SlipFrictionSpeed;
    /* 0x0C */ float SlipFrictionSpeed2;
    /* 0x10 */ float Dig; // how well an edge digs in
    /* 0x14 */ float MaxLeanAngle; // degrees
    /* 0x18 */ float AirHeight; // how high over the snow the rider is in the air
    /* 0x1C */ float PowderDepth1G; // how deep the board sinks in under the rider's weight, and under three times that
    /* 0x20 */ float PowderDepth3G;
    /* 0x24 */ float PowderDamping;
    /* 0x28 */ float RideHeight; // how high over the snow the rider is drawn on the ground
    /* 0x2C */ float AutoBoostSpeed; // km/h
    /* 0x30 */ float AutoBoostFactor;
    // The particles that spray from the board.
    /* 0x34 */ float SprayRate;
    /* 0x38 */ float SpraySize;
    /* 0x3C */ float SprayMinLife;
    /* 0x40 */ float SprayMaxLife;
    /* 0x44 */ int SprayTexture; // tEffectTexture
    /* 0x48 */ float SprayGrey; // how much of their colour is lost to grey
    /* 0x4C */ float SprayLighten;
    /* 0x50 */ float SprayOpacity;
    /* 0x54 */ int SprayBlend; // eGMBlendMode
    // The strips of snow that the board throws up.
    /* 0x58 */ float StripOpacity;
    /* 0x5C */ float StripTilt; // how far they lean up from the ground
    /* 0x60 */ float StripPush; // how far they are thrown, by the rider's speed and lean
};

// The properties of all kinds of surface. The game keeps one, allocated as "SnowCache".
class cSurfPropCache {
public:
    void init();
    void purge();

    /* 0x000 */ tSurfData SurfData[eST_Num];
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_UTIL_SURFPROP_H */
