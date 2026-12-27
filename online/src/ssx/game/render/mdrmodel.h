// Copied from SSX (2000)'s decomp (render/mdrmodel.h): changed only to run in SSX Online (// ONLINE:); a loaded file only.
#ifndef RENDER_MDRMODEL_H
#define RENDER_MDRMODEL_H

// The models: an .mdr file has one, a course's .wdr file one for each entry of the course's table. Descriptive names,
// except cMdrModel, which its allocation names.

#include "math/vector.h"

namespace ssx::online::ssx1::game {

struct t4Matrix;
struct tAnimRecord;    // object/keyframeanim.h
struct tInstanceRecord; // object/counternode.h
struct tWorldMaterial; // world/coursedata.h

// One entry of a mesh's list. Size 0x8.
struct tMdrMeshEntry {
    /* 0x0 */ int Count; // of 0x20-byte records
    /* 0x4 */ int Data; // an offset in the file, then an address
};

// A mesh's own transform and its animation: a tAnimRecord.
struct tMdrMeshData {
    /* 0x00 */ char Unknown00[0x42];
    /* 0x42 */ short NumEntries;
    /* 0x44 */ int Entries; // an offset in the file, then the address of the tMdrMeshEntry list
};

struct tMdrMesh {
    // Its animation, 0 for none.
    const tAnimRecord* getAnim() const { return ps2_ptr_cast<const tAnimRecord*>(Data); }

    /* 0x00 */ t3Vector Min; // its box
    /* 0x0C */ t3Vector Max;
    /* 0x18 */ char Unknown18[4];
    /* 0x1C */ int Data; // an offset in the file (0xDEADBEEF for none), then the address of a tMdrMeshData or 0
    /* 0x20 */ int Flags; // bit 0 goes to the test against its polygons (instanceIntersect)
    /* 0x24 */ int Material; // its index in the model's materials
    /* 0x28 */ int Unknown28; // a fence's copy takes it from the instance's mesh, like Material
    /* 0x2C */ int ChainSize; // of its DMA chain, in bytes
    /* 0x30 */ unsigned int Chain; // the address of its DMA chain, on a 128-byte boundary after the mesh
    // The chain's size in the file, then the address of the two doublewords after it: a DMA tag and the UV offset.
    /* 0x34 */ int ChainEnd;
    /* 0x38 */ int Program0; // the two addresses in the chain that stand for the VU1 microprograms
    /* 0x3C */ int Program1;
};

struct tMdrModelFile {
    /* 0x00 */ int NumMeshes;
    /* 0x04 */ int Flags; // bit 0: a node draws it (cMeshAnimNode), renderInstance does not
    /* 0x08 */ int Trailer; // the offset of what follows the meshes: a word, the material count and the materials
    /* 0x0C */ float AnimLength; // 0 for a model that does not move
    /* 0x10 */ t3Vector Scale; // the scale of its points (the fence and the flag divide by X)
    /* 0x1C */ char Unknown1C[8];
    /* 0x24 */ ps2::ptr32<tMdrMesh> Meshes[1]; // NumMeshes of them; offsets in the file, then addresses
};

int* fixupModel(tMdrModelFile* file);
int fixupMesh(tMdrMesh* mesh);
void fixupMeshChain(tMdrMesh* mesh);
int fixupMeshData(tMdrMeshData* data);
tMdrMeshData* getMeshData(tMdrModelFile* file, int index);

} // namespace ssx::online::ssx1::game

#endif /* RENDER_MDRMODEL_H */
