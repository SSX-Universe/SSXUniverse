// Copied from SSX Tricky's decomp (intersect/riderspheretree.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_INTERSECT_RIDERSPHERETREE_H
#define RIDE_INTERSECT_RIDERSPHERETREE_H

#include "riding.h"
#include "math/vector.h"

namespace ssx::online::tricky::ride {
class cBoarderSphereTree;

// What intersect/riderspheretree gives other files; the class is in intersect/worldboarder.h.

// Descriptive name: adds up a rider's collision spheres: their mass, its centre and the inertia matrix about it.
void getMassProperties(const cBoarderSphereTree* spheres, float& mass, t4Vector& center, float* inertia);

} // namespace ssx::online::tricky::ride

#endif /* RIDE_INTERSECT_RIDERSPHERETREE_H */
