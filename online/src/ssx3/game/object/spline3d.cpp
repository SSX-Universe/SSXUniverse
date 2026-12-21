// Copied from SSX 3 (the decomp's src/object/spline3d.cpp).
#include "common.h"
#include "object/spline3d.h"
#include "outside.h"
#include "util/objectinterface.h"
#include "world/worldcache.h"
#include "render/graphicsman.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

void cSplineSegment::getPos(float distance, t4Vector& pos, t4Vector& dir, t4Vector& ddir) const
{
    float s = distance - mDistance; // the distance into the segment
    float t = ((mInv.x * s + mInv.y) * s + mInv.z) * s + mInv.w;
    float t2 = t * t;
    float t3 = t2 * t;
    float dt = (mInv.x * (s * 3.0f) + 2.0f * mInv.y) * s + mInv.z;
    t4Vector accel(6.0f * t, 2.0f, 0.0f, 0.0f);
    ddir = (mBasisMat * accel) * dt;
    t4Vector point(t3, t2, t, 1.0f);
    pos = mBasisMat * point;
    t4Vector tangent(3.0f * t2, 2.0f * t, 1.0f, 0.0f);
    dir = mBasisMat * tangent;
}

void cSpline::init(tResourceID splineId)
{
    SplineId = splineId;
    Seg = cObjectInterface::getWorld()->getSplineResource(SplineId)->mpStartSegment;
    SegNum = 0;
    Length = calcLength();
}

// Wraps distance into the spline's length, walks to the segment holding it and evaluates that segment.
void cSpline::getPos(float distance, t4Vector& pos, t4Vector& dir, t4Vector& ddir)
{
    distance -= EA::Math::fFloor(distance / Length) * Length;
    while (distance < Seg->getDistance() && Seg->getPrevSegment()) {
        Seg = Seg->getPrevSegment();
        SegNum--;
    }
    while (Seg->getNextSegment() && Seg->getNextSegment()->getDistance() <= distance) {
        Seg = Seg->getNextSegment();
        SegNum++;
    }
    Seg->getPos(distance, pos, dir, ddir);
}

bool cSpline::isVisible() const
{
    tSplineRecord* spline = cObjectInterface::getWorld()->getSplineResource(SplineId);
    t4Vector boxMin(spline->mBoxMin, 1.0f);
    t4Vector boxMax(spline->mBoxMax, 1.0f);
    return GrMan->ClipBoundBox(boxMin, boxMax, GrMan->GetNetMatrix()) != 1;
}

// Draws the visible segments, ten lines each.
void cSpline::draw(const tARGB& colour)
{
    cSplineSegment* segment = getStartSegment();
    int numSegments = getNumSegments();
    cGraphicsMan* graphics = GrMan;
    graphics->SetTexture(-1, 0);
    graphics->SetBlendMode(1);
    for (int i = 0; i < numSegments; i++) {
        if (segment->isVisible()) {
            graphics->RenderSpline(segment->mBasisMat, colour, 10);
        }
        segment = segment->getNextSegment();
    }
}

// The spline's length: where its last segment starts, plus that segment's length.
float cSpline::calcLength()
{
    cSplineSegment* segment = getStartSegment();
    int numSegments = getNumSegments();
    for (int i = 1; i < numSegments; i++) {
        segment = segment->getNextSegment();
    }
    return segment->getDistance() + segment->getLength();
}

// Reads the spline ID and segment number back, then finds that segment again.
bool cSplineSegment::isVisible() const
{
    return GrMan->ClipBoundBox(t4Vector(mBoxMin, 1.0f), t4Vector(mBoxMax, 1.0f),
                                    GrMan->GetNetMatrix()) != 1;
}

} // namespace ssx::online::ssx3::game
