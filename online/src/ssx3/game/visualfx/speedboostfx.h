// Copied from SSX 3 (the decomp's src/visualfx/speedboostfx.h).
#ifndef VISUALFX_SPEEDBOOSTFX_H
#define VISUALFX_SPEEDBOOSTFX_H

#include "common.h"
#include "vector.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

// One segment of the speed boost trail. The PSP build has t4Vector edges (0x30 bytes); the PS2 is 0x1C.
struct tSpeedBoostTrailSeg {
    /* 0x00 */ float mLength;
    /* 0x04 */ t3Vector mLeft;
    /* 0x10 */ t3Vector mRight;
};

// The streamers behind a rider during a speed boost (PSP names). The PS2 derives it virtually from cRider (the
// PSP passes the rider to each method instead): its pointer to the shared cRider is at 0x0 and the cRider
// follows at 0x3B0, so the members are 4 bytes further on than in the PSP build up to mSpeedBoostTrail.
class cSpeedBoostFX : virtual public cRider {
public:
    // PSP names, by their place after the destructor and their callers (cRiderHandler::resetRiderFX,
    // updateRiderFX, renderRiderFX). The PSP versions take the rider; the PS2 uses its cRider base.
    void update();
    void render();
    void UpdateSpeedBoostTrail(); // PSP name (the PSP passes the rider and the trail type)
    // One streamer segment (PSP name and members).
    struct tSpeedBoostStreamerSeg {
        tSpeedBoostStreamerSeg() {}
        /* 0x00 */ t4Vector l;
        /* 0x10 */ t4Vector r;
    };

    cSpeedBoostFX();
    ~cSpeedBoostFX();
    void reset();

    // virtual base pointer (cRider) at 0x0
    /* 0x004 */ float mTrailLength;
    /* 0x008 */ float mAlpha;
    /* 0x00C */ float mWidth;
    /* 0x010 */ float mVOffset;
    /* 0x014 */ int mSpeedBoostTrailNumSegs;
    /* 0x018 */ float mSpeedBoostTrailCurrentLength;
    /* 0x020 */ t4Vector mSpeedBoostTrailLastPos;
    t4Vector mPortTrailAnchor; // PORT: where the rider was when the trail last got a segment
    /* 0x030 */ int mSpeedBoostTrailCurrentSeg;
    /* 0x040 */ t4Vector mLastSide;
    /* 0x050 */ tSpeedBoostTrailSeg mSpeedBoostTrail[30];
    /* 0x398 */ int mCurrentTexture;
    /* 0x39C */ int mStreamBufHead;
    /* 0x3A0 */ int mStreamBufLen;
    /* 0x3A4 */ int mMaxStreamerSegments;
    /* 0x3A8 */ int mWasInAir; // a bool in the PSP build; lw/sw here
    int mOnlineHands; // ONLINE: 1 if the left hand has the streamer l, -1 if the right one; 0 before the first
    /* 0x3AC */ tSpeedBoostStreamerSeg* mStreamBuf;
};

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_SPEEDBOOSTFX_H */
