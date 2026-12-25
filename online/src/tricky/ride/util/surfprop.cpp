// Copied from SSX Tricky's decomp (util/surfprop.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "util/surfprop.h"
#include "render/graphicstypes.h"

namespace ssx::online::tricky::ride {
// ONLINE: from render/graphicstypes.h
// How what is drawn is blended with the picture (our names; the values from cGSPacket::setAlpha). S is the new colour, A its
// alpha, D the picture and F the value given to SetFixAlpha.
enum eGMBlendMode {
    GM_BLEND_OPAQUE = 0, // S
    GM_BLEND_KEEP = 1, // D: only the depth and the alpha are drawn
    GM_BLEND_SCALE = 2, // D * A
    GM_BLEND_ALPHA = 3, // S * A + D * (1 - A)
    GM_BLEND_DARKEN = 4, // D * (1 - A)
    GM_BLEND_ADD = 5, // S * A + D
    GM_BLEND_INVERT = 6, // (D - S) * A
    GM_BLEND_SUBTRACT = 7, // D - S * A
    GM_BLEND_BRIGHTEN = 8, // D * (1 + A)
    GM_BLEND_ALPHA_FIXED = 9, // S * F + D * (1 - F)
    GM_BLEND_ADD_FIXED = 10, // S * F + D
};

// cEffectsLoader::Textures, after their names in data/textures/particle.ssh.
enum tEffectTexture {
    FXTEX_PART, FXTEX_SNFL, FXTEX_CLOD, FXTEX_SPRY, FXTEX_HALO, FXTEX_BRK1, FXTEX_BRK2, FXTEX_BRK3, FXTEX_NDL1,
    FXTEX_NDL2, FXTEX_SWD1, FXTEX_SWD2, FXTEX_SWP1, FXTEX_SWP2, FXTEX_CNF1, FXTEX_CNF2, FXTEX_BLB1, FXTEX_BLB2,
    FXTEX_STR1, FXTEX_STR2, FXTEX_STR3, FXTEX_NOIS, FXTEX_STRK, FXTEX_TRAL, FXTEX_EX06, FXTEX_EX07, FXTEX_EX08,
    FXTEX_EX09, FXTEX_LENS, FXTEX_BLNK, FXTEX_MIP1_8H, FXTEX_MIP1, FXTEX_MIP2, FXTEX_BEAM, FXTEX_FOG0, FXTEX_SPEC,
    FXTEX_ENVR, FXTEX_EXLM, FXTEX_COUNT,
};

// Descriptive names: one surface's values, in the order of tSurfData.
#define setRiding(surface, gravity, slipFriction, slipFrictionSpeed, slipFrictionSpeed2, dig, maxLeanAngle, airHeight) \
    SurfData[surface].Gravity = gravity; \
    SurfData[surface].SlipFriction = slipFriction; \
    SurfData[surface].SlipFrictionSpeed = slipFrictionSpeed; \
    SurfData[surface].SlipFrictionSpeed2 = slipFrictionSpeed2; \
    SurfData[surface].Dig = dig; \
    SurfData[surface].MaxLeanAngle = maxLeanAngle; \
    SurfData[surface].AirHeight = airHeight
#define setPowder(surface, powderDepth1G, powderDepth3G, powderDamping, rideHeight, autoBoostSpeed, autoBoostFactor) \
    SurfData[surface].PowderDepth1G = powderDepth1G; \
    SurfData[surface].PowderDepth3G = powderDepth3G; \
    SurfData[surface].PowderDamping = powderDamping; \
    SurfData[surface].RideHeight = rideHeight; \
    SurfData[surface].AutoBoostSpeed = autoBoostSpeed; \
    SurfData[surface].AutoBoostFactor = autoBoostFactor
#define setSpray(surface, sprayRate, spraySize, sprayMinLife, sprayMaxLife, sprayTexture, sprayGrey, sprayLighten, \
    sprayOpacity, sprayBlend) \
    SurfData[surface].SprayRate = sprayRate; \
    SurfData[surface].SpraySize = spraySize; \
    SurfData[surface].SprayMinLife = sprayMinLife; \
    SurfData[surface].SprayMaxLife = sprayMaxLife; \
    SurfData[surface].SprayTexture = sprayTexture; \
    SurfData[surface].SprayGrey = sprayGrey; \
    SurfData[surface].SprayLighten = sprayLighten; \
    SurfData[surface].SprayOpacity = sprayOpacity; \
    SurfData[surface].SprayBlend = sprayBlend
#define setStrips(surface, stripOpacity, stripTilt, stripPush) \
    SurfData[surface].StripOpacity = stripOpacity; \
    SurfData[surface].StripTilt = stripTilt; \
    SurfData[surface].StripPush = stripPush

// The values every surface starts with, and then those of the surfaces the courses use. A number stands for a surface without
// a known name.
void cSurfPropCache::init()
{
    for (int i = 0; i < eST_Num; i++) {
        SurfData[i].Gravity = 980.0f;
        SurfData[i].SlipFriction = 0.01f;
        SurfData[i].SlipFrictionSpeed = 0.0f;
        SurfData[i].SlipFrictionSpeed2 = 0.025f;
        SurfData[i].Dig = 1.0f;
        SurfData[i].MaxLeanAngle = 58.3f;
        SurfData[i].AirHeight = 20.0f;
        SurfData[i].PowderDepth1G = 10.0f;
        SurfData[i].PowderDepth3G = 20.0f;
        SurfData[i].PowderDamping = 30.0f;
        SurfData[i].RideHeight = 10.0f;
        SurfData[i].AutoBoostSpeed = 52.5f;
        SurfData[i].AutoBoostFactor = 2.2f;
        SurfData[i].SprayRate = 1.0f;
        SurfData[i].SpraySize = 2.0f;
        SurfData[i].SprayMinLife = 0.4f;
        SurfData[i].SprayMaxLife = 0.6f;
        SurfData[i].SprayTexture = FXTEX_SWP2;
        SurfData[i].SprayGrey = 0.7f;
        SurfData[i].SprayLighten = 0.1f;
        SurfData[i].SprayOpacity = 0.2f;
        SurfData[i].SprayBlend = GM_BLEND_ALPHA;
        SurfData[i].StripOpacity = 0.6f;
        SurfData[i].StripTilt = 0.4f;
        SurfData[i].StripPush = 2.0f;
    }

    setRiding(eST_Snow_Packed, 1300.8503f, 0.00203523f, 0.001959f, 0.0075094f, 1.2017012f, 58.3f, 2.742038f);
    setPowder(eST_Snow_Packed, 0.5f, 2.504172f, 5.0087566f, 1.7400384f, 51.85011f, 2.0011878f);
    setSpray(eST_Snow_Packed, 0.07522967f, 3.0081785f, 0.13618115f, 0.24252035f, FXTEX_BLB1, 0.5372592f,
             0.13669607f, 0.40091908f, GM_BLEND_ALPHA);
    setStrips(eST_Snow_Packed, 0.25141403f, 0.46660984f, 1.6606796f);

    setRiding(eST_Snow_Powder, 1151.3117f, 0.04995973f, 0.00505f, 0.00507512f, 3.0013316f, 58.3f, 15.041249f);
    setPowder(eST_Snow_Powder, 15.0913315f, 29.781736f, 2.8421545f, 0.00481652f, 40.514927f, 3.0869503f);
    setSpray(eST_Snow_Powder, 0.50515896f, 7.852363f, 0.35565394f, 0.5816029f, FXTEX_STR3, 0.3811944f,
             0.16391587f, 0.23103179f, GM_BLEND_ALPHA);
    setStrips(eST_Snow_Powder, 0.2586234f, 1.1425539f, 3.0034678f);

    setRiding(eST_Snow_Loose, 1200.45f, 0.00606137f, 0.00609999f, 0.00883502f, 1.5090827f, 58.3f, 2.8492591f);
    setPowder(eST_Snow_Loose, 0.5f, 3.0887682f, 5.529695f, 1.001848f, 45.677147f, 1.8106651f);
    setSpray(eST_Snow_Loose, 0.1590879f, 4.323114f, 0.3022099f, 0.45175603f, FXTEX_SWP2, 0.6305909f,
             0.1466347f, 0.40657505f, GM_BLEND_ALPHA);
    setStrips(eST_Snow_Loose, 0.6f, 0.4f, 2.0f);

    setRiding(eST_Ice_Surface, 1350.9349f, 0.0f, 0.0f, 0.00254113f, 0.0025f, 45.00043f, 2.7754137f);
    setPowder(eST_Ice_Surface, 0.5f, 2.2502747f, 4.0524116f, 2.037331f, 64.037346f, 3.0031888f);
    setSpray(eST_Ice_Surface, 0.19994426f, 1.2138767f, 0.1f, 0.26947728f, FXTEX_CNF2, 0.6424046f,
             0.17402635f, 0.5079935f, GM_BLEND_ALPHA);
    setStrips(eST_Ice_Surface, 0.00078f, 0.40619814f, 2.0f);

    setRiding(11, 980.0f, 0.01095642f, 0.00249097f, 0.025f, 0.0f, 58.3f, 0.6998554f);
    setPowder(11, 0.5f, 1.0f, 17.929438f, 1.3515263f, 26.319613f, 1.4668111f);
    setSpray(11, 0.0f, 2.0f, 0.4f, 0.6f, FXTEX_SWP2, 0.7f, 0.1f, 0.2f, GM_BLEND_ALPHA);
    setStrips(11, 0.0f, 0.4f, 2.0f);

    setRiding(eST_Snow_DeepPowder, 999.1353f, 0.14174813f, 0.01857482f, 0.00794504f, 3.5026047f, 58.3f, 30.032816f);
    setPowder(eST_Snow_DeepPowder, 25.204f, 35.626766f, 2.975872f, 0.21829268f, 36.103905f, 2.0198593f);
    setSpray(eST_Snow_DeepPowder, 0.0f, 2.0f, 0.4f, 0.6f, FXTEX_SWP2, 0.7f, 0.1f, 0.2f, GM_BLEND_ALPHA);
    setStrips(eST_Snow_DeepPowder, 1.0787573f, 0.86519486f, 3.9505334f);

    setRiding(eST_Wood_Surface, 980.0f, 0.01f, 0.00257639f, 0.0f, 0.892281f, 58.3f, 3.9501655f);
    setPowder(eST_Wood_Surface, 0.5f, 6.320505f, 30.0f, 2.0202375f, 54.39259f, 2.2119992f);
    setSpray(eST_Wood_Surface, 0.0f, 2.0f, 0.33486733f, 0.5972109f, FXTEX_BRK3, 0.6823921f, 0.1f, 0.2f, GM_BLEND_ALPHA);
    setStrips(eST_Wood_Surface, 0.0f, 0.4f, 2.0f);

    setRiding(eST_Metal_Surface, 980.0f, 0.03970734f, 0.14873023f, 0.04454613f, 0.09999993f, 58.3f, 2.6432114f);
    setPowder(eST_Metal_Surface, 0.5f, 1.512699f, 0.0f, 3.8466616f, 60.911278f, 1.4278634f);
    setSpray(eST_Metal_Surface, 0.0f, 2.0f, 0.4f, 0.6f, FXTEX_SWP2, 0.7f, 0.1f, 0.2f, GM_BLEND_ALPHA);
    setStrips(eST_Metal_Surface, 0.0f, 0.4f, 2.0f);

    setRiding(eST_Glass_Surface, 980.0f, 0.00443646f, 0.00195f, 0.00576084f, 0.02999999f, 58.3f, 1.5632793f);
    setPowder(eST_Glass_Surface, 0.5f, 5.137617f, 30.0f, 2.1839056f, 65.33835f, 2.2f);
    setSpray(eST_Glass_Surface, 0.0f, 2.0f, 0.4f, 0.6f, FXTEX_SWP2, 0.7f, 0.1f, 0.2f, GM_BLEND_ALPHA);
    setStrips(eST_Glass_Surface, 0.0f, 0.4f, 2.0f);

    setRiding(7, 980.0f, 0.02913325f, 0.01152707f, 0.0f, 0.19626781f, 58.3f, 21.372303f);
    setPowder(7, 13.820543f, 30.27123f, 45.211155f, 9.692286f, 40.78469f, 2.3915796f);
    setSpray(7, 0.0f, 6.1382065f, 0.1f, 1.0751205f, FXTEX_BLB2, 0.51357f, 0.01591003f, 0.11535232f, GM_BLEND_ALPHA);
    setStrips(7, 0.6f, 0.4f, 2.0f);

    setRiding(8, 980.0f, 0.00860677f, 0.00784895f, 0.00770932f, 1.5798668f, 58.3f, 20.0f);
    setPowder(8, 14.350908f, 23.522516f, 39.40167f, 10.0f, 43.2219f, 2.0080044f);
    setSpray(8, 0.0f, 7.583787f, 0.17031771f, 0.39384925f, FXTEX_SWD1, 0.8192032f, 1.0f, 0.10827239f, GM_BLEND_ALPHA);
    setStrips(8, 0.6f, 0.4f, 2.0f);

    setRiding(15, 980.0f, 0.00217328f, 0.00223177f, 0.00768053f, 1.0f, 58.3f, 20.0f);
    setPowder(15, 10.0f, 20.0f, 30.0f, 10.0f, 52.5f, 2.2f);
    setSpray(15, 0.0f, 2.0f, 0.4f, 0.6f, FXTEX_SWP2, 0.7f, 0.1f, 0.2f, GM_BLEND_ALPHA);
    setStrips(15, 0.6f, 0.4f, 2.0f);

    setRiding(eST_Reset, 989.8258f, 1.0f, 1.0f, 1.0f, 1.0f, 58.3f, 7.3472257f);
    setPowder(eST_Reset, 100.0f, 117.843895f, 11.613437f, 1.3268946f, 0.0f, 0.0f);
    setSpray(eST_Reset, 0.0f, 2.0f, 0.4f, 0.6f, FXTEX_SWP2, 0.7f, 0.1f, 0.2f, GM_BLEND_ALPHA);
    setStrips(eST_Reset, 0.6f, 0.4f, 2.0f);

    setRiding(16, 980.0f, 0.01f, 0.0f, 0.025f, 1.0f, 58.3f, 20.0f);
    setPowder(16, 10.0f, 20.0f, 30.0f, 10.0f, 52.5f, 2.2f);
    setSpray(16, 0.0f, 2.0f, 0.4f, 0.6f, FXTEX_NDL1, 0.7f, 0.1f, 0.2f, GM_BLEND_ALPHA);
    setStrips(16, 0.0f, 0.4f, 2.0f);

    setRiding(eST_Chute_Plain, 980.0f, 0.01f, 0.0f, 0.025f, 1.0f, 58.3f, 20.0f);
    setPowder(eST_Chute_Plain, 10.0f, 20.0f, 30.0f, 10.0f, 52.5f, 2.2f);
    setSpray(eST_Chute_Plain, 1.0f, 2.0f, 0.4f, 0.6f, FXTEX_SWP2, 0.7f, 0.1f, 0.2f, GM_BLEND_ALPHA);
    setStrips(eST_Chute_Plain, 0.6f, 0.4f, 2.0f);

    setRiding(eST_Chute, 1350.8608f, 0.0f, 0.0f, 0.0026f, 1.2091496f, 58.3f, 2.5846832f);
    setPowder(eST_Chute, 0.5015271f, 5.0519357f, 40.007523f, 1.0809666f, 60.043636f, 3.004783f);
    setSpray(eST_Chute, 1.8540928f, 2.5569308f, 0.1010619f, 0.2674004f, FXTEX_CNF2, 0.6841774f,
             0.41006058f, 0.2f, GM_BLEND_OPAQUE);
    setStrips(eST_Chute, 0.0f, 0.0f, 0.0f);

    setRiding(eST_Rock_Surface, 980.0f, 0.05450137f, 0.00501111f, 0.0052217f, 0.892281f, 21.339895f, 2.0203078f);
    setPowder(eST_Rock_Surface, 0.5f, 1.5355873f, 30.0f, 2.0202375f, 19.584848f, 1.677919f);
    setSpray(eST_Rock_Surface, 0.03189112f, 2.0f, 0.33486733f, 0.5972109f, FXTEX_SWP2, 0.6823921f, 0.1f, 0.2f, GM_BLEND_SCALE);
    setStrips(eST_Rock_Surface, 0.0f, 0.4f, 2.0f);
}

void cSurfPropCache::purge()
{
}

} // namespace ssx::online::tricky::ride
