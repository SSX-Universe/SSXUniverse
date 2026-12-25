// Copied from SSX Tricky's decomp (main/courseresolve_common.h): changed only to run in SSX Online (// ONLINE:).
// Descriptive file name (the real one isn't known).
#ifndef MAIN_COURSERESOLVE_COMMON_H
#define MAIN_COURSERESOLVE_COMMON_H

#include "ai/airefman.h"

namespace ssx::online::tricky::game {
// The inline functions have out-of-line copies in main/courseresolve_common (#pragma implementation in the .cpp).

struct tPS2TGroup;
struct tPS2TGroupData;
struct tResolveFile;
struct tPS2INode;
struct tModelRecord;
struct tModelMesh;
struct tPS2Mesh;
struct tPS2MeshContext;
struct tAnimRecord;
struct tChannelRecord;
struct tPS2ParticleModel;
struct tPS2ParticleHierarchy;
struct tPS2ParticleMesh;
struct tPS2Camera;
struct tMaterialRecord;

// Descriptive names: tResolveFile::Format, after the texts that ResolveDataHeader prints for each.
enum tResolveFormat { kResolveFormat_Generic = 0, kResolveFormat_PS2 = 1, kResolveFormat_XBox = 2, kResolveFormat_NGC = 3 };

// Descriptive names: what the functions that resolve a whole file return.
enum {
    kResolve_Ok = 0,
    kResolve_Failed = 1,
    kResolve_NoGroups = 3,
    kResolve_NoFile = 4,
    kResolve_TooManyModels = 6
};

// Descriptive names: the most models a course may have, and the room for its material blocks and texture flips.
enum { kMaxModels = 4000, kMaxMaterialBlocks = 4000, kMaxTextureFlips = 1000 };

// Descriptive name: an offset from base as a pointer. The members of the course's file hold offsets until they are
// resolved.
template <class T>
inline T* addOffset(T* offset, const void* base)
{
    return ps2_ptr_cast<T*>(ps2_ptr_cast<int>(offset) + ps2_ptr_cast<int>(base));
}
template <class T>
inline T* addOffset(ps2::ptr32<T> offset, const void* base)
{
    return ps2_ptr_cast<T*>(ps2_ptr_cast<int>(offset) + ps2_ptr_cast<int>(base));
}

class cCourseResolve_Common {
public:
    cCourseResolve_Common();
    virtual ~cCourseResolve_Common();
    virtual void InitCopy_(); // slot 1
    virtual void Init_(); // slot 2
    virtual void InitCopy2_(); // slot 3
    virtual int ResolveData_(tPS2TGroupData* data, tResolveFile* file); // slot 4
    virtual int ResolveGrouplessData_(tResolveFile* file); // slot 5
    virtual int ResolveTGroupHeader(tPS2TGroupData* data, tResolveFile* file); // slot 6
    virtual int ResolveTGroups(tPS2TGroupData* data); // slot 7
    virtual int ResolveTGroup(tPS2TGroup* group); // slot 8
    virtual int ResolveINode(int base, tPS2INode* node); // slot 9
    virtual int ResolveDataHeader(tResolveFile* file); // slot 10
    virtual int ResolveInstances(int count, tInstanceRecord* instances); // slot 11
    virtual int ResolveModelPointers(int count, int* pointers, int offset); // slot 12
    virtual int ResolveModels(int count, tModelRecord* models); // slot 13
    virtual int ResolveModel(tModelRecord* model); // slot 14
    virtual int ResolveModelHierarchies(int count, tModelMesh* hierarchies); // slot 15
    virtual int ResolveMesh(tPS2Mesh* mesh); // slot 16
    virtual int ResolveMeshContext(tPS2MeshContext* context); // slot 17
    virtual int ResolveMaterialBlocks(int count, int* blocks); // slot 18
    virtual int ResolveAnimation(tAnimRecord* animation); // slot 19
    virtual int ResolveChannel(tChannelRecord* channel); // slot 20
    virtual int ResolveParticleInstances(int count, tParticleInstanceRecord* instances); // slot 21
    virtual int ResolveParticleModelPointers(int count, int* pointers, int offset); // slot 22
    virtual int ResolveParticleModels(int count, tPS2ParticleModel* models); // slot 23
    virtual int ResolveParticleModel(tPS2ParticleModel* model); // slot 24
    virtual int ResolveParticleModelHierarchies(int count, tPS2ParticleHierarchy* hierarchies); // slot 25
    virtual int ResolveParticleMesh(tPS2ParticleMesh* mesh); // slot 26
    virtual int ResolveSplines(int count, tSplineRecord* splines, cSplineSegment* segments); // slot 27
    virtual int ResolveSplineSegments(int count, tSplineRecord* splines, cSplineSegment* segments); // slot 28
    virtual int ResolveCameraPointers(int count, int* pointers, int offset); // slot 29
    virtual int ResolveCameras(int count, tPS2Camera* cameras); // slot 30
    virtual int ResolveCamera(tPS2Camera* camera); // slot 31
    virtual int ResolveMaterials(int count, tMaterialRecord* materials); // slot 32
    virtual int ResolveMaterial(tMaterialRecord* material); // slot 33
    virtual int ResolveHashTable(tCourseHashTable* hash); // slot 34

    // Descriptive name: Returns the model with the index, 0 if there is none.
    void* getModel(int index);

    // Descriptive name: returns the table of patch groups.
    tPS2TGroupData* getTable() { return RefMan.Table; }
    // Descriptive name: Returns the course file's header.
    tResolveFile* getHeader() { return RefMan.Header; }
    // Descriptive name: Returns the table's entries.
    tPS2TGroupEntry* getEntries() { return RefMan.Table->TGroupEntries; }
    // Descriptive name: Returns the table's patch groups.
    tPS2TGroupRef* getGroups() { return RefMan.Table->TGroups; }
    // Descriptive name: Returns the header's player starts.
    tPlayerStartRecord* getPlayerStarts() { return RefMan.Header->PlayerStarts; }
    // Descriptive name: Returns the header's number of player starts.
    int getNumPlayerStarts() { return RefMan.Header->NumPlayerStarts; }
    // Descriptive name: Returns the header's patches.
    tPatchRecord* getPatches() { return RefMan.Header->Patches; }
    // Descriptive name: Returns the header's number of patches.
    int getNumPatches() { return RefMan.Header->NumPatches; }
    // Descriptive name: Returns where the header's models start.
    int getModelData() { return RefMan.Header->ModelsOffset; }
    // Descriptive name: Returns the header's number of models.
    int getNumModels() { return RefMan.Header->NumModels; }
    // Descriptive name: Returns the header's instances.
    tInstanceRecord* getInstances() { return RefMan.Header->Instances; }
    // Descriptive name: Returns the header's number of instances.
    int getNumInstances() { return RefMan.Header->NumInstances; }
    // Descriptive name: Returns where the header's particle models start.
    int getParticleModelData() { return RefMan.Header->ParticleModelsOffset; }
    // Descriptive name: Returns the header's number of particle models.
    int getNumParticleModels() { return RefMan.Header->NumParticleModels; }
    // Descriptive name: Returns the header's particle instances.
    tParticleInstanceRecord* getParticleInstances() { return RefMan.Header->ParticleInstances; }
    // Descriptive name: Returns the header's number of particle instances.
    int getNumParticleInstances() { return RefMan.Header->NumParticleInstances; }
    // Descriptive name: Returns the header's lights.
    tLightRecord* getLights() { return RefMan.Header->Lights; }
    // Descriptive name: the same as getNumLights. No caller found.
    int getLightCount() { return RefMan.Header->NumLights; }
    // Descriptive name: Returns the header's number of lights.
    int getNumLights() { return RefMan.Header->NumLights; }
    // Descriptive name: Returns the header's materials.
    tMaterialRecord* getMaterials() { return RefMan.Header->Materials; }
    // Descriptive name: Returns the header's number of materials.
    int getNumMaterials() { return RefMan.Header->NumMaterials; }
    // Descriptive name: Returns where the header's material blocks start.
    int* getMaterialBlockData() { return RefMan.Header->MaterialBlocks; }
    // Descriptive name: Returns where the header's texture flips start.
    int* getTextureFlipData() { return RefMan.Header->TextureFlips; }
    // Descriptive name: Returns the header's number of material blocks.
    int getNumMaterialBlocks() { return RefMan.Header->NumMaterialBlocks; }
    // Descriptive name: Returns the header's splines.
    tSplineRecord* getSplines() { return RefMan.Header->Splines; }
    // Descriptive name: Returns the header's number of splines.
    int getNumSplines() { return RefMan.Header->NumSplines; }
    // Descriptive name: Returns the header's spline segments.
    cSplineSegment* getSplineSegments() { return RefMan.Header->SplineSegments; }
    // Descriptive name: Returns the header's number of spline segments.
    int getNumSplineSegments() { return RefMan.Header->NumSplineSegments; }
    // Descriptive name: Returns where the header's cameras start.
    int getCameraData() { return RefMan.Header->CamerasOffset; }
    // Descriptive name: Returns the header's number of cameras.
    int getNumCameras() { return RefMan.Header->NumCameras; }
    // Descriptive name: Stores the table of pointers to the material blocks.
    void setMaterialBlocks(void** ptrs) { RefMan.MaterialBlocks = ptrs; }
    // Descriptive name: Returns the table of pointers to the material blocks.
    void** getMaterialBlocks() { return RefMan.MaterialBlocks; }
    // Descriptive name: Returns the material block with the index.
    void* getMaterialBlock(int index) { return RefMan.MaterialBlocks[index]; }
    // Descriptive name: Stores the table of pointers to the texture flips.
    void setTextureFlips(void** ptrs) { RefMan.TextureFlips = ptrs; }
    // Descriptive name: Returns the table of pointers to the texture flips.
    void** getTextureFlips() { return RefMan.TextureFlips; }
    // Descriptive name: Returns the texture flip with the index.
    void* getTextureFlip(int index) { return RefMan.TextureFlips[index]; }
    // Descriptive name: Stores the table of patch groups.
    void setTable(tPS2TGroupData* table) { RefMan.Table = table; }
    // Descriptive name: Stores the course file's header.
    void setHeader(tResolveFile* header) { RefMan.Header = header; }

    /* 0x00 */ cCourseRefMan RefMan; // the tables the data is resolved with
    // vtable pointer at 0x10
};

} // namespace ssx::online::tricky::game

#endif /* MAIN_COURSERESOLVE_COMMON_H */
