// Copied from SSX 3 (the decomp's src/visualfx/splashfx.cpp).
#include "visualfx/splashfx.h"
#include "fe/hudworld.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

tDrop::tDrop()
{
    mActive = false;
}

// A new drop at position with a random size (no larger than maxSize), life, rotation and tint.
void tDrop::init(t2Vector position, const t2Vector& maxSize)
{
    float sizeX = SplashRand(cSplashToggles::DropMinSize(), maxSize.x);
    float sizeY = bracket(cSplashToggles::DropMinSize(),
                     sizeX + SplashRand(-cSplashToggles::DropMaxWidthHeightDifference(),
                                     cSplashToggles::DropMaxWidthHeightDifference()),
                     maxSize.y);
    mAge = 0.0f;
    mDeath = SplashRand(cSplashToggles::DropMinLifeSpan(), cSplashToggles::DropMaxLifeSpan());
    mActive = true;
    mSize = t2Vector(sizeX, sizeY);
    mPosition = position;
    mVelocity = t2Vector::Zero;
    mRotation = SplashRand(360.0f);
    mRotationChangeOverLifetime =
        SplashRand(-cSplashToggles::DropMaxRotationChange(), cSplashToggles::DropMaxRotationChange());
    float blend = SplashRand(1.0f);
    mColour = cSplashToggles::DropTintMin() * (1.0f - blend) + cSplashToggles::DropTintMax() * blend;
}

// PORT: the sides of the view being updated, in its 640 units: a picture wider than the screen goes past them.
static float gPortSplashLeft = 0.0f;
static float gPortSplashRight = 640.0f;

// Stands for the reference-returning t2vect::x()/y() of the PSP build: a write through it may change the random
// stream's state, as retail's reloads show.
static inline float& component(float& value) { return value; }

// Ages the drop, jiggles and grows it, pushes it from the screen point when the camera moves fast enough (speed
// in km/h), moves it, and kills it once it is old or off the screen.
void tDrop::update(float speed)
{
    mAge += 1.0f / 60.0f;
    component(mVelocity.x) += SplashRand(cSplashToggles::DropMinVelocityJiggleX(), cSplashToggles::DropMaxVelocityJiggleX());
    component(mVelocity.y) += SplashRand(cSplashToggles::DropMinVelocityJiggleY(), cSplashToggles::DropMaxVelocityJiggleY());

    t2Vector direction = !(mPosition - kSplashScreenCenter);
    float push = bracket(0.0f,
                         (speed - cSplashToggles::MinVelocityForPushoff()) /
                             (120.0f - cSplashToggles::MinVelocityForPushoff()),
                         1.0f);
    mVelocity += direction * push * SplashRand(cSplashToggles::DropMinPushOffSpeed(), cSplashToggles::DropMaxPushOffSpeed());

    component(mSize.x) += SplashRand(cSplashToggles::DropMinSizeGrowth(), cSplashToggles::DropMaxSizeGrowth());
    component(mSize.y) += SplashRand(cSplashToggles::DropMinSizeGrowth(), cSplashToggles::DropMaxSizeGrowth());

    if (~mVelocity > cSplashToggles::DropMaxVelocity()) {
        mVelocity = cSplashToggles::DropMaxVelocity() * !mVelocity;
    }

    float moveX = SplashRand(component(mVelocity.x) * cSplashToggles::DropMinVelocityUsage(),
                         component(mVelocity.x) * cSplashToggles::DropMaxVelocityUsage());
    float moveY = SplashRand(component(mVelocity.y) * cSplashToggles::DropMinVelocityUsage(),
                         component(mVelocity.y) * cSplashToggles::DropMaxVelocityUsage());
    mPosition += t2Vector(moveX, moveY);

    if (mAge >= mDeath || mPosition.x + mSize.x <= gPortSplashLeft || mPosition.x - mSize.x >= gPortSplashRight ||
        mPosition.y + mSize.y <= 0.0f || mPosition.y - mSize.y >= 480.0f) {
        mActive = false;
    }
}

void tDrop::render(t2Vector& offset)
{
    static t2Vector zero(0.0f, 0.0f);
    static t2Vector one(1.0f, 1.0f);

    float time = mAge / mDeath;
    time = 1.0f - time * time;
    tARGB colour = mColour;
    colour.A *= time;
    float rotation = mRotation + mAge / mDeath * mRotationChangeOverLifetime;

    HUDWorld->Graphics.SetTexture(HUDWorld->DropTexture, 0); // ONLINE: effect texture 0x42, "ices"

    HUDWorld->Graphics.DrawRotatedSprite(t4Vector(mPosition + offset, 0.0f, 1.0f), mSize, zero, one, colour, deg2rad(rotation), 1);
}

tCrystal::tCrystal()
{
    mActive = false;
}

// Starts an ice crystal at the position with a random size (smaller for each crystal already in its group), life,
// tint and spin.
void tCrystal::init(t2Vector position, int index)
{
    float sizeX = SplashRand(cSplashToggles::CrystalMinSize(), cSplashToggles::CrystalMaxSize());
    float sizeY = bracket(cSplashToggles::CrystalMinSize(),
                          sizeX + SplashRand(-cSplashToggles::CrystalMaxWidthHeightDifference(),
                                         cSplashToggles::CrystalMaxWidthHeightDifference()),
                          cSplashToggles::CrystalMaxSize());
    for (int i = 0; i < index; i++) {
        sizeX *= 0.7f;
        sizeY *= 0.7f;
    }
    mAge = 0.0f;
    mDeath = SplashRand(cSplashToggles::CrystalMinLifeSpan(), cSplashToggles::CrystalMaxLifeSpan());
    mActive = true;
    mSize = t2Vector(sizeX, sizeY);
    mPosition = position;
    mVelocity = t2Vector::Zero;
    float blend = SplashRand(1.0f);
    mColour = cSplashToggles::CrystalTintMin() * (1.0f - blend) + cSplashToggles::CrystalTintMax() * blend;
    mRotation = SplashRand(360.0f);
    mRotationChangeOverLifetime =
        SplashRand(-cSplashToggles::CrystalMaxRotationChange(), cSplashToggles::CrystalMaxRotationChange());
    mSmallMovementTimeLeft = 0.0f;
    mSmallMovementX = 0.0f;
    mSmallMovementY = 0.0f;
    mNumSpawned = 0;
}

// Like tDrop::update, but a crystal drifts by a small movement that is picked again now and then.
void tCrystal::update(float speed)
{
    mAge += 1.0f / 60.0f;
    mSmallMovementTimeLeft -= 1.0f / 60.0f;
    if (mSmallMovementTimeLeft < 0.0f) {
        mSmallMovementTimeLeft =
            SplashRand(cSplashToggles::CrystalMinJiggleTime(), cSplashToggles::CrystalMaxJiggleTime());
        mSmallMovementX =
            SplashRand(cSplashToggles::CrystalMinVelocityJiggleX(), cSplashToggles::CrystalMaxVelocityJiggleX());
        mSmallMovementY =
            SplashRand(cSplashToggles::CrystalMinVelocityJiggleY(), cSplashToggles::CrystalMaxVelocityJiggleY());
    }
    mVelocity.x += mSmallMovementX;
    mVelocity.y += mSmallMovementY;

    t2Vector direction = !(mPosition - kSplashScreenCenter);
    float push = bracket(0.0f,
                         (speed - cSplashToggles::MinVelocityForPushoff()) /
                             (120.0f - cSplashToggles::MinVelocityForPushoff()),
                         1.0f);
    mVelocity += direction * push *
                 SplashRand(cSplashToggles::CrystalMinPushOffSpeed(), cSplashToggles::CrystalMaxPushOffSpeed());

    component(mSize.x) +=
        SplashRand(cSplashToggles::CrystalMinSizeGrowth(), cSplashToggles::CrystalMaxSizeGrowth());
    component(mSize.y) +=
        SplashRand(cSplashToggles::CrystalMinSizeGrowth(), cSplashToggles::CrystalMaxSizeGrowth());

    if (~mVelocity > cSplashToggles::CrystalMaxVelocity()) {
        mVelocity = cSplashToggles::CrystalMaxVelocity() * !mVelocity;
    }

    mPosition += mVelocity;

    if (mAge >= mDeath || mPosition.x + mSize.x <= gPortSplashLeft || mPosition.x - mSize.x >= gPortSplashRight ||
        mPosition.y + mSize.y <= 0.0f || mPosition.y - mSize.y >= 480.0f) {
        mActive = false;
    }
}

// Draws the crystal as a rotated textured quad at its screen position plus offset, fading out with age.
void tCrystal::render(t2Vector& offset)
{
    static t2Vector zero(0.0f, 0.0f);
    static t2Vector one(1.0f, 1.0f);

    float time = mAge / mDeath;
    time = 1.0f - time * time;
    tARGB colour = mColour;
    colour.A *= time;

    HUDWorld->Graphics.SetTexture(HUDWorld->CrystalTexture, 0); // ONLINE: effect texture 0x43, "icel"

    float rotation = mRotation + mAge / mDeath * mRotationChangeOverLifetime;
    HUDWorld->Graphics.DrawRotatedSprite(t4Vector(mPosition + offset, 0.0f, 1.0f), mSize, zero, one, colour, deg2rad(rotation), 1);
}

cSplashManager::cSplashManager(int viewIndex)
    : mViewIndex(viewIndex)
    , mNumActiveDrops(0)
    , mNumActiveCrystals(0)
{
    mLastCameraPositionValid = false;
    mLastCameraPosition.x = 0.0f;
    mLastCameraPosition.y = 0.0f;
    mLastCameraPosition.z = 0.0f;
    mLastCameraPosition.w = 1.0f;
    mLastCameraSpeed = 0.0f;
    mNumSplashesToAdd = 0.0f;
    reset();
}

cSplashManager::~cSplashManager()
{
}

// Adds up to count crystals scattered around the position, while there is room.
void cSplashManager::AddCrystal(const t2Vector& position, int count)
{
    for (int i = 0; i < count; i++) {
        if (mNumActiveCrystals < cSplashToggles::NumIceCrystals()) {
            t2Vector offset(SplashRand(-cSplashToggles::CrystalGroupSpacingX(), cSplashToggles::CrystalGroupSpacingX()),
                            SplashRand(-cSplashToggles::CrystalGroupSpacingY(), cSplashToggles::CrystalGroupSpacingY()));
            mCrystalList[mNumActiveCrystals].init(position + offset, i);
            mNumActiveCrystals++;
        }
    }
}

void cSplashManager::AddDrop(const t2Vector& position, const t2Vector& velocity)
{
    if (mNumActiveDrops < cSplashToggles::NumDrops()) {
        mDropList[mNumActiveDrops].init(position, velocity);
        mNumActiveDrops++;
    }
}

void cSplashManager::AddSplashes()
{
    const float wider = (gPortSplashRight - gPortSplashLeft) / 640.0f; // PORT: as many for the same area
    int count = static_cast<int>(mNumSplashesToAdd * wider);
    mNumSplashesToAdd -= count / wider;
    while (count > 0) {
        t2Vector position(SplashRand(gPortSplashLeft, gPortSplashRight), SplashRand(480.0f));
        if (SplashRand(1.0f) < cSplashToggles::PercentageIceCrystal()) {
            int grouping = cSplashToggles::IceCrystalMinGrouping() +
                           SplashBits() % (cSplashToggles::IceCrystalMaxGrouping() - cSplashToggles::IceCrystalMinGrouping());
            if (grouping <= 0) {
                grouping = 1;
            }
            AddCrystal(position, grouping);
            count -= grouping;
        } else {
            t2Vector size(cSplashToggles::DropMaxSize(), cSplashToggles::DropMaxSize());
            AddDrop(position, size);
            count--;
        }
    }
}

// Clears all drops and crystals and forgets the last camera position and snowfall.
void cSplashManager::reset()
{
    mLastCameraPositionValid = false;
    mNumSplashesToAdd = 0.0f;
    mNumActiveDrops = 0;
    mNumActiveCrystals = 0;
    mLastSnowfallIntensity = 0.0f;
}

// frand(count), but with the count read after the random number, as retail does.
static inline float randomBelow(const int& count)
{
    union {
        unsigned int i;
        float f;
    } value;
    value.i = (SplashBits() & 0x7FFFFF) | 0x3F800000;
    return (value.f - 1.0f) * count;
}

// Measures the view camera's speed (km/h), clears the screen when it jumps, adds the queued splashes, and moves
// the drops and crystals. Now and then one random crystal sheds a drop.
void cSplashManager::update()
{
    if (!cSplashToggles::m_Enable || !tickFrame60()) {
        return;
    }
    t4Vector position = HUDWorld->Eye; // ONLINE: the camera's place, from the style
    if (mLastCameraPositionValid) {
        float distancePerSecond = ~(position - mLastCameraPosition) * (1.0f / (1.0f / 60.0f));
        mLastCameraSpeed = distancePerSecond * 0.036f;
    } else {
        mLastCameraSpeed = 0.0f;
        mLastCameraPositionValid = true;
    }
    if (mLastCameraSpeed > 1000.0f) {
        reset();
        mLastCameraSpeed = 0.0f;
    }
    mLastCameraPosition = position;
    // PORT: split screen views are 640 units wide too, with the picture's extra width on their outer side.
    const bool split = false; // ONLINE: one view
    const float margin = port_ui_margin() * (split ? 2.0f : 1.0f);
    gPortSplashLeft = split && mViewIndex != 0 ? 0.0f : -margin;
    gPortSplashRight = split && mViewIndex == 0 ? 640.0f : 640.0f + margin;
    AddSplashes();

    for (int i = 0; i < mNumActiveDrops;) {
        mDropList[i].update(mLastCameraSpeed);
        if (mDropList[i].active()) {
            i++;
        } else {
            mDropList[i] = mDropList[mNumActiveDrops - 1];
            mNumActiveDrops--;
        }
    }

    int spawnIndex = -1;
    if (randomBelow(mNumActiveCrystals) / cSplashToggles::NumIceCrystals() <
            cSplashToggles::PercentageIceCrystalSpawnChance() &&
        mNumActiveCrystals > 0) {
        spawnIndex = SplashBits() % mNumActiveCrystals;
    }

    for (int j = 0; j < mNumActiveCrystals;) {
        mCrystalList[j].update(mLastCameraSpeed);
        if (mCrystalList[j].active()) {
            if (spawnIndex == j && mCrystalList[j].mNumSpawned < cSplashToggles::MaxSpawnPerCrystal()) {
                mCrystalList[j].mNumSpawned++;
                const t2Vector& size = mCrystalList[j].mSize * 0.6f;
                if (size.x > cSplashToggles::DropMinSize() && size.y > cSplashToggles::DropMinSize()) {
                    AddDrop(mCrystalList[j].mPosition, size);
                }
            }
            j++;
        } else {
            mCrystalList[j] = mCrystalList[mNumActiveCrystals - 1];
            mNumActiveCrystals--;
        }
    }
}

// Draws the view's drops and ice crystals over the screen, offset by the viewport's corner.
void cSplashManager::render()
{
    if (cSplashToggles::m_Enable && cSplashToggles::m_Render) {
        if (HUDWorld->Indoors) {
            reset();
        } else {
            cGraphicsMan* graphics = &HUDWorld->Graphics;
            int i;
            graphics->PushViewport();
            t2Vector offset(0.0f, 0.0f); // ONLINE: the HUD's whole screen
            graphics->SetViewportOrthographic(0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f, true, false);
            graphics->PushView();
            graphics->SetView(t4Matrix::Identity);
            graphics->PushDrawState();
            graphics->SetDefaultDrawState();
            graphics->SetDrawLayer(8);
            graphics->SetPixelTest(2, 0, 0);
            graphics->SetAlphaSort(0, 0);
            graphics->SetDepthMask(1);
            for (i = 0; i < mNumActiveDrops; i++) {
                mDropList[i].render(offset);
            }
            for (i = 0; i < mNumActiveCrystals; i++) {
                mCrystalList[i].render(offset);
            }
            graphics->PopDrawState();
            graphics->PopView();
            graphics->PopViewport();
        }
    }
}

// 95.48%, see docs/problematic_functions.md: retail loads the 0.0f after the vector subtraction.
// Queues splashes for an impact near the camera while it snows hard enough: more for a nearer and faster one.
void cSplashManager::ReportImpactLocal(float speed, const t4Vector& position)
{
    float lo = 0.0f, hi = 1.0f;
    float nearness = hi - ~(mLastCameraPosition - position) / cSplashToggles::FarthestImpactDistance();
    if (nearness > lo && mLastSnowfallIntensity > cSplashToggles::MinimumSnowfallForImpacts()) {
        float intensity = bracket(lo,
                                  (speed * 0.036f - cSplashToggles::LowestImpactItensity()) /
                                      (120.0f - cSplashToggles::LowestImpactItensity()),
                                  hi);
        mNumSplashesToAdd += tickStep(nearness * intensity * cSplashToggles::ImpactMultiplier());
    }
}

// Heavier snow and a faster camera queue more splashes.
void cSplashManager::ReportSnowfall(float intensity)
{
    mLastSnowfallIntensity = intensity;
    if (intensity > cSplashToggles::LowestSnowfallAmount()) {
        mNumSplashesToAdd += tickStep(intensity) * (mLastCameraSpeed + 10.0f) * (cSplashToggles::SnowfallMultiplier() * (1.0f / 130.0f));
    }
}

// ---- The settings, as the game sets them (render/bxshadow.cpp, render/vifpacket.cpp)

int cSplashToggles::m_Enable = 1;
int cSplashToggles::m_Render = 1;
int cSplashToggles::m_NumDrops = 30;
int cSplashToggles::m_NumIceCrystals = 24;
float cSplashToggles::m_PercentageIceCrystal = 0.6f;
float cSplashToggles::m_PercentageIceCrystalSpawnChance = 0.01f;
int cSplashToggles::m_IceCrystalMinGrouping = 1;
int cSplashToggles::m_IceCrystalMaxGrouping = 3;
int cSplashToggles::m_MaxSpawnPerCrystal = 2;
float cSplashToggles::m_FarthestImpactDistance = 450.0f;
float cSplashToggles::m_LowestImpactItensity = 105.0f;
float cSplashToggles::m_MinimumSnowfallForImpacts = 1.0f;
float cSplashToggles::m_ImpactMultiplier = 1.1f;
float cSplashToggles::m_LowestSnowfallAmount = 1.5f;
float cSplashToggles::m_SnowfallMultiplier = 0.015f;
float cSplashToggles::m_MinVelocityForPushoff = 50.0f;
float cSplashToggles::m_DropMinLifeSpan = 6.0f;
float cSplashToggles::m_DropMaxLifeSpan = 9.0f;
float cSplashToggles::m_DropMinSize = 4.0f;
float cSplashToggles::m_DropMaxSize = 6.0f;
float cSplashToggles::m_DropMaxWidthHeightDifference = 10.0f;
float cSplashToggles::m_DropMinVelocityJiggleX = -0.03f;
float cSplashToggles::m_DropMaxVelocityJiggleX = 0.03f;
float cSplashToggles::m_DropMinVelocityJiggleY = -0.01f;
float cSplashToggles::m_DropMaxVelocityJiggleY = 0.04f;
float cSplashToggles::m_DropMinSizeGrowth = -0.03f;
float cSplashToggles::m_DropMaxSizeGrowth = 0.07f;
float cSplashToggles::m_DropMinPushOffSpeed = 0.02f;
float cSplashToggles::m_DropMaxPushOffSpeed = 0.07f;
float cSplashToggles::m_DropMaxVelocity = 6.0f;
float cSplashToggles::m_DropMinVelocityUsage = 0.0f;
float cSplashToggles::m_DropMaxVelocityUsage = 1.0f;
float cSplashToggles::m_DropMaxRotationChange = 360.0f;
float cSplashToggles::m_CrystalGroupSpacingX = 18.0f;
float cSplashToggles::m_CrystalGroupSpacingY = 14.0f;
float cSplashToggles::m_CrystalMinLifeSpan = 8.0f;
float cSplashToggles::m_CrystalMaxLifeSpan = 12.0f;
float cSplashToggles::m_CrystalMinSize = 6.0f;
float cSplashToggles::m_CrystalMaxSize = 10.0f;
float cSplashToggles::m_CrystalMaxWidthHeightDifference = 15.0f;
float cSplashToggles::m_CrystalMinVelocityJiggleX = -0.01f;
float cSplashToggles::m_CrystalMaxVelocityJiggleX = 0.01f;
float cSplashToggles::m_CrystalMinVelocityJiggleY = 0.0f;
float cSplashToggles::m_CrystalMaxVelocityJiggleY = 0.025f;
float cSplashToggles::m_CrystalMinJiggleTime = 1.5f;
float cSplashToggles::m_CrystalMaxJiggleTime = 4.0f;
float cSplashToggles::m_CrystalMinSizeGrowth = -0.05f;
float cSplashToggles::m_CrystalMaxSizeGrowth = 0.1f;
float cSplashToggles::m_CrystalMinPushOffSpeed = 0.02f;
float cSplashToggles::m_CrystalMaxPushOffSpeed = 0.02f;
float cSplashToggles::m_CrystalMaxVelocity = 5.0f;
float cSplashToggles::m_CrystalMaxRotationChange = 360.0f;
tARGB cSplashToggles::m_DropTintMin(0.6f, 0.8f, 0.85f, 1.0f);
tARGB cSplashToggles::m_DropTintMax(0.8f, 0.8f, 0.85f, 1.0f);
tARGB cSplashToggles::m_CrystalTintMin(0.6f, 0.8f, 0.85f, 1.0f);
tARGB cSplashToggles::m_CrystalTintMax(0.8f, 0.8f, 0.85f, 1.0f);

// visualfx/cheatfx_init.cpp, and the start of the effects' stream (visualfx/boardsparkfx.cpp)
t2Vector kSplashScreenCenter(320.0f, 240.0f);
unsigned int gSplashRandSeed = 0x47CCB19;

} // namespace ssx::online::ssx3::game
