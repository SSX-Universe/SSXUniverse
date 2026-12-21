// Copied from SSX 3 (the decomp's src/world/chunkresolve.h).
#ifndef WORLD_CHUNKRESOLVE_H
#define WORLD_CHUNKRESOLVE_H

// cChunkResolve's inline destructor has its out-of-line copy in inline/chunkresolve_3ADC18 (#pragma implementation).

#include "common.h"
#include "vector.h"
#include "object/instancenode.h"
#include "world/streamman.h"
#include "render/dmautil.h"

namespace ssx::online::ssx3::game {

struct tParticleVolumeRecord;
struct tTextureFlipRecord;

struct tSegmentRecord;

// A segment reference in a loaded chunk: a file offset until it's resolved into a pointer.
union tSegmentID {
    int m_iSegment;
    ps2::ptr32<tSegmentRecord> m_pSegment;
};

// One segment of a channel (PSP names). Size 0x18.
struct tSegmentRecord {
    /* 0x00 */ float m_fvInv[4]; // a t4Vector on the PSP; plain floats here (the PS2 t4Vector is 16-byte aligned)
    /* 0x10 */ float m_fStart;
    /* 0x14 */ float m_fEnd;
};

// Size 0x8.
struct tChannelRecord {
    /* 0x0 */ int m_NumSegments;
    /* 0x4 */ tSegmentID m_Segments;
};

// A particle volume reference: an offset from the start of its mesh record until it's resolved.
union tParticleVolumeID {
    int m_iVolume;
    ps2::ptr32<tParticleVolumeRecord> m_pVolume;
};

// The PSP build has m_ParticleVolumes at 0x24. Only the members used by decompiled code are declared.
struct tParticleMeshRecord {
    /* 0x00 */ char Unknown00[0x1C];
    /* 0x1C */ int m_iNumParticleVolumes; // PSP name (0x20 there)
    /* 0x20 */ tParticleVolumeID m_ParticleVolumes;
};

// One fog sphere of a particle mesh (PSP names and layout). Size 0x1C.
struct tParticleVolumeRecord {
    /* 0x00 */ t3Vector m_fvPos;
    /* 0x0C */ t3Vector m_fvRGB;
    /* 0x18 */ float m_fRadius;
};

// A texture flip (animated texture) reference: -1 for none until it's resolved.
union tTextureFlipID {
    int m_iTextureFlip;
    ps2::ptr32<tTextureFlipRecord> m_pTextureFlip;
};

// A material. The flip data follows the record. Only the members used by decompiled code are declared.
struct tMaterialRecord {
    /* 0x00 */ short m_sTexture;
    /* 0x02 */ short Unknown02[3];
    /* 0x08 */ int Unknown08;
    /* 0x0C */ int Unknown0C; // a texture flip modifier copies it with the record
    /* 0x10 */ tTextureFlipID m_TextureFlip;
};

// The textures of an animated material (PSP name); the texture table follows the record.
struct tTextureFlipRecord {
    int* GetTextureTable() { return reinterpret_cast<int*>(this + 1); }

    /* 0x0 */ int m_iNumTextures;
};

// A texture flip modifier's own copy of an instance's materials (PSP names). Size 0xC4.
struct tTexFlipMaterialBlockRecord {
    /* 0x00 */ int m_iNumMaterials;
    /* 0x04 */ ps2::ptr32<tMaterialRecord> Materials[8];
    /* 0x24 */ tMaterialRecord MaterialRecords[8];
};

// A light halo. Names from the PSP build (the PS2 offsets differ). Only the members used by decompiled code
// are declared.
struct tHaloRecord {
    /* 0x00 */ int m_iIntersect[3]; // as in tLightRecord; the third is the octree's object kind
    /* 0x0C */ unsigned int m_iFlags; // bits 4-6 pick the radius
    /* 0x10 */ t3Vector m_fvColor; // PSP name
    /* 0x1C */ t3Vector m_fvWorldPos;
    /* 0x28 */ t3Vector m_fvMin;
    /* 0x34 */ t3Vector m_fvMax;
    /* 0x40 */ float m_fOcclude[2]; // per view on the PS2 (one float in the PSP build)
};

enum eNEWLightType {
    eNEWLight_Directional = 0,
    eNEWLight_Spot = 1,
    eNEWLight_Point = 2,
    eNEWLight_Ambient = 3,
    eNEWLight_Num = 4,
    eNEWLight_Unknown = 5,
};

// A light. The PS2 build has the flags before the type (the PSP build the other way round). Only the members
// used by decompiled code are declared.
struct tLightRecord {
    /* 0x00 */ int m_iIntersect[3];
    /* 0x0C */ unsigned int m_iFlags;
    /* 0x10 */ eNEWLightType m_eLightType;
    /* 0x14 */ float m_fIntensity;
    /* 0x18 */ float m_fRGBIntensity;
    /* 0x1C */ float m_fMaxDistance;
    /* 0x20 */ t3Vector m_fvColor;
    /* 0x2C */ t3Vector m_fvDirection;
    /* 0x38 */ t3Vector m_fvWorldPos;
    /* 0x44 */ t3Vector m_fvMin;
    /* 0x50 */ t3Vector m_fvMax;
    /* 0x5C */ float Unknown5C; // unnamed in the PSP build; at or above it a spot light is at full strength
    /* 0x60 */ float Unknown60; // unnamed in the PSP build; below it a spot light gives nothing
    /* 0x64 */ char m_cDecayRate;
    /* 0x65 */ char m_cDropOff;
    /* 0x66 */ char Unknown66[0xA]; // pads the record to 0x70 (CreateLights steps by 0x70)
};

class cGame;
class cOcclusionMan;
// The running game and its occlusion manager (unnamed accessors).
cGame* getGame();
cOcclusionMan* getOcclusionMan();
// Takes a loaded chunk of stream data type 21 (unnamed).
void loadRadarCourse(char* data);
// Called when that chunk is unloaded (unnamed).
void unloadRadarCourse(char* data);

// Turns the offsets in a loaded world chunk into pointers. Only the members used by decompiled code are
// declared.
struct tMeshContextRecord;

class bxSphereTree;

// One polygon collision mesh (PSP layout). The four pointers are offsets from the mesh until resolved, and the
// next mesh follows the normals.
struct tPolyModelMesh {
    /* 0x00 */ unsigned short NumFaces;
    /* 0x02 */ unsigned short NumVertices;
    /* 0x04 */ ps2::ptr32<unsigned char> Face; // three indices per face
    /* 0x08 */ ps2::ptr32<struct tPolyBoundBox> Boxes;
    /* 0x0C */ ps2::ptr32<t4Vector> Vertex;
    /* 0x10 */ ps2::ptr32<t4Vector> Normal;
};

// A collision model's polygon meshes (PSP layout).
struct tPolyModelList {
    void init()
    {
        NumMesh = 0;
        MeshPolyModel = 0;
    }

    tPolyModelMesh* getMeshPolyModel(int mesh); // PSP name

    /* 0x0 */ ps2::ptr32<ps2::ptr32<tPolyModelMesh>> MeshPolyModel;
    /* 0x4 */ int NumMesh;
};

// A collision model's sphere trees (PSP layout).
struct tSphTreeList {
    void init()
    {
        NumMesh = 0;
        MeshTree = 0;
    }

    bxSphereTree* getMeshTree(int mesh); // PSP name

    /* 0x0 */ ps2::ptr32<bxSphereTree> MeshTree;
    /* 0x4 */ int NumMesh;
};

// One draw context of a mesh (PSP names). Only the members used by decompiled code are declared.
struct tMeshContextRecord {
    union {
        struct {
            /* 0x0 */ short m_sMaterialIndex;
            /* 0x2 */ short m_sFlags; // PSP name; bit 3 asks for the extra texture state (RenderModel)
        };
        /* 0x0 */ int m_iFlags; // both shorts as one word: bits 17-18 (m_sFlags 1-2) ask for the extra packets (cPS2ChunkResolve)
    };
    /* 0x4 */ int m_iPacketData; // an offset into the model's DMA chains
};

// A mesh context reference: an offset from the start of its model until it's resolved.
union tMeshContextID {
    int m_iContext;
    ps2::ptr32<tMeshContextRecord> m_pContext;
};

// A mesh (PSP names). Only the members used by decompiled code are declared.
struct tMeshRecord {
    /* 0x00 */ t3Vector m_fvMin;
    /* 0x0C */ t3Vector m_fvMax;
    /* 0x18 */ int m_iFlags; // bit 0 is the bool cWorldIntersectType::IsMeshInt takes

    /* 0x1C */ int m_iNumContexts;
    // An offset from the start of the model until the chunk is resolved.
    union {
        /* 0x20 */ int m_iContexts;
        /* 0x20 */ ps2::ptr32<tMeshContextID> m_pContexts;
    };
};

struct tMaterialRecord;
// A material reference: a resource ID until it's resolved into a pointer.
union tMaterialID {
    unsigned int m_uiID; // a tResourceID
    ps2::ptr32<tMaterialRecord> m_pMaterial;
};

// A block of material references; the next block follows the last one. The member names are descriptive.
struct tMaterialBlockRecord {
    /* 0x0 */ int m_iNumMaterials;
    /* 0x4 */ tMaterialID m_Materials[1]; // m_iNumMaterials of them
};

// A channel reference in a loaded chunk: a file offset until it's resolved into a pointer.
union tChannelID {
    int m_iChannel;
    ps2::ptr32<tChannelRecord> m_pChannel;
};

// An animation (PSP names). Size 0x24.
struct tAnimRecord {
    /* 0x00 */ t3Vector m_fvTranslation;
    /* 0x0C */ t3Vector m_fvRotation;
    /* 0x18 */ int m_ChannelMask;
    /* 0x1C */ int m_NumChannels;
    // A file offset until the chunk is resolved.
    union {
        /* 0x20 */ int m_iChannels;
        /* 0x20 */ ps2::ptr32<tChannelID> m_pChannels;
    };
};

struct tParticleInstanceRecord;
struct tSplineRecord;
struct tCollideModelRecord;
class cWorld;

// A mesh, animation or matrix reference of a particle mesh node: an offset from the start of the model until
// it is resolved (union names descriptive; member names from the PSP build).
union tParticleMeshID {
    int m_iParticleMesh;
    ps2::ptr32<tParticleMeshRecord> m_pParticleMesh;
};

union tMeshAnimID {
    int m_iAnim;
    ps2::ptr32<tAnimRecord> m_pAnim;
};

union tParticleMeshMatrixID {
    unsigned int m_uiMatrix; // 0xFFFFFFFF for none
    ps2::ptr32<const t4Matrix> m_pMatrix;
};

// One node of the mesh hierarchy of a particle model (PSP names). Size 0x10.
struct tParticleMeshHeirarchyRecord {
    /* 0x0 */ int m_iParentID;
    /* 0x4 */ tParticleMeshID m_ParticleMesh;
    /* 0x8 */ tMeshAnimID m_ParticleMeshAnim;
    /* 0xC */ tParticleMeshMatrixID m_ParticleMeshMatrix;
};

union tParticleMeshHeirarchyID {
    int m_iMeshHeirarchy;
    ps2::ptr32<tParticleMeshHeirarchyRecord> m_pMeshHeirarchy;
};

union tMeshID {
    int m_iMesh;
    ps2::ptr32<tMeshRecord> m_pMesh;
};

union tMeshMatrixID {
    unsigned int m_uiMatrix; // 0xFFFFFFFF for none
    ps2::ptr32<const t4Matrix> m_pMatrix;
};

// One node of the mesh hierarchy of a model (PSP name; member names as in the particle hierarchy). Size 0x10.
struct tMeshHeirarchyRecord {
    /* 0x0 */ int m_iParentID;
    /* 0x4 */ tMeshID m_Mesh;
    /* 0x8 */ tMeshAnimID m_MeshAnim;
    /* 0xC */ tMeshMatrixID m_MeshMatrix;
};

// The PS2 particle model record. Only the members used by decompiled code are declared.
struct tParticleModelRecord {
    /* 0x00 */ char Unknown00[0x4];
    /* 0x04 */ int m_iNumParticleMeshes;
    /* 0x08 */ tParticleMeshHeirarchyID m_ParticleMeshHeirarchy; // an offset from the record until resolved
};

// The collision settings of one mesh (PSP layout). Size 0xC.
struct tMeshCollideRecord {
    /* 0x0 */ float Mass;
    /* 0x4 */ float Elasticity;
    /* 0x8 */ short Flags;
    /* 0xA */ short SurfaceType; // -1 for none
};

// PORT: the world chunk records are file data (fixed up in place by cChunkResolve), so their pointers are 4-byte
// ps2::ptr32s and they keep their PS2 sizes.
static_assert(sizeof(tModelRecord) == 0x28, "a world chunk record");
static_assert(sizeof(tInstanceRecord) == 0xA0, "a world chunk record");
static_assert(sizeof(tCollideModelRecord) == 0x10, "a world chunk record");
static_assert(sizeof(tCollideRecord) == 0x10, "a world chunk record");
static_assert(sizeof(tMaterialRecord) == 0x14, "a world chunk record");
static_assert(sizeof(tTexFlipMaterialBlockRecord) == 0xC4, "a world chunk record");
static_assert(sizeof(tPolyModelMesh) == 0x14, "a world chunk record");
static_assert(sizeof(tPolyModelList) == 0x8, "a world chunk record");
static_assert(sizeof(tSphTreeList) == 0x8, "a world chunk record");
static_assert(sizeof(tMeshContextRecord) == 0x8, "a world chunk record");
static_assert(sizeof(tMeshRecord) == 0x24, "a world chunk record");
static_assert(sizeof(tMaterialBlockRecord) == 0x8, "a world chunk record");
static_assert(sizeof(tAnimRecord) == 0x24, "a world chunk record");
static_assert(sizeof(tParticleMeshHeirarchyRecord) == 0x10, "a world chunk record");
static_assert(sizeof(tMeshHeirarchyRecord) == 0x10, "a world chunk record");

inline const tMeshCollideRecord& tCollideRecord::meshCollide(int mesh) const
{
    return reinterpret_cast<const tMeshCollideRecord*>(this + 1)[mesh];
}

// A collision record with room for its meshes (PSP layout). Size 0x130.
struct tInstCollideRecord {
    /* 0x00 */ tCollideRecord Collide;
    /* 0x10 */ tMeshCollideRecord Mesh[24];
};

// The PS2 particle instance record (PSP tParticleInstanceRecord, size 0x90). Only the members used by decompiled
// code are declared.
struct tParticleInstanceRecord {
    /* 0x00 */ int m_iIntersect[3];
    // PSP names; the matrix and the bounding sphere are kept as bytes so the record's alignment is unchanged.
    /* 0x0C */ int m_iFlags;
    /* 0x10 */ char m_fmTransform[0x40];
    /* 0x50 */ char m_fvBSphere[0x10];
    /* 0x60 */ char m_RID[0x4];
    // The model's resource ID in the file; a pointer once the chunk is resolved (PSP tParticleModelID).
    union {
        /* 0x64 */ _tResourceID m_ModelRID;
        /* 0x64 */ ps2::ptr32<tParticleModelRecord> m_pModel; // PORT: ptr32 (file record)
    };
    /* 0x68 */ t3Vector m_fvMin; // PSP name
    /* 0x74 */ t3Vector m_fvMax; // PSP name
    /* 0x80 */ char Unknown80[0x4]; // m_pActiveNode in the PSP build
    /* 0x84 */ tInstanceAudio* m_pInstanceAudio;
    /* 0x88 */ char m_PadBytes[8];
};

namespace nash {
class Nash;
}

// Turns the offsets in loaded world chunks into pointers. The virtual order is the PSP build's declaration
// order; the July 17 prototype's cPS2ChunkResolve vtable has 19 slots with resolveMeshContext at slot 8, and
// resolveParticleModel calls slot 15. init/resolve/unresolve aren't in the PSP map: their parameters are
// unknown.
class cChunkResolve {
public:
    cChunkResolve();
    static cChunkResolve* construct();
    // Distance at which a light falls to threshold, by decay rate (1 linear, 2 square root, 3 cube root); name from the PSP class.
    float calcMaxLightDistance(float threshold, tLightRecord* light);

    virtual ~cChunkResolve() {}
    virtual void init(nash::Nash* nash) = 0;
    // Resolves one loaded resource's data in place; returns the data to cache.
    virtual char* resolve(eBxStreamDataType type, tResourceID id, char* data) = 0;
    virtual char* unresolve(eBxStreamDataType type, tResourceID id, char* data) = 0;
    virtual bool resolveModel(tModelRecord* model);
    virtual bool resolveModelHeirarchy(tModelRecord* model);
    virtual bool resolveMesh(tMeshRecord* mesh, tModelRecord* model);
    virtual bool resolveMeshContext(tMeshContextRecord* context, tModelRecord* model) { return true; }
    virtual bool resolveMaterial(tMaterialRecord* material);
    virtual bool resolveMaterialBlocks(int count, tMaterialBlockRecord* blocks);
    virtual bool resolveAnimation(tAnimRecord* anim, void* base);
    virtual bool resolveChannel(tChannelRecord* channel, void* base);
    virtual bool resolveInstance(tInstanceRecord* instance);
    virtual bool resolveParticleModel(tParticleModelRecord* model);
    virtual bool resolveParticleModelHeirarchy(tParticleModelRecord* model);
    virtual bool resolveParticleMesh(tParticleMeshRecord* mesh);
    virtual bool resolveParticleInstance(tParticleInstanceRecord* instance);
    virtual bool resolveSpline(tSplineRecord* spline);
    virtual bool resolveCollideModel(tResourceID id, tCollideModelRecord* model);

    virtual bool resolveHalo(tHaloRecord* halo);
    virtual bool resolveLight(tLightRecord* light);
    virtual bool unresolveLight(tLightRecord* light);

    /* 0x0 */ cWorld* mp_World;
    /* 0x4 */ tCollideRecord* m_pDummyCollideRecord;
    // vtable pointer at 0x8
};

// The PS2 implementation (named by retail's allocation tag; the PSP build's own class is cPspChunkResolve). Size 0x14.
class cPS2ChunkResolve : public cChunkResolve {
public:
    cPS2ChunkResolve() {}
    ~cPS2ChunkResolve();
    virtual void init(nash::Nash* nash);
    virtual char* resolve(eBxStreamDataType type, tResourceID id, char* data);
    virtual char* unresolve(eBxStreamDataType type, tResourceID id, char* data);
    virtual bool resolveModel(tModelRecord* model);
    bool relocateModel(tModelRecord* model); // relocates the model's offset at +0x24
    void purge();
    virtual bool resolveInstance(tInstanceRecord* instance);
    // Unnamed (docs/unnamed_symbols.md): they patch the VU1 DMA chains of a model or an instance.
    bool resolveModelChains(tModelRecord* model);
    bool resolveMeshChains(tMeshRecord* mesh, tModelRecord* model);
    bool resolveContextChain(tMeshContextRecord* context, tModelRecord* model, int index);
    bool resolveInstanceChains(tInstanceRecord* instance);
    tDmaTagVif* resolveChain(tInstanceRecord* instance, tModelRecord* model, tDmaTagVif* chain);
    tDmaTagVif* resolveInstanceChain(tInstanceRecord* instance, tModelRecord* model, tDmaTagVif* chain);

    /* 0xC */ nash::Nash* mp_Nash; // PSP name (cPspChunkResolve); set by init
    /* 0x10 */ int m_iNumImages; // PSP name (cPspChunkResolve); set by init: the world's count of image resources
};

} // namespace ssx::online::ssx3::game

#endif /* WORLD_CHUNKRESOLVE_H */
