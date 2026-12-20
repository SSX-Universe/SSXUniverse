// Copied from SSX 3 (the decomp's src/visualfx/boardwakefx.h).
#ifndef VISUALFX_BOARDWAKEFX_H
#define VISUALFX_BOARDWAKEFX_H

#include "common.h"
#include "vector.h"
#include "outside.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {
class cReplayFramePtr;

// One vertex of a wake strip. The PSP's tBoardWakeVertex is 0x20; the PS2 one has tBxVertex's layout and
// member names (0x30), so the PSP names aren't used.
struct tBoardWakeVertex {
    /* 0x00 */ float u;
    /* 0x04 */ float v;
    /* 0x08 */ float one;
    /* 0x0C */ float pad;
    /* 0x10 */ unsigned int r;
    /* 0x14 */ unsigned int g;
    /* 0x18 */ unsigned int b;
    /* 0x1C */ unsigned int a;
    /* 0x20 */ t4Vector p;
};

// Smooth noise over the given number of octaves (PSP name and signature; the unit it belongs to isn't known).
float perlinNoise(float x, int octaves);

// One segment line of a wake (PSP names; five velocities on the PS2, four on the PSP). Size 0x70.
struct tWakeLine {
    /* 0x00 */ t4Vector mVel[5];
    /* 0x50 */ t4Vector mAngleCorrection;
    /* 0x60 */ float mExtraInitalVelocityFactor;
    /* 0x64 */ float mAge;
};

// The snow spray behind a board (PSP names). The PS2 has five vertex strips (four on the PSP). Its pointer to
// the shared cRider is at 0x0. Only the members used by decompiled code are declared.
class cBoardWakeFX : virtual public cRider {
public:
    void update();
    void render();
    class cWakeParams {
    public:
        void Clear();

        /* 0x00 */ t4Vector mUp;
        /* 0x10 */ t4Vector mSide;
        /* 0x20 */ t4Vector mForward;
        /* 0x30 */ float mSpeed;
        /* 0x34 */ float mAlpha;
        /* 0x38 */ float mVeryTightTurn;
        /* 0x3C */ char Unknown3C[0x4];
    };

    cBoardWakeFX();
    virtual ~cBoardWakeFX();
    void reset();
    // July 17 names (.gnu.linkonce.t); nothing calls them in retail.
    void createSeg(const tSurfData* surface, const t4Vector& pos);
    void fillCurrentSeg(const t4Vector& pos, const t4Vector& unused, float extraVelocityFactor);
    bool IsWakeActive() { return mNumWakeLines > 0; }
    // The current wake line's last segment velocity.
    t4Vector GetChunkySprayVelocity() { return mWakeLines[mCurrentWakeLine].mVel[mWakeLineSegs - 1]; }

    /* 0x04 */ int mNumWakeLines;
    /* 0x08 */ int mCurrentWakeLine;
    /* 0x0C */ tWakeLine* mWakeLines;
    /* 0x10 */ tBoardWakeVertex* mWakeVerts[5];
    /* 0x24 */ float mPreCalculatedGravityMultiplier[5];
    /* 0x38 */ float mWakeRandomnessSeed;
    /* 0x3C */ bool mWasSpraying;
    /* 0x40 */ int mWakeLength;
    /* 0x50 */ t4Vector mLastWakePos;
    /* 0x60 */ cWakeParams mWakeParams;
    /* 0xA0 */ tARGB mGroundColour;
    /* 0xB0 */ bool mLeanPositive;
    /* 0xB4 */ int mWakeLineSegs;
    /* 0xB8 */ int mWakeMaxNumLines;
    /* 0xBC */ float mWakeLife;
};

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_BOARDWAKEFX_H */
