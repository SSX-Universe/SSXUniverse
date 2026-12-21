// Copied from SSX 3 (the decomp's src/visualfx/splashfx.h).
#ifndef VISUALFX_SPLASHFX_H
#define VISUALFX_SPLASHFX_H

#include "common.h"
#include "vector.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// Debug-menu settings of the screen splashes. Only the settings used by decompiled code are declared.
class cSplashToggles {
public:
    static int& Enable() { return m_Enable; }
    static float& LowestSnowfallAmount() { return m_LowestSnowfallAmount; }
    static int& Render() { return m_Render; }
    static float& SnowfallMultiplier() { return m_SnowfallMultiplier; }
    static int m_Enable;
    static int m_Render;
    static int& NumDrops() { return m_NumDrops; }
    static int& NumIceCrystals() { return m_NumIceCrystals; }
    static float& CrystalGroupSpacingX() { return m_CrystalGroupSpacingX; }
    static float& CrystalGroupSpacingY() { return m_CrystalGroupSpacingY; }
    static float& PercentageIceCrystal() { return m_PercentageIceCrystal; }
    static int& IceCrystalMinGrouping() { return m_IceCrystalMinGrouping; }
    static int& IceCrystalMaxGrouping() { return m_IceCrystalMaxGrouping; }
    static float& DropMaxSize() { return m_DropMaxSize; }
    static int& MaxSpawnPerCrystal() { return m_MaxSpawnPerCrystal; }
    static float& PercentageIceCrystalSpawnChance() { return m_PercentageIceCrystalSpawnChance; }
    static float& MinVelocityForPushoff() { return m_MinVelocityForPushoff; }
    static float& DropMaxVelocityUsage() { return m_DropMaxVelocityUsage; }
    static float& DropMinVelocityUsage() { return m_DropMinVelocityUsage; }
    static float& DropMaxVelocity() { return m_DropMaxVelocity; }
    static float& DropMaxPushOffSpeed() { return m_DropMaxPushOffSpeed; }
    static float& DropMinPushOffSpeed() { return m_DropMinPushOffSpeed; }
    static float& DropMaxSizeGrowth() { return m_DropMaxSizeGrowth; }
    static float& DropMinSizeGrowth() { return m_DropMinSizeGrowth; }
    static float& DropMaxVelocityJiggleY() { return m_DropMaxVelocityJiggleY; }
    static float& DropMinVelocityJiggleY() { return m_DropMinVelocityJiggleY; }
    static float& DropMaxVelocityJiggleX() { return m_DropMaxVelocityJiggleX; }
    static float& DropMinVelocityJiggleX() { return m_DropMinVelocityJiggleX; }
    static float& FarthestImpactDistance() { return m_FarthestImpactDistance; }
    static float& LowestImpactItensity() { return m_LowestImpactItensity; }
    static float& MinimumSnowfallForImpacts() { return m_MinimumSnowfallForImpacts; }
    static float& ImpactMultiplier() { return m_ImpactMultiplier; }
    static float& CrystalMaxVelocity() { return m_CrystalMaxVelocity; }
    static float& CrystalMaxPushOffSpeed() { return m_CrystalMaxPushOffSpeed; }
    static float& CrystalMinPushOffSpeed() { return m_CrystalMinPushOffSpeed; }
    static float& CrystalMaxSizeGrowth() { return m_CrystalMaxSizeGrowth; }
    static float& CrystalMinSizeGrowth() { return m_CrystalMinSizeGrowth; }
    static float& CrystalMaxJiggleTime() { return m_CrystalMaxJiggleTime; }
    static float& CrystalMinJiggleTime() { return m_CrystalMinJiggleTime; }
    static float& CrystalMaxVelocityJiggleY() { return m_CrystalMaxVelocityJiggleY; }
    static float& CrystalMinVelocityJiggleY() { return m_CrystalMinVelocityJiggleY; }
    static float& CrystalMaxVelocityJiggleX() { return m_CrystalMaxVelocityJiggleX; }
    static float& CrystalMinVelocityJiggleX() { return m_CrystalMinVelocityJiggleX; }
    static float& DropMinSize() { return m_DropMinSize; }
    static float& DropMaxWidthHeightDifference() { return m_DropMaxWidthHeightDifference; }
    static float& DropMinLifeSpan() { return m_DropMinLifeSpan; }
    static float& DropMaxLifeSpan() { return m_DropMaxLifeSpan; }
    static float& DropMaxRotationChange() { return m_DropMaxRotationChange; }
    static tARGB& DropTintMin() { return m_DropTintMin; }
    static tARGB& DropTintMax() { return m_DropTintMax; }
    static float& CrystalMinLifeSpan() { return m_CrystalMinLifeSpan; }
    static float& CrystalMaxLifeSpan() { return m_CrystalMaxLifeSpan; }
    static float& CrystalMinSize() { return m_CrystalMinSize; }
    static float& CrystalMaxSize() { return m_CrystalMaxSize; }
    static float& CrystalMaxWidthHeightDifference() { return m_CrystalMaxWidthHeightDifference; }
    static float& CrystalMaxRotationChange() { return m_CrystalMaxRotationChange; }
    static tARGB& CrystalTintMin() { return m_CrystalTintMin; }
    static tARGB& CrystalTintMax() { return m_CrystalTintMax; }

    static int m_NumDrops;
    static int m_NumIceCrystals;
    static float m_CrystalGroupSpacingX;
    static float m_CrystalGroupSpacingY;
    static float m_PercentageIceCrystal;
    static int m_IceCrystalMinGrouping;
    static int m_IceCrystalMaxGrouping;
    static float m_DropMaxSize;
    static float m_DropMinSize;
    static float m_DropMaxWidthHeightDifference;
    static float m_DropMinLifeSpan;
    static float m_DropMaxLifeSpan;
    static float m_DropMaxRotationChange;
    static tARGB m_DropTintMin;
    static tARGB m_DropTintMax;
    static float m_CrystalMinLifeSpan;
    static float m_CrystalMaxLifeSpan;
    static float m_CrystalMinSize;
    static float m_CrystalMaxSize;
    static float m_CrystalMaxWidthHeightDifference;
    static float m_CrystalMaxRotationChange;
    static tARGB m_CrystalTintMin;
    static tARGB m_CrystalTintMax;
    static float m_PercentageIceCrystalSpawnChance;
    static int m_MaxSpawnPerCrystal;
    static float m_FarthestImpactDistance;
    static float m_LowestImpactItensity;
    static float m_MinimumSnowfallForImpacts;
    static float m_ImpactMultiplier;
    static float m_LowestSnowfallAmount;
    static float m_SnowfallMultiplier;
    static float m_MinVelocityForPushoff;
    static float m_DropMinVelocityJiggleX;
    static float m_DropMaxVelocityJiggleX;
    static float m_DropMinVelocityJiggleY;
    static float m_DropMaxVelocityJiggleY;
    static float m_DropMinSizeGrowth;
    static float m_DropMaxSizeGrowth;
    static float m_DropMinPushOffSpeed;
    static float m_DropMaxPushOffSpeed;
    static float m_DropMaxVelocity;
    static float m_DropMinVelocityUsage;
    static float m_DropMaxVelocityUsage;
    static float m_CrystalMinVelocityJiggleX;
    static float m_CrystalMaxVelocityJiggleX;
    static float m_CrystalMinVelocityJiggleY;
    static float m_CrystalMaxVelocityJiggleY;
    static float m_CrystalMinJiggleTime;
    static float m_CrystalMaxJiggleTime;
    static float m_CrystalMinSizeGrowth;
    static float m_CrystalMaxSizeGrowth;
    static float m_CrystalMinPushOffSpeed;
    static float m_CrystalMaxPushOffSpeed;
    static float m_CrystalMaxVelocity;
};

// The effects' own random stream: its state is the bits of the last float it made, in [1, 2). ONLINE: the drops' own,
// apart from fxworld.h's FXRand and the ride's BXrand, which they must never touch.
extern unsigned int gSplashRandSeed;

// A random float in [lo, hi) from the effects' stream (FXRand in the PSP build).
inline float SplashRand(float lo, float hi)
{
    gSplashRandSeed = ((gSplashRandSeed * 0x18FCD + 0xE9507C) & 0x7FFFFF) | 0x3F800000;
    return lo + (hi - lo) * (*reinterpret_cast<float*>(&gSplashRandSeed) - 1.0f);
}

// The same in [0, range). Like frand in bx/bxutil.h, retail adds no low bound here.
inline float SplashRand(float range)
{
    gSplashRandSeed = ((gSplashRandSeed * 0x18FCD + 0xE9507C) & 0x7FFFFF) | 0x3F800000;
    return range * (*reinterpret_cast<float*>(&gSplashRandSeed) - 1.0f);
}

// BXrand's place in the drops: the stream's bits.
inline unsigned int SplashBits()
{
    SplashRand(1.0f);
    return gSplashRandSeed & 0x7FFFFF;
}

// Unnamed zero-filled global in .sbss: drops are pushed away from this screen point.
extern t2Vector kSplashScreenCenter;

// One drop on the screen. Size 0x3C on the PS2 (0x50 in the PSP build); PSP member names.
struct tDrop {
    tDrop();
    void init(t2Vector position, const t2Vector& velocity);
    void update(float speed);
    bool active() { return mActive; }
    void render(t2Vector& offset);

    /* 0x00 */ bool mActive;
    /* 0x04 */ t2Vector mPosition;
    /* 0x0C */ t2Vector mSize;
    /* 0x14 */ t2Vector mVelocity;
    /* 0x1C */ float mAge;
    /* 0x20 */ float mDeath;
    /* 0x24 */ tARGB mColour;
    /* 0x34 */ float mRotation;
    /* 0x38 */ float mRotationChangeOverLifetime;
};

// One ice crystal on the screen. Size 0x4C on the PS2 (0x60 in the PSP build).
struct tCrystal {
    tCrystal();
    void init(t2Vector position, int index);
    void update(float speed);
    bool active() { return mActive; }
    void render(t2Vector& offset);

    /* 0x00 */ int mNumSpawned;
    /* 0x04 */ bool mActive;
    /* 0x08 */ t2Vector mPosition;
    /* 0x10 */ t2Vector mSize;
    /* 0x18 */ t2Vector mVelocity;
    /* 0x20 */ float mAge;
    /* 0x24 */ float mDeath;
    /* 0x28 */ tARGB mColour; // PSP 0x30
    /* 0x38 */ float mRotation;
    /* 0x3C */ float mRotationChangeOverLifetime;
    /* 0x40 */ float mSmallMovementTimeLeft;
    /* 0x44 */ float mSmallMovementX;
    /* 0x48 */ float mSmallMovementY;
};

// Snow and water drops and ice crystals splashed onto the screen (camera lens). Size 0x1030.

// ONLINE: the HUD's, one view; not an object node.
class cSplashManager {
public:
    explicit cSplashManager(int viewIndex);
    ~cSplashManager();
    void update();
    void render();
    void reset();
    void AddDrop(const t2Vector& position, const t2Vector& velocity);
    void AddCrystal(const t2Vector& position, int count);
    // Turns the whole part of mNumSplashesToAdd into drops and ice crystals at random screen positions.
    void AddSplashes();
    void ReportSnowfall(float intensity); // PSP name
    void ReportImpactLocal(float speed, const t4Vector& position);

    /* 0x0010 */ unsigned int mViewIndex;
    /* 0x0014 */ int mNumActiveDrops;
    /* 0x0018 */ int mNumActiveCrystals;
    /* 0x001C */ tDrop mDropList[30];
    /* 0x0724 */ tCrystal mCrystalList[30];
    /* 0x100C */ bool mLastCameraPositionValid;
    /* 0x1010 */ t4Vector mLastCameraPosition;
    /* 0x1020 */ float mLastCameraSpeed;
    /* 0x1024 */ float mNumSplashesToAdd;
    /* 0x1028 */ float mLastSnowfallIntensity;
};

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_SPLASHFX_H */
