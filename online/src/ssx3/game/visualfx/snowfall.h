// Copied from SSX 3 (the decomp's src/visualfx/snowfall.h).
#ifndef VISUALFX_SNOWFALL_H
#define VISUALFX_SNOWFALL_H

#include "common.h"
#include "object/objnode.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

class cBxReplayFrame;

// The kinds of snow box (PSP enum).
enum eSnowBoxType {
    eSnowBoxFlake = 0,
    eSnowBoxFluff = 1,
};

// The snowfall settings of one view, from the world painter's render state or the debug toggles (PSP layout).
// Size 0x40.
struct tWorldPainterSnowfallParameters {
    /* 0x00 */ float mFlakeRatio;
    /* 0x04 */ float mFlakeWindRatio;
    /* 0x08 */ float mFluffRatio;
    /* 0x0C */ float mFluffWindRatio;
    /* 0x10 */ float mFlakeSize;
    /* 0x14 */ float mWindRotation;
    /* 0x18 */ float mSnowFlurries;
    /* 0x1C */ float mGravityMultiplier;
    /* 0x20 */ float mFlakeColourA;
    /* 0x24 */ float mFlakeColourR;
    /* 0x28 */ float mFlakeColourG;
    /* 0x2C */ float mFlakeColourB;
    /* 0x30 */ float mFluffColourA;
    /* 0x34 */ float mFluffColourR;
    /* 0x38 */ float mFluffColourG;
    /* 0x3C */ float mFluffColourB;
};

// What cSnowBox::render hands to the graphics manager for one box (PSP layout). Size 0x90.
struct tSnowBoxData {
    /* 0x00 */ t4Vector mParticleOffset;
    /* 0x10 */ t4Vector mColour; // R, G, B, A in 0..128 (a tARGB in the PSP build; retail copies it as a quadword)
    /* 0x20 */ int mNumFlakes;
    /* 0x24 */ int mRandSeed;
    /* 0x28 */ int mRandSeed2;
    /* 0x2C */ int mRandSeed3;
    /* 0x30 */ float mMinX;
    /* 0x34 */ float mMinY;
    /* 0x38 */ float mMinZ;
    /* 0x3C */ float mFlakeSize;
    /* 0x40 */ float mMaxX;
    /* 0x44 */ float mMaxY;
    /* 0x48 */ float mMaxZ;
    /* 0x4C */ float mBoxScale;
    /* 0x50 */ t4Matrix mSnowBoxToWorldMatrix;
};

// One box of falling snow (PSP layout). Size 0xC0.
class cSnowBox {
public:
    cSnowBox(int viewNum, eSnowBoxType type, float boxScale, float flakeSize, float opacity, float gravity);
    ~cSnowBox();
    void update(const tWorldPainterSnowfallParameters& params);
    void render(t4Matrix& view, float unknown1, float unknown2, float unknown3);
    void resetWind();
    void updateForCameraPosition(const t4Vector& cameraPos);

    /* 0x00 */ int mViewNum;
    /* 0x04 */ eSnowBoxType mSnowBoxType;
    /* 0x08 */ int mNumFlakes;
    /* 0x0C */ float mBoxScale;
    /* 0x10 */ float mWindScale;
    /* 0x14 */ float mFlakeSize;
    /* 0x18 */ float mOpacity;
    /* 0x1C */ float mGravity;
    /* 0x20 */ t4Vector mOffset;
    /* 0x30 */ t4Vector mWindNext;
    /* 0x40 */ t4Vector mWindLast;
    /* 0x50 */ t4Matrix mBoxMatrix;
    /* 0x90 */ float mCurrentTimeToWindChange;
    /* 0x94 */ float mTotalTimeToWindChange;
    /* 0x98 */ int mRandSeed;
    /* 0x9C */ int mRandSeed2;
    /* 0xA0 */ int mRandSeed3;
    /* 0xA4 */ float mColourR;
    /* 0xA8 */ float mColourG;
    /* 0xAC */ float mColourB;
    /* 0xB0 */ bool mResetWind;
};

class cSnowFall : public cObjNode {
public:
    cSnowFall(const int id);
    virtual ~cSnowFall();
    virtual void update();
    virtual void render();

    static constexpr int kViews = 4; // ONLINE
    void addView(int view);
    /* 0x10 */ cSnowBox* mSnowBoxes[6 * kViews]; // PSP 0xC; six per view
    /* 0x40 */ t4Vector mLastCameraPosition[kViews]; // per view
};

// Inline bodies (their out-of-line copies are in inline/snowfall_2F8168).
} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_SNOWFALL_H */
