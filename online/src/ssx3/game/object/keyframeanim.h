// Copied from SSX 3 (the decomp's src/object/keyframeanim.h).
#ifndef OBJECT_KEYFRAMEANIM_H
#define OBJECT_KEYFRAMEANIM_H

#include "common.h"
#include "object/worldrecords.h"
#include "vector.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

struct tAnimRecord;

// The PSP build's classes over the chunk's channel and segment records (no data of their own). Their small
// methods are inline on the PS2; only nextSegment is out of line.
class cAnimSegment : public tSegmentRecord {
public:
    // The segment's cubic at time.
    float getValue(const float time) const
    {
        return ((m_fvInv[0] * time + m_fvInv[1]) * time + m_fvInv[2]) * time + m_fvInv[3];
    }
    bool checkTime(const float time) const { return m_fStart <= time && time < m_fEnd; }
    bool checkEndTime(const float time) const { return time < m_fEnd; }
    // The segment's cubic's derivative at time.
    float getDeriv(const float time) const
    {
        return m_fvInv[0] * (time * 3.0f) * time + (m_fvInv[1] + m_fvInv[1]) * time + m_fvInv[2];
    }
};

class cAnimChannel : public tChannelRecord {
public:
    cAnimSegment* getSegment(int index) { return static_cast<cAnimSegment*>(&m_Segments.m_pSegment[index]); }
    // Steps seg to the segment holding time (the next one, else a search from the start); returns it.
    cAnimSegment* nextSegment(int& seg, const float time);
};

// The current values of one keyframed animation (names from the PSP build). Size 0x88; the retail vtable is
// at 0x00490AF0.
class cAnimFrame {
public:
    cAnimFrame() { init(); }
    cAnimFrame(const tAnimRecord* record, float time);
    virtual ~cAnimFrame() {}
    virtual void update(float time); // slot 2 (0x351538 in cAnimFrame's vtable)
    void init();
    void setAnimRecord(const tAnimRecord* record);
    void getDeriv(float time, t4Vector& pos, t4Vector& rot); // PSP name
    // The animated angles are channels 3-5, negated (inline: cAnimNode::updateMeshVelocity inlines it).
    void getAngles(t4Vector& angles) const
    {
        float x = -Vals[3];
        float y = -Vals[4];
        float z = -Vals[5];
        t4Vector result;
        result.x = x;
        result.y = y;
        result.z = z;
        result.w = 0.0f;
        angles = result;
    }
    float getStartTime() const;
    // Unnamed: write and read the segments (the cAnimFrameState part) to and from a replay frame.

    /* 0x00 */ int Seg[16]; // cAnimFrameState base (PSP): each active channel's current segment
    /* 0x40 */ const tAnimRecord* AnimRecord;
    /* 0x44 */ float Vals[16];
    // vtable pointer at 0x84
};

// A keyframed animation that also builds a transform matrix for a mesh.
class cMeshAnimFrame : public cAnimFrame {
public:
    cMeshAnimFrame() { init(); }
    cMeshAnimFrame(const tAnimRecord* record, float time);
    void init();
    virtual ~cMeshAnimFrame();
    virtual void update(float time); // PSP name: cAnimFrame::update, then the frame matrix from the angles
    void transform(const t4Matrix& matrix); // PSP name
    const t4Matrix& getFrameMatrix() const { return FrameMatrix; } // PSP name (July 17 linkonce)

    /* 0x90 */ t4Matrix FrameMatrix;
};

// A keyframed camera animation. Only what decompiled code uses is declared.
class cCamAnimFrame : public cAnimFrame {
public:
    cCamAnimFrame();
    cCamAnimFrame(const tAnimRecord* record, float time);
    virtual ~cCamAnimFrame() {}
    virtual void update(float time);
    // July 17 linkonce name; the PS2 copy ignores the time.
    void setAnimRecord(tAnimRecord* record, float time) { AnimRecord = record; }
    void getAngles(t3Vector& angles) const; // channels 3-5
    void getPosition(t4Vector& position) const; // channels 0-2
    void getFocalLength(float& focalLength) const; // channel 11
};

// Inline bodies (their out-of-line copies are in inline/keyframeanim_361248).
inline cMeshAnimFrame::~cMeshAnimFrame()
{
}

inline void cMeshAnimFrame::init()
{
    FrameMatrix = t4Matrix::Identity;
}

inline cCamAnimFrame::cCamAnimFrame() {}

inline void cCamAnimFrame::getPosition(t4Vector& position) const
{
    position = t4Vector(Vals[0], Vals[1], Vals[2], 1.0f);
}

inline void cCamAnimFrame::getAngles(t3Vector& angles) const
{
    angles = t3Vector(Vals[3], Vals[4], Vals[5]);
}

inline void cCamAnimFrame::getFocalLength(float& focalLength) const
{
    focalLength = Vals[11];
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_KEYFRAMEANIM_H */
