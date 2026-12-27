// Copied from SSX (2000)'s decomp (intersect/riderspheretree.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_INTERSECT_RIDERSPHERETREE_H
#define RIDE1_INTERSECT_RIDERSPHERETREE_H

#include "riding.h"

namespace ssx::online::ssx1::ride {
class cBoarderSphereTree;
void getMassProperties(const cBoarderSphereTree* spheres, float& mass, t4Vector& center, float* inertia);
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_INTERSECT_RIDERSPHERETREE_H */
