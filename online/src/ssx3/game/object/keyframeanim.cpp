// Copied from SSX 3 (the decomp's src/object/keyframeanim.cpp).
#include "common.h"
#include "world/chunkresolve.h"
#include "object/keyframeanim.h"
#include "outside.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

// Starts on record at time.
cAnimFrame::cAnimFrame(const tAnimRecord* record, float time)
{
    init();
    setAnimRecord(record);
    update(time);
}

void cAnimFrame::setAnimRecord(const tAnimRecord* record)
{
    AnimRecord = record;
    Vals[0] = record->m_fvTranslation.x;
    Vals[1] = record->m_fvTranslation.y;
    Vals[2] = record->m_fvTranslation.z;
    Vals[3] = record->m_fvRotation.x;
    Vals[4] = record->m_fvRotation.y;
    Vals[5] = record->m_fvRotation.z;
}

void cAnimFrame::init()
{
    MEM_fill(Seg, 0, sizeof(Seg));
    MEM_fill(Vals, 0, sizeof(Vals));
    AnimRecord = 0;
}

cMeshAnimFrame::cMeshAnimFrame(const tAnimRecord* record, float time) : cAnimFrame(record, time)
{
    FrameMatrix = t4Matrix::Identity;
    AnimRecord = record;
    update(time);
}

// The start of the first channel's first segment, or zero when there is none.
float cAnimFrame::getStartTime() const
{
    float time = 0.0f;
    tChannelID* channels = AnimRecord->m_pChannels;
    tChannelRecord* channel = channels[0].m_pChannel;
    if (channels != 0 && channel != 0 && channel->m_Segments.m_pSegment != 0) {
        time = channel->m_Segments.m_pSegment->m_fStart;
    }
    return time;
}

// Evaluates every active channel at time into Vals. update and getDeriv follow the PSP build: its declaration
// order (channel, bit, segment, seg, then the values) gives retail's saved registers.
void cAnimFrame::update(float time)
{
    ps2::ptr32<cAnimChannel>* channel = reinterpret_cast<ps2::ptr32<cAnimChannel>*>(AnimRecord->m_pChannels.get()); // PORT: 4-byte entries (ptr32)
    unsigned int bit = 1;
    cAnimSegment* segment;
    int* seg = Seg;
    float* val = Vals;
    for (int i = 0; i < 16; i++, bit <<= 1, val++) {
        cAnimChannel* current = *channel;
        if (AnimRecord->m_ChannelMask & bit) {
            segment = current->getSegment(*seg);
            if (!segment->checkTime(time)) {
                segment = current->nextSegment(*seg, time);
            }
            *val = segment->getValue(time);
            channel++;
            seg++;
        }
    }
}

// The rates of change of the position (channels 0-2) and the angles (3-5, negated) at time.
void cAnimFrame::getDeriv(float time, t4Vector& pos, t4Vector& rot)
{
    ps2::ptr32<cAnimChannel>* channel = reinterpret_cast<ps2::ptr32<cAnimChannel>*>(AnimRecord->m_pChannels.get()); // PORT: 4-byte entries (ptr32)
    unsigned int bit = 1;
    cAnimSegment* segment;
    int* seg = Seg;
    float vals[16];
    float* val = vals;
    for (int i = 0; i < 16; i++, bit <<= 1, val++) {
        cAnimChannel* current = *channel;
        if (AnimRecord->m_ChannelMask & bit) {
            segment = current->getSegment(*seg);
            if (!segment->checkTime(time)) {
                segment = current->nextSegment(*seg, time);
            }
            *val = segment->getDeriv(time);
            channel++;
            seg++;
        } else {
            *val = 0.0f;
        }
    }
    pos = t4Vector(vals[0], vals[1], vals[2], 0.0f);
    rot = t4Vector(-vals[3], -vals[4], -vals[5], 0.0f);
}

void cMeshAnimFrame::update(float time)
{
    cAnimFrame::update(time);
    t3Vector rot(deg2rad(-Vals[3]), deg2rad(-Vals[4]), deg2rad(-Vals[5]));
    FrameMatrix.makeAnimMat(*reinterpret_cast<const t3Vector*>(Vals), rot);
}

// Applies a matrix to the frame's (PSP name).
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

} // namespace ssx::online::ssx3::game
