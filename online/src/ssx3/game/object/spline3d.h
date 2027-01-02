// Copied from SSX 3 (the decomp's src/object/spline3d.h).
#ifndef OBJECT_SPLINE3D_H
#define OBJECT_SPLINE3D_H

#include "common.h"
#include "vector.h"
#include "wscript/wscriptman.h"

namespace ssx::online::ssx3::game {

struct tSplineRecord;
class cBxReplayFrame;

// One cubic segment of a spline, as stored in the world data. Size 0x90. Only the members
// used by decompiled code are declared.
class cSplineSegment {
public:
    float getLength() const { return mLength; }
    bool isVisible() const; // PSP name
    // The point, direction and change of direction at distance along the spline (PSP name and signature).
    void getPos(float distance, t4Vector& pos, t4Vector& dir, t4Vector& ddir) const;
    float getDistance() const { return mDistance; }
    cSplineSegment* getNextSegment() const { return mpNext; }
    cSplineSegment* getPrevSegment() const { return mpPrevious; }
    inline cSplineSegment* getStartSegment() const;
    inline int getNumSegments() const;

    /* 0x00 */ char Unknown00[0xC];
    /* 0x0C */ float mLength;
    // The cubic: its coefficient rows, and the cubic giving the curve parameter from the distance into the segment.
    /* 0x10 */ t4Matrix mBasisMat;
    /* 0x50 */ t4Vector mInv;
    // In the world data the links are -1 or not; the chunk resolver points them at the neighbours.
    // PORT: ptr32s (the segment is read in place from the world stream).
    /* 0x60 */ ps2::ptr32<cSplineSegment> mpPrevious;
    /* 0x64 */ ps2::ptr32<cSplineSegment> mpNext;
    /* 0x68 */ ps2::ptr32<tSplineRecord> mpSpline;
    /* 0x6C */ t3Vector mBoxMin; // the segment's bounding box
    /* 0x78 */ t3Vector mBoxMax;
    /* 0x84 */ float mDistance; // distance along the spline where this segment starts
    /* 0x88 */ char Unknown88[0x8];
};

// A spline in the world data.
struct tSplineRecord {
    static constexpr int kAnotherGames = 1 << 30; // ONLINE: of m_iFlags: a rail of another game's course
    /* 0x00 */ _tResourceID m_RID; // PSP name
    /* 0x04 */ t3Vector mBoxMin; // the spline's bounding box
    /* 0x10 */ t3Vector mBoxMax;
    /* 0x1C */ int m_iFlags; // bit 0: a rail you can handplant on (cHandplantControl::init); PSP name
    /* 0x20 */ int mNumSegments;
    /* 0x24 */ ps2::ptr32<cSplineSegment> mpStartSegment; // PORT: ptr32 (file record)
    /* 0x28 */ int m_eSurfaceType; // PSP name
    /* 0x2C */ char Unknown2C[0x4]; // size 0x30; the segments follow
};

// A spline segment's world-data record (PSP names and layout). Size 0x90. In the PSP build cSplineSegment derives
// from it; here cSplineSegment still declares the same members under its own names.
struct tSplineSegmentRecord {
    /* 0x00 */ int m_iIntersect[3];
    /* 0x0C */ float m_fLength;
    /* 0x10 */ t4Matrix m_fmBasisMat; // the cubic's coefficient rows
    /* 0x50 */ t4Vector m_fvInv;
    /* 0x60 */ ps2::ptr32<tSplineSegmentRecord> m_PrevSeg; // PORT: ptr32s (file record)
    /* 0x64 */ ps2::ptr32<tSplineSegmentRecord> m_NextSeg;
    /* 0x68 */ ps2::ptr32<tSplineRecord> m_Parent;
    /* 0x6C */ t3Vector m_fvMin;
    /* 0x78 */ t3Vector m_fvMax;
    /* 0x84 */ float m_fDistance;
    /* 0x88 */ char m_PadBytes[0x8];
};

static_assert(sizeof(cSplineSegment) == 0x90, "a world stream record");
static_assert(sizeof(tSplineRecord) == 0x30, "a world stream record");
static_assert(sizeof(tSplineSegmentRecord) == 0x90, "a world stream record");

inline cSplineSegment* cSplineSegment::getStartSegment() const { return mpSpline->mpStartSegment; }
inline int cSplineSegment::getNumSegments() const { return mpSpline->mNumSegments; }

struct tARGB;

// A spline placed in the world. Only the members used by decompiled code are declared.
class cSpline {
public:
    float getLength() const { return Length; }
    bool isVisible() const; // PSP name
    cSplineSegment* getStartSegment() { return Seg->getStartSegment(); }
    int getNumSegments() { return Seg->getNumSegments(); }
    void init(tResourceID splineId);
    float calcLength();
    void draw(const tARGB& colour);
    // The point, direction and change of direction at distance along the spline (PSP name).
    void getPos(float distance, t4Vector& pos, t4Vector& dir, t4Vector& ddir);

    // The saved state (cSplineState in the PSP build).
    /* 0x00 */ tResourceID SplineId;
    /* 0x04 */ int SegNum;
    /* 0x08 */ cSplineSegment* Seg;
    /* 0x0C */ float Length;
};

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_SPLINE3D_H */
