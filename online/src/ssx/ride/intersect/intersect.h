// Copied from SSX (2000)'s decomp (intersect/intersect.h, intersect/pointqueries.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_INTERSECT_INTERSECT_H
#define RIDE1_INTERSECT_INTERSECT_H

#include "riding.h"
#include "math/vector.h"
#include "intersect/intersectinfo.h"

namespace ssx::online::ssx1::ride {
class cCourseData;
class cWorldIntersectType;
class cBoarder;
struct tIntHint;
struct tBoarderRenderVector;

// ONLINE: these ask the course (cCourseData in outside.h), whose stage answers from the online engine's ground.

// The nearest hit on the terrain and on the instances with a surface type, or -1. hint is filled with the terrain
// patch that was hit.
float terrainIntersect(cCourseData* table, cWorldIntersectType* test, tIntersectInfo* info, tIntHint* hint);
// The first hit on an instance without a surface type, or -1. ONLINE: also on those that move.
float staticObjectIntersect(cCourseData* table, cWorldIntersectType* test, tIntersectInfo* info);
bool testSolidHit(cCourseData* table, cWorldIntersectType* test, tIntersectInfo* info);
// The nearest point on a rail: its position, direction and surface type.
int findRailCrossing(cCourseData* table, const t4Vector& position, const t4Vector& direction, tIntersectInfo* info);
// A rider hits something: what their hit sets off, and what it is from now on.
void onInstanceCollide(tInstanceRecord* inst, cBoarder* rider, const tCollideInfo* hit, const tIntersectInfo* info);
// The course's light at a point: the ambient colour, and the colours and directions of the three brightest lights.
void getCourseLight(cCourseData* table, const t4vect* position, tBoarderRenderVector* ambient, tBoarderRenderVector* colours, tBoarderRenderVector* directions);
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_INTERSECT_INTERSECT_H */
