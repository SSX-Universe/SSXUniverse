// Copied from SSX Tricky's decomp (intersect/worldconf.h): changed only to run in SSX Online (// ONLINE:); whole.
#ifndef INTERSECT_WORLDCONF_H
#define INTERSECT_WORLDCONF_H

#include "render/graphicstypes.h"

namespace ssx::online::tricky::game {
// The settings of the courses. Descriptive file name (the real one isn't known).

// Descriptive names: the settings of one course. The colours are 0 to 255 unless noted.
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
    /* 0x34 */ float HaloSize;       // the least size of a light's second rectangle, as a factor of its radius
    /* 0x38 */ float TurnedHaloSize; // the same for the third, which turns with its place on the screen
    /* 0x3C */ float HaloAlphas[3];  // one per rectangle
    /* 0x48 */ int ScreenColour[3];  // the colour the screen is cleared to
    /* 0x54 */ float SnowChance;     // how likely it is to snow, 0 to 1
    /* 0x58 */ float Unknown58;     // 10 for all; nothing reads it
    /* 0x5C */ float HaloDistance; // lights further away have no halo; it fades out from half of this
    /* 0x60 */ float FarClip;      // how far the view reaches
    /* 0x64 */ float SplitFarClip; // the same on a split screen
    /* 0x68 */ int HasMipSettings; // whether the four settings below are used
    /* 0x6C */ float MipDistance;  // from here on the textures' smaller versions are drawn
    /* 0x70 */ int MipShift;       // how quickly they get smaller beyond it
    /* 0x74 */ float SplitMipDistance;
    /* 0x78 */ int SplitMipShift;
    /* 0x7C */ int Unknown7C; // 1 for Pipedream and Merqury City, 0 for the others; nothing reads it
    /* 0x80 */ float RiderTintAmount; // how much of the tint the riders' ambient light takes, 0 to 1
    /* 0x84 */ tRGB RiderTint;        // 0 to 1
    /* 0x90 */ float RiderBrightness; // scales the riders' light
};

// The game keeps one, allocated as "WorldConf".
class cWorldConf {
public:
    enum { kNumConfigs = 13 }; // descriptive name: the venues of tVenue

    // Descriptive name: fills in the values of each course.
    void initConfigs();
    // Descriptive name: empty; ~cGame calls it right before it deletes this.
    void onDelete();

    /* 0x000 */ cCourseConf Configs[kNumConfigs]; // descriptive name: one per course
};

} // namespace ssx::online::tricky::game

#endif /* INTERSECT_WORLDCONF_H */
