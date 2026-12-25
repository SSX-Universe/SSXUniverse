// Copied from SSX Tricky's decomp (object/spline3d.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "ai/airefman.h"
#include "object/splinepathnode.h"
#include "world/coursedata.h"

namespace ssx::online::tricky::game {
// The point at a distance along the spline and the direction there, a unit vector. The distance goes through a cubic
// that gives the curve's parameter, and that through the segment's curve and its derivative.
void cSplineSegment::getPos(float distance, t4vect* position, t4vect* direction) const
{
    float x = (distance - mDistance) * 0.01f;
    const t4vect& cubic = mInv;
    float t = ((cubic.Vector.X * x + cubic.Vector.Y) * x + cubic.Vector.Z) * x + cubic.Vector.W;
    float t2 = t * t;
    t4Vector powers(t2 * t, t2, t, 1.0f);
    *position = mBasisMat * powers;
    t4Vector derivative(t2 * 3.0f, t + t, 1.0f, 0.0f);
    *direction = mBasisMat * derivative;
    *direction = !static_cast<t4Vector&>(*direction);
}

void cSplineCursor::init(int index)
{
    Index = index;
    Segment = gCourseData.Resolver.RefMan.getSpline(index)->mpStartSegment;
    Length = calcLength();
}

// Goes forward to the segment that holds the distance.
cSplineSegment* cSplineCursor::findSegmentForward(float distance)
{
    // ONLINE: once round at most, for one that ends where it begins
    for (int i = 0; Segment->mpNext != 0 && i < Segment->mpSpline->mNumSegments; i++) {
        if (Segment->mDistance <= distance && distance < Segment->mDistance + Segment->mLength) {
            return Segment;
        }
        Segment = Segment->mpNext;
    }
    return Segment;
}

// Goes back to the segment that holds the distance.
cSplineSegment* cSplineCursor::findSegmentBackward(float distance)
{
    for (int i = 0; Segment->mpPrevious != 0 && i < Segment->mpSpline->mNumSegments; i++) {
        if (Segment->mDistance <= distance && distance < Segment->mDistance + Segment->mLength) {
            return Segment;
        }
        Segment = Segment->mpPrevious;
    }
    return Segment;
}

// The point and direction at a distance along the whole path, which starts again at its end.
void cSplineCursor::getPos(t4vect* position, t4vect* direction, float distance)
{
    if (Length <= distance) {
        distance = fmodf(distance, Length); // ONLINE: at once
    }
    if (distance < Segment->mDistance) {
        Segment = findSegmentBackward(distance);
    } else if (Segment->mDistance + Segment->mLength < distance) {
        Segment = findSegmentForward(distance);
    }
    Segment->getPos(distance, position, direction);
}

// The length of the whole path.
float cSplineCursor::calcLength()
{
    float length = 0.0f;
    tSplineRecord* spline = Segment->mpSpline;
    cSplineSegment* segment = spline->mpStartSegment;
    for (int i = 0; segment && i < spline->mNumSegments; i++) { // ONLINE: as far as there are any
        length += segment->mLength;
        segment = segment->mpNext;
    }
    return length;
}

} // namespace ssx::online::tricky::game
