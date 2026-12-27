// Copied from SSX (2000)'s decomp (object/keyframeanim.cpp): changed only to run in SSX Online (// ONLINE:); without replays.
#include "common.h"
#include "object/keyframeanim.h"
#include "math/matrix.h"

namespace ssx::online::ssx1::game {

static inline void setIdentity(t4Matrix& m)
{
    m.Rows[0].Vector.X = 1.0f;
    m.Rows[1].Vector.X = 0.0f;
    m.Rows[2].Vector.X = 0.0f;
    m.Rows[3].Vector.X = 0.0f;
    m.Rows[0].Vector.Y = 0.0f;
    m.Rows[1].Vector.Y = 1.0f;
    m.Rows[2].Vector.Y = 0.0f;
    m.Rows[3].Vector.Y = 0.0f;
    m.Rows[0].Vector.Z = 0.0f;
    m.Rows[1].Vector.Z = 0.0f;
    m.Rows[2].Vector.Z = 1.0f;
    m.Rows[3].Vector.Z = 0.0f;
    m.Rows[0].Vector.W = 0.0f;
    m.Rows[1].Vector.W = 0.0f;
    m.Rows[2].Vector.W = 0.0f;
    m.Rows[3].Vector.W = 1.0f;
}

// A frame at a time of an animation.
cMeshAnimFrame::cMeshAnimFrame(const tAnimRecord* record, float time)
{
    init();
    evaluate(record, time);
}

// Each channel starts at its first segment.
void cMeshAnimFrame::init()
{
    memset(Seg, 0, sizeof(Seg));
}

// Descriptive names: whether a record has a channel, and a row set from a vector element by element.
static inline int hasChannel(const tAnimRecord* record,
                             short bit) { return static_cast<short>(record->ChannelMask) & bit; }
static inline void putPosition(t4Matrix& m, const t4Vector& v)
{
    m.Rows[3].Vector.X = v.Vector.X;
    m.Rows[3].Vector.Y = v.Vector.Y;
    m.Rows[3].Vector.Z = v.Vector.Z;
    m.Rows[3].Vector.W = v.Vector.W;
}
static inline void putRow(t4vect& row, const t4vect& v)
{
    row.Vector.X = v.Vector.X;
    row.Vector.Y = v.Vector.Y;
    row.Vector.Z = v.Vector.Z;
    row.Vector.W = v.Vector.W;
}
// Evaluates the animation at time into the frame matrix, which turns the mesh about x, y and then z, scales it and
// moves it to its position.
void cMeshAnimFrame::evaluate(const tAnimRecord* record, float time)
{
    const tAnimFrameChannel* channel = record->Channels;
    unsigned short bit = 1;
    int* seg = Seg;
    t4Matrix& matrix = reinterpret_cast<t4Matrix&>(FrameMatrix);
    float values[9];
    int mask;
    float* value = values;
    for (int i = 0; i < 9; i++, bit <<= 1) {
        if (static_cast<short>(mask = record->ChannelMask) & bit) {
            tAnimFrameSegment* segment = &channel->Segments[*seg];
            if (!segment->checkTime(time)) {
                segment = nextSegment(*seg, channel, time);
            }
            *value++ = segment->getValue(time);
            channel++;
            seg++;
        } else {
            *value++ = 0.0f;
        }
    }
    int scales = record->ChannelMask;
    setIdentity(reinterpret_cast<t4Matrix&>(FrameMatrix));
    if (scales & 0x40) {
        FrameMatrix.M[0][0] = values[6];
    }
    if (scales & 0x80) {
        FrameMatrix.M[1][1] = values[7];
    }
    if (scales & 0x100) {
        FrameMatrix.M[2][2] = values[8];
    }
    if (values[5] != 0.0f) {
        reinterpret_cast<t4Matrix&>(FrameMatrix).rotate(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), values[5]);
    }
    if (values[4] != 0.0f) {
        reinterpret_cast<t4Matrix&>(FrameMatrix).rotate(t4Vector(0.0f, 1.0f, 0.0f, 0.0f), values[4]);
    }
    if (values[3] != 0.0f) {
        reinterpret_cast<t4Matrix&>(FrameMatrix).rotate(t4Vector(1.0f, 0.0f, 0.0f, 0.0f), values[3]);
    }
    t4Vector position(values[0], values[1], values[2], 1.0f);
    putPosition(reinterpret_cast<t4Matrix&>(FrameMatrix), position);
}

// Puts another transform, such as the parent mesh's, in front of the frame's.
void cMeshAnimFrame::transform(const tFrameMatrix* transform)
{
    t4Matrix result = *ps2_ptr_cast<const t4Matrix*>(transform) * reinterpret_cast<t4Matrix&>(FrameMatrix);
    FrameMatrix = *ps2_ptr_cast<const tFrameMatrix*>(&result);
}

// Steps seg to the segment holding time (the next one, else a search from the start); returns it.
tAnimFrameSegment* cMeshAnimFrame::nextSegment(int& seg, const tAnimFrameChannel* channel, float time)
{
    tAnimFrameSegment* segment;
    seg++;
    if (seg < channel->NumSegments) {
        segment = &channel->Segments[seg];
        if (segment->checkTime(time)) {
            return segment;
        }
    }
    segment = &channel->Segments[0];
    for (seg = 0; seg < channel->NumSegments - 1; seg++, segment++) {
        if (segment->checkTime(time)) {
            return segment;
        }
    }
    return segment;
}

} // namespace ssx::online::ssx1::game
