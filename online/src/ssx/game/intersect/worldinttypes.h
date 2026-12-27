// Copied from SSX (2000)'s decomp (intersect/worldinttypes.h): changed only to run in SSX Online (// ONLINE:); a model's collision mesh only.
// The layout and most names follow the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp); the members that this game's
// matching functions use are checked by them.
#ifndef INTERSECT_WORLDINTTYPES_H
#define INTERSECT_WORLDINTTYPES_H

#include "common.h"
#include "math/matrix.h"
#include "math/vector.h"

namespace ssx::online::ssx1::game {

// A polygon collision mesh (SSX 3 name; this game's layout, from cWorldIntersectType::IsMeshInt: int face
// indices, no bound boxes).
struct tPolyModelMesh {
    /* 0x00 */ int NumFaces;
    /* 0x04 */ int NumVertices;
    /* 0x08 */ int Unknown08; // nothing sets it: in the file this is the padding after the faces
    /* 0x0C */ ps2::ptr32<int[3]> Face; // three vertex indices per face
    /* 0x10 */ ps2::ptr32<t4Vector> Vertex;
    /* 0x14 */ ps2::ptr32<t4Vector> Normal;
};

} // namespace ssx::online::ssx1::game

#endif /* INTERSECT_WORLDINTTYPES_H */
