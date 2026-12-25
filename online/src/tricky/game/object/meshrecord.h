// Copied from SSX Tricky's decomp (object/meshrecord.h): changed only to run in SSX Online (// ONLINE:).
#ifndef OBJECT_MESHRECORD_H
#define OBJECT_MESHRECORD_H

// The meshes of a loaded course. The member names are the course resolver's debug strings; the ones marked are ours.

#include "math/vector.h"

namespace ssx::online::tricky::game {
// The triangles of a mesh with one material: a DMA packet for the VU1.
struct tPS2MeshContext {
    /* 0x00 */ int Length;
    /* 0x04 */ int MaterialIndex; // in the model's material block
    /* 0x08 */ int Unknown08;
    union {
        /* 0x0C */ int VifOffset;
        /* 0x0C */ ps2::ptr32<char> Data; // descriptive name: the packet, once the course is resolved
    };
    // Descriptive names: where the packet points to the UV offset and to the two VU1 programs. ResolveMeshContextDMA replaces
    // them.
    union {
        /* 0x10 */ int UVOffsetRef;
        /* 0x10 */ ps2::ptr32<unsigned long long> UVOffsetPacket; // RenderModel writes the UV offset here
    };
    /* 0x14 */ int FirstProgramRef;
    /* 0x18 */ int SecondProgramRef;
};

struct tPS2Mesh {
    /* 0x00 */ int Length;
    /* 0x04 */ t3Vector BBoxMin;
    /* 0x10 */ t3Vector BBoxMax;
    /* 0x1C */ int Flags; // bit 0: its triangles have two sides
    /* 0x20 */ int NumContexts;
    /* 0x24 */ int NumFaces;
    /* 0x28 */ ps2::ptr32<ps2::ptr32<tPS2MeshContext>> Contexts; // offsets until resolved: the table from the mesh, each entry from itself
};

} // namespace ssx::online::tricky::game

#endif /* OBJECT_MESHRECORD_H */
