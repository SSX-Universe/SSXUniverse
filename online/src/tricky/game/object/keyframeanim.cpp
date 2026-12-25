// Copied from SSX Tricky's decomp (object/keyframeanim.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "math/eamath.h"
#include "bx/math3d.h"
#include "object/keyframeanim.h"

namespace ssx::online::tricky::game {
cAnimFrame::cAnimFrame(const tAnimRecord* record, float time)
{
    init();
    setAnimRecord(record, time);
}

void cAnimFrame::setAnimRecord(const tAnimRecord* record, float time)
{
    AnimRecord = record;
    Vals[0] = record->StartValues[0];
    Vals[1] = record->StartValues[1];
    Vals[2] = record->StartValues[2];
    Vals[3] = deg2rad(record->StartValues[3]);
    Vals[4] = deg2rad(record->StartValues[4]);
    Vals[5] = deg2rad(record->StartValues[5]);
    update(time);
}

void cAnimFrame::init()
{
    memset(Seg, 0, sizeof(Seg));
    memset(Vals, 0, sizeof(Vals));
    AnimRecord = 0;
}

cMeshAnimFrame::cMeshAnimFrame(const tAnimRecord* record, float time) : cAnimFrame(record, time)
{
    FrameMatrix = t4Matrix::Identity;
    AnimRecord = record;
    update(time);
}

// Evaluates every active channel at time into Vals.
void cAnimFrame::update(float time)
{
    tChannelRef* channel = AnimRecord->m_pChannels;
    unsigned int bit = 1;
    float* channelValue = Vals;
    int* seg = Seg;
    for (int i = 0; i < NUM_ANIM_CHANNELS; i++, bit <<= 1, channelValue++) {
        if (AnimRecord->m_ChannelMask & bit) {
            cAnimChannel* current = static_cast<cAnimChannel*>(static_cast<tChannelRecord*>((channel++)->Pointer));
            cAnimSegment* segment = current->getSegment(*seg);
            if (!segment->checkTime(time)) {
                segment = current->nextSegment(*seg, time);
            }
            segment->getValue(time, *channelValue);
            seg++;
        }
    }
}

// The matrix of a position and three angles (radians).
static inline void setFrameMatrix(t4Matrix& matrix, const t4Vector& position, const t3Vector& angles)
{
    float sinX;
    float cosX;
    float sinY;
    float cosY;
    float sinZ;
    float cosZ;
    fSinCos(angles.Vector.X, &sinX, &cosX);
    fSinCos(angles.Vector.Y, &sinY, &cosY);
    fSinCos(angles.Vector.Z, &sinZ, &cosZ);
    float sinXsinY = sinX * sinY;
    float cosXsinZ = cosX * sinZ;
    matrix.Rows[0].Vector.X = cosY * cosZ;
    matrix.Rows[0].Vector.Y = -cosY * sinZ;
    matrix.Rows[0].Vector.Z = sinY;
    matrix.Rows[0].Vector.W = 0.0f;
    matrix.Rows[1].Vector.X = sinXsinY * cosZ + cosXsinZ;
    matrix.Rows[1].Vector.Y = cosX * cosZ - sinXsinY * sinZ;
    matrix.Rows[1].Vector.Z = -sinX * cosY;
    matrix.Rows[1].Vector.W = 0.0f;
    matrix.Rows[2].Vector.X = sinX * sinZ - cosX * sinY * cosZ;
    matrix.Rows[2].Vector.Y = cosXsinZ * sinY + sinX * cosZ;
    matrix.Rows[2].Vector.Z = cosX * cosY;
    matrix.Rows[2].Vector.W = 0.0f;
    matrix.Rows[3].Vector.X = position.Vector.X;
    matrix.Rows[3].Vector.Y = position.Vector.Y;
    matrix.Rows[3].Vector.Z = position.Vector.Z;
    matrix.Rows[3].Vector.W = 1.0f;
}

// Builds the frame matrix from the position and angle channels. The angles of a channel are degrees; one that no channel
// moves is in radians already (setAnimRecord), but the original converts it a second time here.
void cMeshAnimFrame::update(float time)
{
    cAnimFrame::update(time);
    t4Vector position(Vals[0], Vals[1], Vals[2], 1.0f);
    t3Vector angles(-deg2rad(Vals[3]), -deg2rad(Vals[4]), -deg2rad(Vals[5]));
    setFrameMatrix(FrameMatrix, position, angles);
}

// Turns and moves the frame matrix by another.
void cMeshAnimFrame::transform(const t4Matrix& matrix)
{
    FrameMatrix = FrameMatrix * matrix;
}

cCamAnimFrame::cCamAnimFrame(const tAnimRecord* record, float time) : cAnimFrame(record, time)
{
    update(time);
}

void cCamAnimFrame::update(float time)
{
    cAnimFrame::update(time);
}

cAnimSegment* cAnimChannel::nextSegment(int& seg, const float time)
{
    cAnimSegment* segment;
    seg++;
    if (seg < m_NumSegments) {
        segment = getSegment(seg);
        if (segment->checkTime(time)) {
            return segment;
        }
    }
    segment = getSegment(0);
    for (seg = 0; seg < m_NumSegments - 1; seg++, segment++) {
        if (segment->checkEndTime(time)) {
            return segment;
        }
    }
    return segment;
}

} // namespace ssx::online::tricky::game
