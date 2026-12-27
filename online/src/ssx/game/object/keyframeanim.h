// Copied from SSX (2000)'s decomp (object/keyframeanim.h): changed only to run in SSX Online (// ONLINE:); without replays.
// Keyframed animations of meshes. SSX Tricky's file is a different one: there the classes have virtual functions, a
// frame
// is 0xD0 bytes and the records have other layouts. The names are Tricky's (and SSX 3's); the layouts are this game's,
// from object/keyframeanim.cpp.
#ifndef OBJECT_KEYFRAMEANIM_H
#define OBJECT_KEYFRAMEANIM_H

#include "common.h"
#include "math/matrix.h"
#include "math/vector.h"

namespace ssx::online::ssx1::game {

// One cubic segment of a channel. Size 0x20.
struct tAnimFrameSegment {
    /* 0x00 */ float Coefficients[4];
    /* 0x10 */ float Start;
    /* 0x14 */ float End;
    /* 0x18 */ char Unknown18[0x8]; // nothing reads it

    bool checkTime(float time) const { return time >= Start && time < End; }
    float getValue(float time) const
    {
        return ((Coefficients[0] * time + Coefficients[1]) * time + Coefficients[2]) * time + Coefficients[3];
    }
};

// One channel: its segments. Size 0x8.
struct tAnimFrameChannel {
    /* 0x0 */ int NumSegments;
    /* 0x4 */ ps2::ptr32<tAnimFrameSegment> Segments;
};

// An animation, as far as the frame reads it.
struct tAnimRecord {
    /* 0x00 */ char Unknown00[0x40]; // nothing reads it
    /* 0x40 */ unsigned short ChannelMask; // scale 6-8, angles 3-5, position 0-2
    /* 0x44 */ ps2::ptr32<tAnimFrameChannel> Channels;
};

// A frame's matrix. Retail copies one with eight ld/sd pairs, so the type is 8-byte aligned, unlike t4Matrix
// (16-byte aligned, copied with lq/sq). Descriptive name.
struct alignas(16) tFrameMatrix { // PORT: 16, it is used as a t4Matrix
    tFrameMatrix() {} // an array of them is made with an empty loop
    float M[4][4];
};

// Descriptive name (Tricky's class in this place): one mesh at a time of its animation. Size 0x70, no virtual
// functions.
class cMeshAnimFrame {
public:
    cMeshAnimFrame() { init(); }
    cMeshAnimFrame(const tAnimRecord* record, float time);
    ~cMeshAnimFrame(); // inline in retail: every file that deletes frames has a copy (fe/fe3dobject's is the first)
    void init(); // clears the segment numbers
    void evaluate(const tAnimRecord* record, float time); // moves it to a time of the animation
    void transform(const tFrameMatrix* matrix);
    // The segment that holds the time: the given one, the next, or else one looked for from the start.
    tAnimFrameSegment* nextSegment(int& seg, const tAnimFrameChannel* channel, float time);
    /* 0x00 */ int StateSize; // the replay record's header
    /* 0x04 */ int StateMarker;
    /* 0x08 */ int Seg[9]; // each present channel's current segment
    /* 0x30 */ tFrameMatrix FrameMatrix;
};

} // namespace ssx::online::ssx1::game

#endif /* OBJECT_KEYFRAMEANIM_H */
