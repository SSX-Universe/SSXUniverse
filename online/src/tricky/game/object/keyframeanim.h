// Copied from SSX Tricky's decomp (object/keyframeanim.h): changed only to run in SSX Online (// ONLINE:).
#ifndef OBJECT_KEYFRAMEANIM_H
#define OBJECT_KEYFRAMEANIM_H

#include "common.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "object/animrecord.h"
#include "replay/recordheader.h"

namespace ssx::online::tricky::game {
// Descriptive name: what an animation can move, each one a bit of tAnimRecord::m_ChannelMask.
enum { NUM_ANIM_CHANNELS = 16 };

// Small methods over the segment and channel records.
class cAnimSegment : public tSegmentRecord {
public:
    // The segment's cubic at time, which is held inside the segment.
    void getValue(const float time, float& value) const
    {
        if (time < m_fStart) {
            value = ((m_fvInv[0] * m_fStart + m_fvInv[1]) * m_fStart + m_fvInv[2]) * m_fStart + m_fvInv[3];
        } else if (m_fEnd < time) {
            value = ((m_fvInv[0] * m_fEnd + m_fvInv[1]) * m_fEnd + m_fvInv[2]) * m_fEnd + m_fvInv[3];
        } else {
            value = ((m_fvInv[0] * time + m_fvInv[1]) * time + m_fvInv[2]) * time + m_fvInv[3];
        }
    }
    bool checkTime(const float time) const { return m_fStart <= time && time < m_fEnd; }
    bool checkEndTime(const float time) const { return time < m_fEnd; }
};

class cAnimChannel : public tChannelRecord {
public:
    cAnimSegment* getSegment(int segnum) { return static_cast<cAnimSegment*>(&m_pSegment[segnum]); }
    // Steps seg to the segment holding time (the next one, else a search from the start); returns it.
    cAnimSegment* nextSegment(int& seg, const float time);
};

// A frame of an animation. Only the header and Seg go to the replay; the values are worked out again.

class cAnimFrameState : public cReplayRecordHeader {
public:
    /* 0x08 */ int Seg[NUM_ANIM_CHANNELS]; // each active channel's current segment
    /* 0x48 */ const tAnimRecord* AnimRecord;
    /* 0x4C */ float Vals[NUM_ANIM_CHANNELS];
};

// The values of one animation at a time.
class cAnimFrame : private cAnimFrameState {
public:
    // For the derived classes, the camera nodes and the front end.
    using cAnimFrameState::StateSize;
    using cAnimFrameState::StateMarker;
    using cAnimFrameState::AnimRecord;
    using cAnimFrameState::Vals;

    cAnimFrame() { init(); }
    cAnimFrame(const tAnimRecord* record, float time);
    virtual ~cAnimFrame() {}
    virtual void update(float time);
    void init();
    // Takes another animation and brings it to a time.
    void setAnimRecord(const tAnimRecord* record, float time);
};

// A keyframed animation that also builds a transform matrix for a mesh.
class cMeshAnimFrame : public cAnimFrame {
public:
    cMeshAnimFrame() { init(); }
    cMeshAnimFrame(const tAnimRecord* record, float time);
    void transform(const t4Matrix& matrix);
    virtual ~cMeshAnimFrame() {}
    virtual void update(float time);
    void init() { FrameMatrix = t4Matrix::Identity; }
    const t4Matrix& getFrameMatrix() const { return FrameMatrix; }

    /* 0x90 */ t4Matrix FrameMatrix;
};

// A keyframed camera animation.
class cCamAnimFrame : public cAnimFrame {
public:
    cCamAnimFrame() {}
    cCamAnimFrame(const tAnimRecord* record, float time);
    virtual ~cCamAnimFrame() {}
    virtual void update(float time);
    // The time is not used.
    void setAnimRecord(tAnimRecord* record, float time) { AnimRecord = record; }
    void getPosition(t4Vector& position) const { position = t4Vector(Vals[0], Vals[1], Vals[2], 1.0f); } // channels 0-2
    void getAngles(t3Vector& angles) const { angles = t3Vector(Vals[3], Vals[4], Vals[5]); } // channels 3-5
    void getFocalLength(float& focalLength) const { focalLength = Vals[11]; } // channel 11
};

} // namespace ssx::online::tricky::game

#endif /* OBJECT_KEYFRAMEANIM_H */
