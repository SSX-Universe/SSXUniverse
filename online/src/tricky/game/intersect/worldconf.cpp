// Copied from SSX Tricky's decomp (intersect/worldconf.cpp): changed only to run in SSX Online (// ONLINE:); whole.
#include "intersect/worldconf.h"
#include "main/gamedata.h"

namespace ssx::online::tricky::game {
// Descriptive names: they set a course's settings, in the order of cCourseConf's members.
#define SET_SUN_RAYS(course, sunEnabled, red, green, blue, alpha) \
    Configs[course].SunEnabled = sunEnabled;                      \
    Configs[course].RayRed = red;                                 \
    Configs[course].RayGreen = green;                             \
    Configs[course].RayBlue = blue;                               \
    Configs[course].RayAlpha = alpha

#define SET_SUN(course, size, red, green, blue, alpha, heading, pitch, distance) \
    Configs[course].SunSize = size;                                              \
    Configs[course].SunRed = red;                                                \
    Configs[course].SunGreen = green;                                            \
    Configs[course].SunBlue = blue;                                              \
    Configs[course].SunAlpha = alpha;                                            \
    Configs[course].SunHeading = heading;                                        \
    Configs[course].SunPitch = pitch;                                            \
    Configs[course].SunDistance = distance

#define SET_HALOS(course, size, turnedSize, alpha0, alpha1, turnedAlpha) \
    Configs[course].HaloSize = size;                                     \
    Configs[course].TurnedHaloSize = turnedSize;                         \
    Configs[course].HaloAlphas[0] = alpha0;                              \
    Configs[course].HaloAlphas[1] = alpha1;                              \
    Configs[course].HaloAlphas[2] = turnedAlpha

#define SET_SCREEN(course, red, green, blue, snowChance) \
    Configs[course].ScreenColour[0] = red;               \
    Configs[course].ScreenColour[1] = green;             \
    Configs[course].ScreenColour[2] = blue;              \
    Configs[course].SnowChance = snowChance

#define SET_DISTANCES(course, unknown58, halo, farClip, splitFarClip) \
    Configs[course].Unknown58 = unknown58;                            \
    Configs[course].HaloDistance = halo;                              \
    Configs[course].FarClip = farClip;                                \
    Configs[course].SplitFarClip = splitFarClip

#define SET_MIP_LEVELS(course, enabled, distance, shift, splitDistance, splitShift) \
    Configs[course].HasMipSettings = enabled;                                       \
    Configs[course].MipDistance = distance;                                         \
    Configs[course].MipShift = shift;                                               \
    Configs[course].SplitMipDistance = splitDistance;                               \
    Configs[course].SplitMipShift = splitShift

#define SET_RIDER_LIGHT(course, tintAmount, red, green, blue, brightness) \
    Configs[course].RiderTintAmount = tintAmount;                         \
    tint.R = red;                                                         \
    tint.G = green;                                                       \
    tint.B = blue;                                                        \
    Configs[course].RiderTint = tint;                                     \
    Configs[course].RiderBrightness = brightness

// Every course starts with the same settings, then each gets its own. The big air dome and the menus keep the first ones.
void cWorldConf::initConfigs()
{
    tRGB tint;
    for (int i = 0; i < kNumConfigs; i++) {
        SET_SUN_RAYS(i, false, 248, 125, 23, 0.37f);
        SET_SUN(i, 10000.0f, 248, 103, 28, 0.45f, 153.0f, 0.0f, 33000.0f);
        SET_HALOS(i, 1.739f, 1.137f, 0.151f, 0.296f, 0.525f);
        SET_SCREEN(i, 0, 0, 0, 0.0f);
        SET_DISTANCES(i, 10.0f, 10000.0f, 30000.0f, 20000.0f);
        SET_MIP_LEVELS(i, true, 28000.0f, 3, 17000.0f, 2);
        Configs[i].Unknown7C = 0;
        SET_RIDER_LIGHT(i, 0.0f, 1.0f, 1.0f, 1.0f, 1.991f);
    }

    // Snowdream
    SET_SUN_RAYS(kVenueSnowdream, false, 56, 48, 255, 0.14392857f);
    SET_SUN(kVenueSnowdream, 11440.393f, 65, 78, 254, 0.46683717f, 63.46582f, 13.016213f, 40134.617f);
    SET_HALOS(kVenueSnowdream, 3.009728f, 0.5672372f, 0.04598931f, 0.25927883f, 0.818806f);
    SET_SCREEN(kVenueSnowdream, 7, 0, 38, 1.0f);
    SET_DISTANCES(kVenueSnowdream, 10.012498f, 20000.0f, 29001.135f, 18006.082f);
    SET_MIP_LEVELS(kVenueSnowdream, true, 26000.428f, 3, 15003.548f, 3);
    Configs[kVenueSnowdream].Unknown7C = 0;
    SET_RIDER_LIGHT(kVenueSnowdream, 0.42827866f, 0.0f, 0.0f, 0.3449f, 1.7048194f);

    // Mesablanca
    SET_SUN_RAYS(kVenueMesablanca, true, 248, 125, 23, 0.7054503f);
    SET_SUN(kVenueMesablanca, 9022.335f, 153, 110, 10, 0.72134733f, 25.077047f, 2.4873397f, 31363.266f);
    SET_HALOS(kVenueMesablanca, 1.739f, 1.137f, 0.151f, 0.296f, 0.525f);
    SET_SCREEN(kVenueMesablanca, 47, 39, 126, 0.0f);
    SET_DISTANCES(kVenueMesablanca, 10.0f, 10000.0f, 26030.574f, 18043.135f);
    SET_MIP_LEVELS(kVenueMesablanca, true, 23013.662f, 3, 15054.596f, 3);
    Configs[kVenueMesablanca].Unknown7C = 0;
    SET_RIDER_LIGHT(kVenueMesablanca, 1.0f, 0.4605f, 0.3207f, 0.2789f, 1.991f);

    // Pipedream
    SET_SUN_RAYS(kVenuePipedream, true, 130, 155, 23, 0.37f);
    SET_SUN(kVenuePipedream, 10000.0f, 225, 110, 28, 0.5511907f, 110.16252f, 0.045f, 23167.068f);
    SET_HALOS(kVenuePipedream, 1.739f, 1.137f, 0.151f, 0.296f, 0.525f);
    SET_SCREEN(kVenuePipedream, 0, 0, 0, 0.0f);
    SET_DISTANCES(kVenuePipedream, 10.0f, 10000.0f, 49548.52f, 20001.838f);
    SET_MIP_LEVELS(kVenuePipedream, true, 44086.223f, 3, 17000.0f, 3);
    Configs[kVenuePipedream].Unknown7C = 1;
    SET_RIDER_LIGHT(kVenuePipedream, 1.0f, 0.2066f, 0.2055f, 0.3488f, 1.991f);

    // Tokyo Megaplex
    SET_SUN_RAYS(kVenueTokyoMegaplex, false, 0, 13, 53, 0.37f);
    SET_SUN(kVenueTokyoMegaplex, 15514.3115f, 21, 33, 59, 0.34002018f, 269.4479f, 0.0f, 12528.352f);
    SET_HALOS(kVenueTokyoMegaplex, 1.739f, 1.137f, 0.151f, 0.296f, 0.525f);
    SET_SCREEN(kVenueTokyoMegaplex, 6, 22, 98, 0.0f);
    SET_DISTANCES(kVenueTokyoMegaplex, 10.0f, 10000.0f, 30000.0f, 20005.87f);
    SET_MIP_LEVELS(kVenueTokyoMegaplex, true, 27027.951f, 3, 17000.0f, 3);
    Configs[kVenueTokyoMegaplex].Unknown7C = 0;
    SET_RIDER_LIGHT(kVenueTokyoMegaplex, 0.0f, 1.0f, 1.0f, 1.0f, 1.991f);

    // Elysium Alps
    SET_SUN_RAYS(kVenueElysiumAlps, true, 235, 97, 255, 0.17093688f);
    SET_SUN(kVenueElysiumAlps, 3390.8699f, 116, 83, 255, 0.3665579f, 100.26078f, 8.122804f, 27121.607f);
    SET_HALOS(kVenueElysiumAlps, 1.739f, 1.137f, 0.151f, 0.296f, 0.525f);
    SET_SCREEN(kVenueElysiumAlps, 48, 38, 130, 0.0f);
    SET_DISTANCES(kVenueElysiumAlps, 10.0f, 10000.0f, 30000.0f, 20003.055f);
    SET_MIP_LEVELS(kVenueElysiumAlps, true, 27001.23f, 3, 17000.0f, 3);
    Configs[kVenueElysiumAlps].Unknown7C = 0;
    SET_RIDER_LIGHT(kVenueElysiumAlps, 1.0f, 0.3836f, 0.2395f, 0.3828f, 1.991f);

    // Aloha Ice Jam
    SET_SUN_RAYS(kVenueAlohaIceJam, true, 255, 0, 0, 0.23361324f);
    SET_SUN(kVenueAlohaIceJam, 6739.653f, 140, 155, 170, 0.4564187f, 83.74996f, 12.63254f, 31717.89f);
    SET_HALOS(kVenueAlohaIceJam, 1.739f, 1.1424421f, 0.18520367f, 0.13057883f, 0.4271878f);
    SET_SCREEN(kVenueAlohaIceJam, 3, 8, 188, 0.0f);
    SET_DISTANCES(kVenueAlohaIceJam, 10.0f, 10000.0f, 17437.762f, 15000.585f);
    SET_MIP_LEVELS(kVenueAlohaIceJam, true, 14542.3545f, 3, 12000.3f, 3);
    Configs[kVenueAlohaIceJam].Unknown7C = 0;
    SET_RIDER_LIGHT(kVenueAlohaIceJam, 0.6724496f, 0.1254f, 0.2184f, 0.2895f, 1.991f);

    // The trick tutorial
    SET_SUN_RAYS(kVenueTrickTutorial, false, 248, 125, 23, 0.37f);
    SET_SUN(kVenueTrickTutorial, 10000.0f, 248, 103, 28, 0.45f, 153.0f, 0.0f, 33000.0f);
    SET_HALOS(kVenueTrickTutorial, 1.739f, 1.137f, 0.151f, 0.296f, 0.525f);
    SET_SCREEN(kVenueTrickTutorial, 0, 0, 16, 0.0f);
    SET_DISTANCES(kVenueTrickTutorial, 10.0f, 10000.0f, 40000.0f, 30000.0f);
    SET_MIP_LEVELS(kVenueTrickTutorial, true, 37001.957f, 3, 26978.516f, 3);
    Configs[kVenueTrickTutorial].Unknown7C = 0;
    SET_RIDER_LIGHT(kVenueTrickTutorial, 1.0f, 0.1762f, 0.3148f, 0.3637f, 1.991f);

    // Untracked
    SET_SUN_RAYS(kVenueUntracked, false, 193, 123, 23, 0.97190344f);
    SET_SUN(kVenueUntracked, 26330.871f, 98, 103, 51, 1.4146053f, 0.0f, 86.55655f, 40197.19f);
    SET_HALOS(kVenueUntracked, 1.739f, 1.137f, 0.151f, 0.296f, 0.525f);
    SET_SCREEN(kVenueUntracked, 54, 119, 196, 0.0f);
    SET_DISTANCES(kVenueUntracked, 10.0f, 10000.0f, 40000.0f, 21002.453f);
    SET_MIP_LEVELS(kVenueUntracked, true, 36054.254f, 3, 18097.068f, 3);
    Configs[kVenueUntracked].Unknown7C = 0;
    SET_RIDER_LIGHT(kVenueUntracked, 1.0f, 0.4973f, 0.4133f, 0.3934f, 1.991f);

    // Garibaldi
    SET_SUN_RAYS(kVenueGaribaldi, false, 248, 125, 23, 0.37f);
    SET_SUN(kVenueGaribaldi, 10000.0f, 248, 103, 28, 0.45f, 153.0f, 0.0f, 33000.0f);
    SET_HALOS(kVenueGaribaldi, 1.739f, 1.137f, 0.151f, 0.296f, 0.525f);
    SET_SCREEN(kVenueGaribaldi, 52, 115, 195, 0.0f);
    SET_DISTANCES(kVenueGaribaldi, 10.0f, 10000.0f, 30000.0f, 20000.0f);
    SET_MIP_LEVELS(kVenueGaribaldi, true, 27570.648f, 3, 17000.0f, 2);
    Configs[kVenueGaribaldi].Unknown7C = 0;
    SET_RIDER_LIGHT(kVenueGaribaldi, 0.4071505f, 0.0f, 0.0f, 0.0f, 1.991f);

    // Alaska
    SET_SUN_RAYS(kVenueAlaska, false, 0, 13, 53, 0.37f);
    SET_SUN(kVenueAlaska, 15514.3115f, 21, 33, 59, 0.34002018f, 269.4479f, 0.0f, 12528.352f);
    SET_HALOS(kVenueAlaska, 1.739f, 1.137f, 0.151f, 0.296f, 0.525f);
    SET_SCREEN(kVenueAlaska, 165, 201, 236, 0.0f);
    SET_DISTANCES(kVenueAlaska, 10.0f, 10000.0f, 30000.0f, 20005.87f);
    SET_MIP_LEVELS(kVenueAlaska, true, 27027.951f, 3, 17000.0f, 3);
    Configs[kVenueAlaska].Unknown7C = 0;
    SET_RIDER_LIGHT(kVenueAlaska, 0.81631136f, 0.4145f, 0.384f, 0.3395f, 1.991f);

    // Merqury City
    SET_SUN_RAYS(kVenueMerquryCity, false, 49, 56, 106, 0.37f);
    SET_SUN(kVenueMerquryCity, 10000.0f, 248, 103, 28, 0.45f, 153.0f, 0.0f, 33000.0f);
    SET_HALOS(kVenueMerquryCity, 1.8837168f, 0.40442967f, 0.01296179f, 0.21340518f, 0.3202489f);
    SET_SCREEN(kVenueMerquryCity, 49, 56, 106, 0.2500495f);
    SET_DISTANCES(kVenueMerquryCity, 10.0f, 10000.0f, 28506.406f, 17012.078f);
    SET_MIP_LEVELS(kVenueMerquryCity, true, 24518.7f, 3, 11502.665f, 3);
    Configs[kVenueMerquryCity].Unknown7C = 1;
    SET_RIDER_LIGHT(kVenueMerquryCity, 1.0f, 0.2742f, 0.3457f, 0.3828f, 1.991f);
}

void cWorldConf::onDelete()
{
}

} // namespace ssx::online::tricky::game
