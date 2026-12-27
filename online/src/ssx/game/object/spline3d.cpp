// Copied from SSX (2000)'s decomp (object/spline3d.cpp): changed only to run in SSX Online (// ONLINE:); a segment only.
#include "common.h"
#include "object/spline3d.h"
#include "math/matrix.h"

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

} // namespace ssx::online::ssx1::game
