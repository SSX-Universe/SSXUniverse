// Copied from SSX 3 (the decomp's src/visualfx/airstreamer.h).
#ifndef VISUALFX_AIRSTREAMER_H
#define VISUALFX_AIRSTREAMER_H

#include "common.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

// One segment of an air streamer (PSP name): the streamer's two edge points. 0x20 bytes.
struct tAirStreamerSeg {
    tAirStreamerSeg() {}
    /* 0x00 */ t4Vector l;
    /* 0x10 */ t4Vector r;
};

// The streamers behind a rider in the air (PSP name; a member pair in the PSP's cRiderHandler, a base on the
// PS2). Of the PSP's members only StreamBuf is mapped to the PS2 so far.
// One of cRiderHandler's bases on the PS2. It derives from cRider virtually; its pointer to the shared cRider is
// at 0x0 (its in-charge ctor __14cAirStreamerFXi builds the cRider at 0x20). 0x20 bytes without cRider.
class cAirStreamerFX : virtual public cRider {
public:
    // PSP names.
    cAirStreamerFX();
    ~cAirStreamerFX();
    // PSP names. The PSP's reset(cRider*), update(cRider*, eBoardTrailType) and render(cRider*) take the rider and
    // trail type; on the PS2 cRider is a virtual base, and every caller passes only this.
    void reset();
    void update();
    void render();
    /* 0x04 */ tAirStreamerSeg* StreamBuf;
    /* 0x08 */ int StreamBufHead; // PSP members, at the PSP offset + 4 (the PS2 has the cRider pointer at 0x0)
    /* 0x0C */ int StreamBufLen;
    /* 0x10 */ float mVOffset; // texture scroll
    /* 0x14 */ int mMaxStreamerSegments;
    /* 0x18 */ char Unknown18[0x8];
};

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_AIRSTREAMER_H */
