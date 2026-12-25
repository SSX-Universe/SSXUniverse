// Copied from SSX Tricky's decomp (main/courseresolve_ps2.h): changed only to run in SSX Online (// ONLINE:).
#ifndef MAIN_COURSERESOLVE_PS2_H
#define MAIN_COURSERESOLVE_PS2_H

#include "common.h"
#include "ai/airefman.h"
#include "math/matrix.h"

namespace ssx::online::tricky::game {
// The course data resolver: it turns the offsets in a loaded course file into pointers. The classes are from the RTTI, the member
// names are ours. Only what decompiled code uses is declared; the virtuals are in the vtable's order, with the slot in the
// comment.

struct tAnimRecord; // object/animrecord.h
struct tInstanceRecord;

// The entries of a texture group's lists: an index, resolved to a pointer.
union tPatchRef {
    int Index;
    ps2::ptr32<tPatchRecord> Pointer;
};
union tInstanceRef {
    int Index;
    ps2::ptr32<tInstanceRecord> Pointer;
};
union tParticleInstanceRef {
    int Index;
    ps2::ptr32<tParticleInstanceRecord> Pointer;
};
union tSplineSegmentRef {
    int Index;
    ps2::ptr32<cSplineSegment> Pointer;
};
union tLightRef {
    int Index;
    ps2::ptr32<tLightRecord> Pointer;
};
union tMaterialRef {
    int Index;
    ps2::ptr32<tMaterialRecord> Pointer;
};

// An INode of the course data (unnamed): the bounds of a part of the course and the offsets of what it holds.
struct tPS2INode {
    /* 0x00 */ float BBoxMin[3];
    /* 0x0C */ float BBoxMax[3];
    /* 0x18 */ float BBoxCenter[3];
    /* 0x24 */ short NumPatchesInside;
    /* 0x26 */ short NumModelsInside;
    /* 0x28 */ short NumModelsAndGemsInside;
    /* 0x2A */ short NumSplinesInside;
    /* 0x2C */ short NumLightsInside;
    /* 0x2E */ short NumLightsCrossing;
    /* 0x30 */ short NumParticleModelsInside;
    /* 0x32 */ char Unknown32[2];
    /* 0x34 */ union {
        int PatchesOffset; // resolved to a pointer
        ps2::ptr32<tPatchRef> Patches;
    };
    /* 0x38 */ union {
        int ModelsOffset; // resolved to a pointer
        ps2::ptr32<ps2::ptr32<tInstanceRecord>> Models;
    };
    /* 0x3C */ union {
        int SplinesOffset; // resolved to a pointer
        ps2::ptr32<tSplineSegmentRef> Splines;
    };
    /* 0x40 */ union {
        int LightsInsideOffset; // resolved to a pointer
        ps2::ptr32<tLightRef> LightsInside;
    };
    /* 0x44 */ union {
        int LightsCrossingOffset; // resolved to a pointer
        ps2::ptr32<tLightRef> LightsCrossing;
    };
    /* 0x48 */ union {
        int ParticleModelsOffset; // resolved to a pointer
        ps2::ptr32<tParticleInstanceRef> ParticleModels;
    };

    // Descriptive name: whether there is nothing in it.
    bool isEmpty() const
    {
        return !NumPatchesInside && !NumModelsInside && !NumModelsAndGemsInside && !NumSplinesInside && !NumLightsInside &&
               !ParticleModelsOffset;
    }
};

enum { kNumINodes = 16 }; // descriptive name: of each texture group

// A texture group of the course data (unnamed): its counts, the offsets of its lists and its 16 INodes.
struct tPS2TGroup {
    /* 0x00 */ float BBoxMin[3];
    /* 0x0C */ float BBoxMax[3];
    /* 0x18 */ float BBoxCenter[3];
    /* 0x24 */ short NumPatches;
    /* 0x26 */ short NumInstances;
    /* 0x28 */ short NumSplines;
    /* 0x2A */ short NumLightsInside;
    /* 0x2C */ short NumLightsCrossing;
    /* 0x2E */ short NumParticleInstances;
    /* 0x30 */ char Unknown30[2];
    /* 0x32 */ short NodesWhollyInView; // a bit for each node, set by clipGroups (descriptive name)
    /* 0x34 */ short NumElements;
    /* 0x36 */ short NodesInView; // the same, with the nodes partly in view (descriptive name)
    /* 0x38 */ union {
        int NodesOffset; // descriptive names: the offset of INodes, resolved to a pointer
        ps2::ptr32<tPS2INode> Nodes;
    };
    /* 0x3C */ union {
        int PatchesOffset; // resolved to a pointer
        ps2::ptr32<tPatchRef> Patches;
    };
    /* 0x40 */ union {
        int InstancesOffset; // resolved to a pointer
        ps2::ptr32<tInstanceRef> Instances;
    };
    /* 0x44 */ union {
        int SplinesOffset; // resolved to a pointer
        ps2::ptr32<tSplineSegmentRef> Splines;
    };
    /* 0x48 */ union {
        int LightsInsideOffset; // resolved to a pointer
        ps2::ptr32<tLightRef> LightsInside;
    };
    /* 0x4C */ union {
        int LightsCrossingOffset; // resolved to a pointer
        ps2::ptr32<tLightRef> LightsCrossing;
    };
    /* 0x50 */ union {
        int ParticleInstancesOffset; // resolved to a pointer
        ps2::ptr32<tParticleInstanceRef> ParticleInstances;
    };
    /* 0x54 */ tPS2INode INodes[kNumINodes];
};

struct tPS2ParticleModel;

struct tPS2ParticleHierarchy;
struct tPS2ParticleMesh;
class cFogVolume;

// A particle model of the course data (unnamed). The models follow each other, each starting with its length.
struct tPS2ParticleModel {
    /* 0x00 */ int Length;
    /* 0x04 */ int NumHierarchies;
    /* 0x08 */ union {
        int HierarchyOffset; // resolved to a pointer
        ps2::ptr32<tPS2ParticleHierarchy> Hierarchies;
    };
    /* 0x0C */ char Unknown0C[4];
    /* 0x10 */ float AnimTime;
    /* 0x14 */ ps2::ptr32<cFogVolume> Volume; // made from it by the fog manager
};

// One hierarchy of a particle model (unnamed, 0x10 bytes): offsets from the hierarchy itself.
struct tPS2ParticleHierarchy {
    /* 0x00 */ int ParentId;
    /* 0x04 */ union {
        int MeshOffset; // resolved to a pointer
        ps2::ptr32<tPS2ParticleMesh> Mesh;
    };
    /* 0x08 */ union {
        int AnimationOffset; // resolved to a pointer
        ps2::ptr32<tAnimRecord> Animation;
    };
    /* 0x0C */ union {
        unsigned int MatrixOffset; // -1 for the identity matrix, else resolved to a pointer
        ps2::ptr32<const t4Matrix> Matrix;
    };
};

// A sphere of a particle mesh (SSX 3's record and member names).
struct tParticleVolumeRecord {
    /* 0x00 */ t3vect m_fvPos;
    /* 0x0C */ t3vect m_fvRGB;
    /* 0x18 */ float m_fRadius;
};

// A particle mesh of the course data (unnamed).
struct tPS2ParticleMesh {
    /* 0x00 */ int Length;
    /* 0x04 */ float BBoxMin[3];
    /* 0x10 */ float BBoxMax[3];
    /* 0x1C */ int Flags;
    /* 0x20 */ int NumVolumes;
    /* 0x24 */ union {
        int VolumeOffset; // resolved to a pointer
        ps2::ptr32<tParticleVolumeRecord> Volumes;
    };
};

} // namespace ssx::online::tricky::game
#include "main/courseresolve_common.h"

namespace ssx::online::tricky::game {
class cCourseResolve_PS2 : public cCourseResolve_Common {
public:
    cCourseResolve_PS2();
    virtual ~cCourseResolve_PS2();
    virtual int ResolveDataHeader(tResolveFile* file); // slot 10
    virtual int ResolveMeshContext(tPS2MeshContext* context); // slot 17
    virtual int ResolveParticleMesh(tPS2ParticleMesh* mesh); // slot 26
};

class cCourseResolve_PS2;
// Descriptive name: resolves the DMA data of all the models, after the file is resolved. Returns a
// kResolve_ value.
int ResolveDataDMA(cCourseResolve_PS2* resolve, const tResolveFile* file);
// Descriptive name: the same for some models (prints "RESOLVING MODELS DMA").
int ResolveModelsDMA(cCourseResolve_PS2* resolve, int count, tModelRecord* models);
// Descriptive name: Resolves the DMA data of a model (prints "RESOLVING MODEL DMA").
int ResolveModelDMA(cCourseResolve_PS2* resolve, tModelRecord* model);
// Descriptive name: Resolves the DMA data of a model's mesh hierarchy (prints "RESOLVING MODEL DMA HEIRARCHIES").
int ResolveModelDMAHierarchies(cCourseResolve_PS2* resolve, int count, tModelMesh* hierarchies, int modelFlags);
// Descriptive name: Resolves the DMA data of each context of a mesh (prints "RESOLVING MESH DMA").
int ResolveMeshDMA(cCourseResolve_PS2* resolve, tPS2Mesh* mesh, int modelFlags);
// Descriptive name: Resolves the DMA data of a mesh context (prints "RESOLVING PS2 MESH CONTEXT DMA").
int ResolveMeshContextDMA(cCourseResolve_PS2* resolve, tPS2MeshContext* context, int modelFlags);
// The debug output of the resolver: empty in the finished game.
void ResolveDebugPrint(const char* format, ...);
// Descriptive name: does nothing, like ResolveDebugPrint. No caller found.
void ResolveDebugPrint2(const char* format, ...);

// Descriptive name: Returns the particle model with the index, 0 if there is none.
tPS2ParticleModel* getParticleModel(cCourseRefMan* man, int index);

} // namespace ssx::online::tricky::game

#endif /* MAIN_COURSERESOLVE_PS2_H */
