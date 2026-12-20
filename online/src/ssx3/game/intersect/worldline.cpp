// Copied from SSX 3 (the decomp's src/intersect/worldline.cpp).
#include "common.h"
#include "intersect/worldinttypes.h"
#include "intersect/intersectinfo.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// The box is the segment's bounds.
cWorldLine::cWorldLine(const t4Vector& start, const t4Vector& end, float ideal, tIntPrecision precision)
{
    mPrecision = precision;
    p0 = origP0 = start;
    dp = origDp = end - start;
    idealParam = ideal;
    boxMax = t4Vector(end.x < start.x ? start.x : end.x, end.y < start.y ? start.y : end.y,
                      end.z < start.z ? start.z : end.z, 1.0f);
    boxMin = t4Vector(start.x < end.x ? start.x : end.x, start.y < end.y ? start.y : end.y,
                      start.z < end.z ? start.z : end.z, 1.0f);
    boxCenter = (boxMin + boxMax) / 2.0f;
}

} // namespace ssx::online::ssx3::game
