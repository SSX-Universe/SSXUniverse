// Copied from SSX (2000)'s decomp (intersect/worldconf.h, and the two classes from main/game.h): changed only to run in SSX Online (// ONLINE:).
#ifndef INTERSECT_WORLDCONF_H
#define INTERSECT_WORLDCONF_H

#include "common.h"

namespace ssx::online::ssx1::game {

// One course's settings (SSX Tricky's cCourseConf, intersect/worldconf.h; the member names are its). The game keeps a
// pointer to the current one at 0x24. Size 0x7C: this game's layout, as initCourseConfigs fills it (Tricky's record is
// 0x94 bytes, the same up to here). The colours are 0 to 255.
class cCourseConf {
public:
    /* 0x00 */ int SunEnabled;
    /* 0x04 */ int RayRed; // the sun's rays
    /* 0x08 */ int RayGreen;
    /* 0x0C */ int RayBlue;
    /* 0x10 */ float RayAlpha;
    /* 0x14 */ float SunSize;
    /* 0x18 */ int SunRed;
    /* 0x1C */ int SunGreen;
    /* 0x20 */ int SunBlue;
    /* 0x24 */ float SunAlpha;
    /* 0x28 */ float SunHeading; // degrees
    /* 0x2C */ float SunPitch;   // degrees
    /* 0x30 */ float SunDistance;
    /* 0x34 */ float HaloSize;       // the least size of a light's second square, as a factor of its size
    /* 0x38 */ float TurnedHaloSize; // the same for the third, which turns with its place on the screen
    /* 0x3C */ float HaloAlphas[3];  // one per square
    /* 0x48 */ int ScreenColour[3];  // the colour the screen is cleared to
    /* 0x54 */ float SnowChance;     // how likely it is to snow, 0 to 1
    /* 0x58 */ float Unknown58; // about 10 for every course; nothing reads it
    /* 0x5C */ float HaloDistance; // lights further away have no flare; it fades out from half of this
    /* 0x60 */ float FarClip;      // how far the view reaches
    /* 0x64 */ float SplitFarClip; // the same on a split screen
    /* 0x68 */ int HasMipSettings; // whether the four settings below are used
    /* 0x6C */ float MipDistance;  // from here on the textures' smaller versions are drawn
    /* 0x70 */ int MipShift;       // how quickly they get smaller beyond it
    /* 0x74 */ float SplitMipDistance;
    /* 0x78 */ int SplitMipShift;
};
class cWorldConf {
public:
    // Descriptive name.
    cCourseConf* getConfig(int course)
    {
        return &Configs[course];
    }

    /* 0x000 */ cCourseConf Configs[11]; // descriptive name: one per course
};

void initCourseConfigs(cWorldConf* self);

} // namespace ssx::online::ssx1::game

#endif /* INTERSECT_WORLDCONF_H */
