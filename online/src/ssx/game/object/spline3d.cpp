// Copied from SSX (2000)'s decomp (object/spline3d.cpp): changed only to run in SSX Online (// ONLINE:); without what is drawn.
#include "common.h"
#include "object/spline3d.h"
#include "math/matrix.h"
#include "object/courseplay.h"

#include <cmath>

namespace ssx::online::ssx1::game {

// SSX Tricky's _Unknown/tu_00251390. In this game a segment's neighbours and a spline's first segment are references
// that getSplineSegment turns into pointers on every use, and a segment says with two flags whether it is the last or
// the first; Tricky's file holds pointers. There is no static initialiser.

// The point at a distance along the spline and the direction there, a unit vector. The distance goes through a cubic
// that gives the curve's parameter, and that through the segment's curve and its derivative.
void cSplineSegment::getPos(float distance, t4vect* position, t4vect* direction) const
{
    float x = distance - Start;
    float t = ((DistanceToT.Vector.X * x + DistanceToT.Vector.Y) * x + DistanceToT.Vector.Z) * x + DistanceToT.Vector.W;
    t4Vector powers;
    powers.Vector.W = 1.0f;
    powers.Vector.Z = t;
    powers.Vector.Y = t * t;
    powers.Vector.X = t * t * t;
    *position = Curve * powers;
    t4Vector derivative;
    derivative.Vector.Z = 1.0f;
    derivative.Vector.Y = t + t;
    derivative.Vector.X = t * t * 3.0f;
    derivative.Vector.W = 0.0f;
    *direction = Curve * derivative;
    *direction = !static_cast<t4Vector&>(*direction);
}

bool cSplineCursor::init(int index)
{
    Index = index;
    Segment = 0;
    Length = 0.0f;
    if (index < 0 || index >= cCoursePlay::Playing->NumRails) {
        return false;
    }
    const tSplineRecord* spline = getRailResource(&gCourseData, Index);
    SplineFlags = spline->Flags;
    // ONLINE: every way from piece to piece that is gone later is gone here first.
    cSplineSegment* segment = getFirstSegment();
    if (!segment || spline->NumSegments < 1 || !segment->isFirst() || segment->Start != 0.0f) {
        return false;
    }
    const cSplineSegment* before = 0;
    for (int i = 0; i < spline->NumSegments; i++) {
        if (!segment || !(segment->Length > 0.0f) || (i > 0 && (segment->isFirst() || getSplineSegment(&gCourseData, &segment->Previous) != before))) {
            return false;
        }
        before = segment;
        if (segment->isLast()) {
            if (i != spline->NumSegments - 1) {
                return false;
            }
        } else {
            segment = getSplineSegment(&gCourseData, &segment->Next);
        }
    }
    if (!before->isLast()) {
        return false;
    }
    Length = calcLength();
    Segment = getFirstSegment();
    return true;
}

cSplineSegment* cSplineCursor::getFirstSegment()
{
    return getSplineSegment(&gCourseData, &getRailResource(&gCourseData, Index)->Segment);
}

// Goes forward to the segment that holds the distance.
cSplineSegment* cSplineCursor::findSegmentForward(float distance)
{
    while (!(distance < Segment->Start + Segment->Length) && !Segment->isLast()) { // ONLINE: stays at the last one
        Segment = getSplineSegment(&gCourseData, &Segment->Next);
    }
    return Segment;
}

// Goes back to it.
cSplineSegment* cSplineCursor::findSegmentBackward(float distance)
{
    while (distance < Segment->Start && !Segment->isFirst()) { // ONLINE: stays at the first one
        Segment = getSplineSegment(&gCourseData, &Segment->Previous);
    }
    return Segment;
}

void cSplineCursor::getPos(t4vect* position, t4vect* direction, float distance)
{
    if (Length <= distance) { // ONLINE: at once, as taking it off again and again never ends for one that is very far
        distance = std::isfinite(distance) ? std::fmod(distance, Length) : 0.0f;
    }
    if (distance < Segment->Start) {
        findSegmentBackward(distance);
    } else if (Segment->Start + Segment->Length < distance) {
        findSegmentForward(distance);
    }
    Segment->getPos(distance, position, direction);
}

float cSplineCursor::calcLength()
{
    float length = 0.0f;
    cSplineSegment* segment = getFirstSegment();
    int count = getRailResource(&gCourseData, Index)->NumSegments;
    for (int i = 0; i < count; i++) {
        length += segment->Length;
        if (i + 1 < count) { // ONLINE: the game looks past the last one
            segment = getSplineSegment(&gCourseData, &segment->Next);
        }
    }
    return length;
}

} // namespace ssx::online::ssx1::game
