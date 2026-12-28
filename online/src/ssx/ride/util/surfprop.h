// Copied from SSX (2000)'s decomp (util/surfprop.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_UTIL_SURFPROP_H
#define RIDE1_UTIL_SURFPROP_H

#include "riding.h"

namespace ssx::online::ssx1::ride {
// The surfaces a rider can be on, and what each does to him. This game's layout, from main/game's table (cGame::SnowCache);
// the names are SSX Tricky's (util/surfprop.h), whose record has one member more.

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
    eST_Slide = 18, // ONLINE: SSX Tricky's metal chutes, which this game has none of
    eST_Num = 19
};

// The properties of one kind of surface, in centimetres and seconds where no unit is given. Size 0x60.
struct tSurfData {
    /* 0x00 */ float Gravity;
    // The friction against slipping sideways: a constant share, one that grows with the speed and one with its square.
    /* 0x04 */ float SlipFriction;
    /* 0x08 */ float SlipFrictionSpeed;
    /* 0x0C */ float SlipFrictionSpeed2;
    /* 0x10 */ float Dig;           // how well an edge digs in
    /* 0x14 */ float AirHeight;     // how high over the snow the rider is in the air
    /* 0x18 */ float PowderDepth1G; // how deep the board sinks in under the rider's weight, and under three times that
    /* 0x1C */ float PowderDepth3G;
    /* 0x20 */ float PowderDamping;
    /* 0x24 */ float RideHeight;     // how high over the snow the rider is drawn on the ground
    /* 0x28 */ float AutoBoostSpeed; // km/h
    /* 0x2C */ float AutoBoostFactor;
    // The particles that spray from the board.
    /* 0x30 */ float SprayRate;
    /* 0x34 */ float SpraySize;
    /* 0x38 */ float SprayMinLife;
    /* 0x3C */ float SprayMaxLife;
    /* 0x40 */ int SprayTexture;
    /* 0x44 */ float SprayGrey; // how much of their colour is lost to grey
    /* 0x48 */ float SprayLighten;
    /* 0x4C */ float SprayOpacity;
    /* 0x50 */ int SprayBlend; // eGMBlendMode
    // The strips of snow that the board throws up.
    /* 0x54 */ float StripOpacity;
    /* 0x58 */ float StripTilt; // how far they lean up from the ground
    /* 0x5C */ float StripPush; // how far they are thrown, by the rider's speed and lean
};

// The properties of all kinds of surface. The game keeps one, allocated as "SnowCache".
class cSurfPropCache {
public:
    void init();
    void purge(); // empty; its only caller is cGame's end

    /* 0x000 */ tSurfData SurfData[eST_Num];
};
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_UTIL_SURFPROP_H */
