// Copied from SSX Tricky's decomp (intersect/worldinttypes.h): changed only to run in SSX Online (// ONLINE:); the collision meshes only.
#ifndef INTERSECT_WORLDINTTYPES_H
#define INTERSECT_WORLDINTTYPES_H

#include "common.h"
#include "math/vector.h"

namespace ssx::online::tricky::game {
// A polygon collision mesh (SSX 3 name; Tricky's layout: int face indices, no bound boxes). Size 0x14.
struct tPolyModelMesh {
    /* 0x00 */ int NumFaces;
    /* 0x04 */ int NumVertices;
    /* 0x08 */ ps2::ptr32<int[3]> Face; // three vertex indices per face
    /* 0x0C */ ps2::ptr32<t4Vector> Vertex;
    /* 0x10 */ ps2::ptr32<t4Vector> Normal;
};

} // namespace ssx::online::tricky::game

#endif /* INTERSECT_WORLDINTTYPES_H */
