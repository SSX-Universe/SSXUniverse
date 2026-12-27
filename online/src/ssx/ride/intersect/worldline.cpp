// Copied from SSX Tricky's copy in SSX Online (intersect/worldline.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "intersect/worldline.h"

namespace ssx::online::ssx1::ride {
// The box is the segment's bounds (SSX 3's body).
cWorldLine::cWorldLine(const t4Vector& start, const t4Vector& end, float ideal, tIntPrecision precision)
{
    Precision = precision;
    p0 = start;
    dp = end - start;
    idealParam = ideal;
    boxMax.Vector.X = end.Vector.X < start.Vector.X ? start.Vector.X : end.Vector.X;
    boxMax.Vector.Y = end.Vector.Y < start.Vector.Y ? start.Vector.Y : end.Vector.Y;
    boxMax.Vector.Z = end.Vector.Z < start.Vector.Z ? start.Vector.Z : end.Vector.Z;
    boxMax.Vector.W = 1.0f;
    boxMin.Vector.X = start.Vector.X < end.Vector.X ? start.Vector.X : end.Vector.X;
    boxMin.Vector.Y = start.Vector.Y < end.Vector.Y ? start.Vector.Y : end.Vector.Y;
    boxMin.Vector.Z = start.Vector.Z < end.Vector.Z ? start.Vector.Z : end.Vector.Z;
    boxMin.Vector.W = 1.0f;
    boxCenter = (boxMin + boxMax) / 2.0f;
}

float cWorldLine::GetIdealParam() const
{
    return idealParam;
}

} // namespace ssx::online::ssx1::ride
