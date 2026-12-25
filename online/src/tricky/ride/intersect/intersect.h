// Copied from SSX Tricky's decomp (intersect/intersect.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_INTERSECT_INTERSECT_H
#define RIDE_INTERSECT_INTERSECT_H

#include "riding.h"
#include "math/vector.h"
#include "intersect/intersectinfo.h"
#include "render/graphicstypes.h"

namespace ssx::online::tricky::ride {
// Tricky's versions of SSX 3's intersect/intersect.cpp: intersection tests against the whole course.

class cCourseData;
class cWorldIntersectType;
class cBoarder;
struct tIntHint;

// ONLINE: these ask the course (cCourseData in outside.h), whose stage answers from the online engine's ground.

// The nearest point on a rail within 300 of a point: its position, direction and surface type. The third argument isn't read.
bool splineIntersect(cCourseData* table, const t4Vector& position, const t4Vector& direction, tIntersectInfo* info);
// The nearest hit on the terrain and on the instances with a surface type, or -1.
float terrainIntersect(cCourseData* table, cWorldIntersectType* test, tIntersectInfo* info, tIntHint* hint);
// A hit on an instance without a surface type, or -1. ONLINE: also on those that move (cControllerNode::intersectInstance).
float staticObjectIntersect(cCourseData* table, cWorldIntersectType* test, tIntersectInfo* info);
// Whether the way is blocked: by the terrain, or by an instance that is solid and has a mass.
bool hitsSolid(cCourseData* table, cWorldIntersectType* test, tIntersectInfo* info);
// A rider hits something: what their hit sets off, and what it is from now on (cControllerNode, object/railmannode.cpp).
void onInstanceCollide(tInstanceRecord* inst, cBoarder* rider, const tCollideInfo* hit, const tIntersectInfo* info);

// The course's light at a point: the ambient colour, and the colours and directions of the three brightest lights.
void getLightsAt(cCourseData* table, const t4vect* position, tARGB* ambient, tARGB* colours, t4Vector* directions);

} // namespace ssx::online::tricky::ride

#endif /* RIDE_INTERSECT_INTERSECT_H */
