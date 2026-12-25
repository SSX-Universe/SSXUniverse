// Copied from SSX Tricky's decomp (main/courseresolve_common.cpp): changed only to run in SSX Online (// ONLINE:).
// Descriptive file name (the real one isn't known).

#include "common.h"
#include "ai/airefman.h"
#include "intersect/patchrecord.h"
#include "main/courseresolve_ps2.h"
#include "util/courseresolve.h"
#include "math/matrix.h"
#include "object/instancerecord.h"
#include "object/materialrecord.h"
#include "render/lightrecord.h"

namespace ssx::online::tricky::game {
cCourseResolve_Common::cCourseResolve_Common()
{
    InitCopy_();
}

cCourseResolve_Common::~cCourseResolve_Common()
{
    InitCopy2_();
}

void cCourseResolve_Common::InitCopy_()
{
    Init_();
}

void cCourseResolve_Common::Init_()
{
    RefMan.Table = 0;
    RefMan.Header = 0;
    RefMan.MaterialBlocks = 0;
    RefMan.TextureFlips = 0;
}

void cCourseResolve_Common::InitCopy2_()
{
    Init_();
}

void* cCourseResolve_Common::getModel(int index)
{
    if (index >= kMaxModels) {
        return 0;
    }
    if (!RefMan.Header) {
        return 0;
    }
    if (!RefMan.Header->ModelPointers) {
        return 0;
    }
    return RefMan.Header->ModelPointers[index];
}

tPS2ParticleModel* getParticleModel(cCourseRefMan* man, int index)
{
    if (index >= kMaxModels) {
        return 0;
    }
    if (!man->Header) {
        return 0;
    }
    if (!man->Header->ParticleModelPointers) {
        return 0;
    }
    return static_cast<tPS2ParticleModel*>(man->Header->ParticleModelPointers[index]);
}

int cCourseResolve_Common::ResolveData_(tPS2TGroupData* data, tResolveFile* file)
{
    void* materialBlocks[kMaxMaterialBlocks]; // only needed while the file is resolved
    void* textureFlips[kMaxTextureFlips];
    if (!data) {
        return kResolve_NoGroups;
    }
    if (!file) {
        return kResolve_NoFile;
    }
    if (file->NumModels > kMaxModels) {
        return kResolve_TooManyModels;
    }
    RefMan.Table = data;
    RefMan.Header = file;
    RefMan.MaterialBlocks = materialBlocks;
    RefMan.TextureFlips = textureFlips;
    if (ResolveDataHeader(file) != 0 && ResolveTGroupHeader(data, file) != 0) {
        return kResolve_Ok;
    }
    return kResolve_Failed;
}

int cCourseResolve_Common::ResolveGrouplessData_(tResolveFile* file)
{
    void* materialBlocks[kMaxMaterialBlocks]; // only needed while the file is resolved
    void* textureFlips[kMaxTextureFlips];
    if (!file) {
        return kResolve_NoFile;
    }
    if (file->NumModels > kMaxModels) {
        return kResolve_TooManyModels;
    }
    RefMan.Header = file;
    RefMan.MaterialBlocks = materialBlocks;
    RefMan.TextureFlips = textureFlips;
    return ResolveDataHeader(file) == 0; // kResolve_Failed or kResolve_Ok
}

int cCourseResolve_Common::ResolveTGroupHeader(tPS2TGroupData* data, tResolveFile* file)
{
    ResolveDebugPrint("RESOLVING TGROUP HEADER");
    ResolveDebugPrint("Version %c.%c.%c", file->Version[0], file->Version[1], file->Version[2]);
    ResolveDebugPrint("%s Endian", file->Format == 0 ? "Little" : "Big");
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "BBox Min", static_cast<double>(data->BBoxMin[0]),
                      static_cast<double>(data->BBoxMin[1]), static_cast<double>(data->BBoxMin[2]));
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "BBox Max", static_cast<double>(data->BBoxMax[0]),
                      static_cast<double>(data->BBoxMax[1]), static_cast<double>(data->BBoxMax[2]));
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "BBox Center", static_cast<double>(data->BBoxCenter[0]),
                      static_cast<double>(data->BBoxCenter[1]), static_cast<double>(data->BBoxCenter[2]));
    ResolveDebugPrint("%-24s  %-5.2f", "TGroup Size", static_cast<double>(data->TGroupSize));
    ResolveDebugPrint("%-24s  %-6d", "TGroup Width", data->TGroupWidth);
    ResolveDebugPrint("%-24s  %-6d", "TGroup Heigth", data->TGroupHeigth);
    ResolveDebugPrint("%-24s  %-6d", "TGroup Num", data->NumTGroups);
    ResolveDebugPrint("%-24s  %-6d", "TGroup NumUsed", data->NumUsed);
    ResolveDebugPrint("%-24s  %-6d", "TGroup NumEmpty", data->NumEmpty);
    ResolveDebugPrint("%-24s  %-6d", "TGroup Num", data->NumTGroups);
    ResolveDebugPrint("%-24s  %-5.2f", "INode Size", static_cast<double>(data->INodeSize));
    ResolveDebugPrint("%-24s  %-6d", "INode Wide", data->INodeWide);
    ResolveDebugPrint("%-24s  %-6d", "INode Num", data->NumINodes);
    ResolveDebugPrint("%-24s  %-6d", "TGroup Entry Offset", ps2_ptr_cast<int>(data->TGroups));
    ResolveDebugPrint("%-24s  %-6d", "TGroup Offset", ps2_ptr_cast<int>(data->TGroupEntries));
    data->TGroups = addOffset(data->TGroups, data);
    data->TGroupEntries = addOffset(data->TGroupEntries, data);
    if (ResolveTGroups(data) == 0) {
        ResolveDebugPrint("ERROR RESOLVING DATA HEADER ");
        return 0;
    }
    ResolveDebugPrint("FINISHED RESOLVING DATA HEADER");
    return 1;
}

int cCourseResolve_Common::ResolveTGroups(tPS2TGroupData* data)
{
    ResolveDebugPrint("RESOLVING TGROUPS");
    tPS2TGroupRef* group = data->TGroups;
    for (int i = 0; i < data->NumTGroups; i++) {
        if (group->Offset != 0) {
            group->Offset += ps2_ptr_cast<int>(data);
            ResolveTGroup(group->Group);
        }
        group++;
    }
    return 1;
}

// Turns the offsets of the group's lists into pointers, and the indices in the lists into pointers to the records.
int cCourseResolve_Common::ResolveTGroup(tPS2TGroup* group)
{
    ResolveDebugPrint("RESOLVING TGROUP");
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "BBox Min", static_cast<double>(group->BBoxMin[0]),
                      static_cast<double>(group->BBoxMin[1]), static_cast<double>(group->BBoxMin[2]));
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "BBox Max", static_cast<double>(group->BBoxMax[0]),
                      static_cast<double>(group->BBoxMax[1]), static_cast<double>(group->BBoxMax[2]));
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "BBox Center", static_cast<double>(group->BBoxCenter[0]),
                      static_cast<double>(group->BBoxCenter[1]), static_cast<double>(group->BBoxCenter[2]));
    ResolveDebugPrint("%-24s  %-6d", "Num Patches", group->NumPatches);
    ResolveDebugPrint("%-24s  %-6d", "Num Instance", group->NumInstances);
    ResolveDebugPrint("%-24s  %-6d", "Num Particle Instance", group->NumParticleInstances);
    ResolveDebugPrint("%-24s  %-6d", "Num Splines", group->NumSplines);
    ResolveDebugPrint("%-24s  %-6d", "Num Lights Inside", group->NumLightsInside);
    ResolveDebugPrint("%-24s  %-6d", "Num Lights Crossing",
                      group->NumLightsInside); // the original prints this one again, not NumLightsCrossing
    ResolveDebugPrint("%-24s  %-6d", "Num Elements", group->NumElements);
    // The lists.
    group->NodesOffset += ps2_ptr_cast<int>(group);
    if (group->PatchesOffset != 0) {
        group->PatchesOffset += ps2_ptr_cast<int>(group);
    }
    if (group->InstancesOffset != 0) {
        group->InstancesOffset += ps2_ptr_cast<int>(group);
    }
    if (group->ParticleInstancesOffset != 0) {
        group->ParticleInstancesOffset += ps2_ptr_cast<int>(group);
    }
    if (group->SplinesOffset != 0) {
        group->SplinesOffset += ps2_ptr_cast<int>(group);
    }
    if (group->LightsInsideOffset != 0) {
        group->LightsInsideOffset += ps2_ptr_cast<int>(group);
    }
    if (group->LightsCrossingOffset != 0) {
        group->LightsCrossingOffset += ps2_ptr_cast<int>(group);
    }
    // The INodes, and then the records that the lists name.
    int i;
    tPS2INode* inode = group->INodes;
    for (i = 0; i < kNumINodes; i++, inode++) {
        ResolveINode(ps2_ptr_cast<int>(group), inode);
    }
    tPatchRef* patch = group->Patches;
    for (i = 0; i < group->NumPatches; i++) {
        patch->Pointer = RefMan.getPatch(patch->Index);
        patch++;
    }
    tInstanceRef* instance = group->Instances;
    for (i = 0; i < group->NumInstances; i++) {
        instance->Pointer = RefMan.getInstance(instance->Index);
        instance++;
    }
    tParticleInstanceRef* particle = group->ParticleInstances;
    for (i = 0; i < group->NumParticleInstances; i++) {
        particle->Pointer = RefMan.getParticleInstance(particle->Index);
        particle++;
    }
    tSplineSegmentRef* spline = group->Splines;
    for (i = 0; i < group->NumSplines; i++) {
        spline->Pointer = RefMan.getSplineSegment(spline->Index);
        spline++;
    }
    tLightRef* light = group->LightsInside;
    for (i = 0; i < group->NumLightsInside; i++) {
        light->Pointer = RefMan.getLight(light->Index);
        light++;
    }
    tLightRef* crossing = group->LightsCrossing;
    for (i = 0; i < group->NumLightsCrossing; i++) {
        crossing->Pointer = RefMan.getLight(crossing->Index);
        crossing++;
    }
    return 1;
}

int cCourseResolve_Common::ResolveINode(int base, tPS2INode* node)
{
    ResolveDebugPrint("RESOLVING INODE");
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "BBox Min", static_cast<double>(node->BBoxMin[0]),
                      static_cast<double>(node->BBoxMin[1]), static_cast<double>(node->BBoxMin[2]));
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "BBox Max", static_cast<double>(node->BBoxMax[0]),
                      static_cast<double>(node->BBoxMax[1]), static_cast<double>(node->BBoxMax[2]));
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "BBox Center", static_cast<double>(node->BBoxCenter[0]),
                      static_cast<double>(node->BBoxCenter[1]), static_cast<double>(node->BBoxCenter[2]));
    ResolveDebugPrint("%-32s  %-6d", "Num Patches Inside", node->NumPatchesInside);
    ResolveDebugPrint("%-32s  %-6d", "Num Models Inside", node->NumModelsInside);
    ResolveDebugPrint("%-32s  %-6d", "Num Models & GemsInside", node->NumModelsAndGemsInside);
    ResolveDebugPrint("%-32s  %-6d", "Num Splines Inside", node->NumSplinesInside);
    ResolveDebugPrint("%-32s  %-6d", "Num Lights Inside", node->NumLightsInside);
    ResolveDebugPrint("%-32s  %-6d", "Num Lights Crossing", node->NumLightsCrossing);
    ResolveDebugPrint("%-32s  %-6d", "Num Particle Models Inside", node->NumParticleModelsInside);
    ResolveDebugPrint("%-32s  %-6d", "Patches Offset", node->PatchesOffset);
    ResolveDebugPrint("%-32s  %-6d", "Models Offset", node->ModelsOffset);
    ResolveDebugPrint("%-32s  %-6d", "Splines Offset", node->SplinesOffset);
    ResolveDebugPrint("%-32s  %-6d", "Lights Inside Offset", node->LightsInsideOffset);
    ResolveDebugPrint("%-32s  %-6d", "Lights Crossing Offset", node->LightsCrossingOffset);
    ResolveDebugPrint("%-32s  %-6d", "Particle Models Offset", node->ParticleModelsOffset);
    if (node->PatchesOffset != 0) {
        node->PatchesOffset += base;
    }
    if (node->ModelsOffset != 0) {
        node->ModelsOffset += base;
    }
    if (node->SplinesOffset != 0) {
        node->SplinesOffset += base;
    }
    if (node->LightsInsideOffset != 0) {
        node->LightsInsideOffset += base;
    }
    if (node->LightsCrossingOffset != 0) {
        node->LightsCrossingOffset += base;
    }
    if (node->ParticleModelsOffset != 0) {
        node->ParticleModelsOffset += base;
    }
    return 1;
}

int cCourseResolve_Common::ResolveDataHeader(tResolveFile* file)
{
    ResolveDebugPrint("RESOLVING DATA HEADER");
    ResolveDebugPrint("Version %c.%c.%c", file->Version[0], file->Version[1], file->Version[2]);
    switch (file->Format) {
    case kResolveFormat_Generic:
        ResolveDebugPrint("Generic Format");
        break;
    case kResolveFormat_PS2:
        ResolveDebugPrint("PS2 Format");
        break;
    case kResolveFormat_XBox:
        ResolveDebugPrint("XBox Format");
        break;
    case kResolveFormat_NGC:
        ResolveDebugPrint("NGC Format");
        break;
    default:
        return 0;
    }
    ResolveDebugPrint("%-32s  %-6d", "Num Player Starts", file->NumPlayerStarts);
    ResolveDebugPrint("%-32s  %-6d", "Num Patches", file->NumPatches);
    ResolveDebugPrint("%-32s  %-6d", "Num Instances", file->NumInstances);
    ResolveDebugPrint("%-32s  %-6d", "Num Particle Instances", file->NumParticleInstances);
    ResolveDebugPrint("%-32s  %-6d", "Num Materials", file->NumMaterials);
    ResolveDebugPrint("%-32s  %-6d", "Num Material Blocks", file->NumMaterialBlocks);
    ResolveDebugPrint("%-32s  %-6d", "Num Lights", file->NumLights);
    ResolveDebugPrint("%-32s  %-6d", "Num Splines", file->NumSplines);
    ResolveDebugPrint("%-32s  %-6d", "Num Spline Segments", file->NumSplineSegments);
    ResolveDebugPrint("%-32s  %-6d", "Num Texture Flips", file->NumTextureFlips);
    ResolveDebugPrint("%-32s  %-6d", "Num Models", file->NumModels);
    ResolveDebugPrint("%-32s  %-6d", "Num Particle Models", file->NumParticleModels);
    ResolveDebugPrint("%-32s  %-6d", "Num Textures", file->NumTextures);
    ResolveDebugPrint("%-32s  %-6d", "Num Cameras", file->NumCameras);
    ResolveDebugPrint("%-32s  %-6d", "Light Map Size", file->LightMapSize);
    ResolveDebugPrint("%-32s  %-6d", "Player Start Offset", ps2_ptr_cast<int>(file->PlayerStarts));
    ResolveDebugPrint("%-32s  %-6d", "Patch Offset", ps2_ptr_cast<int>(file->Patches));
    ResolveDebugPrint("%-32s  %-6d", "Instance Offset", file->InstanceOffset);
    ResolveDebugPrint("%-32s  %-6d", "Particle Instance Offset", file->ParticleInstanceOffset);
    ResolveDebugPrint("%-32s  %-6d", "Material Offset", file->MaterialOffset);
    ResolveDebugPrint("%-32s  %-6d", "Material Blocks Offset", file->MaterialBlocksOffset);
    ResolveDebugPrint("%-32s  %-6d", "Lights Offset", ps2_ptr_cast<int>(file->Lights));
    ResolveDebugPrint("%-32s  %-6d", "Spline Offset", file->SplineOffset);
    ResolveDebugPrint("%-32s  %-6d", "Spline Segment Offset", file->SplineSegmentOffset);
    ResolveDebugPrint("%-32s  %-6d", "Texture Flip Offset", ps2_ptr_cast<int>(file->TextureFlips));
    ResolveDebugPrint("%-32s  %-6d", "Model Pointer Offset", ps2_ptr_cast<int>(file->ModelPointers));
    ResolveDebugPrint("%-32s  %-6d", "Models Offset", file->ModelsOffset);
    ResolveDebugPrint("%-32s  %-6d", "Particle Model Pointer Offset", ps2_ptr_cast<int>(file->ParticleModelPointers));
    ResolveDebugPrint("%-32s  %-6d", "Particle Models Offset", file->ParticleModelsOffset);
    ResolveDebugPrint("%-32s  %-6d", "Camera Pointer Offset", ps2_ptr_cast<int>(file->CameraPointers));
    ResolveDebugPrint("%-32s  %-6d", "Cameras Offset", file->CamerasOffset);
    ResolveDebugPrint("%-32s  %-6d", "Hash Offset", file->HashOffset);
    // Each part of the file, unless it has none: the offset becomes a pointer, then the part's own offsets are resolved. The
    // models and instances need the materials.
    if (file->MaterialOffset != 0) {
        file->MaterialOffset += ps2_ptr_cast<int>(file);
    }
    if (file->MaterialBlocksOffset != 0) {
        file->MaterialBlocksOffset += ps2_ptr_cast<int>(file);
        ResolveMaterialBlocks(file->NumMaterialBlocks, file->MaterialBlocks);
    }
    if (file->TextureFlips != 0) {
        file->TextureFlips = addOffset(file->TextureFlips, file);
    }
    RefMan.indexMaterialBlocks();
    RefMan.indexTextureFlips();
    if (file->MaterialOffset != 0) {
        ResolveMaterials(file->NumMaterials, file->Materials);
    }
    if (file->ModelsOffset != 0) {
        file->ModelsOffset += ps2_ptr_cast<int>(file);
        file->ModelPointers = addOffset(file->ModelPointers, file);
        ResolveModelPointers(file->NumModels, ps2_ptr_cast<int*>(file->ModelPointers), file->ModelsOffset);
        ResolveModels(file->NumModels, file->Models);
    }
    if (file->ParticleModelsOffset != 0) {
        file->ParticleModelsOffset += ps2_ptr_cast<int>(file);
        file->ParticleModelPointers = addOffset(file->ParticleModelPointers, file);
        ResolveParticleModelPointers(file->NumParticleModels, ps2_ptr_cast<int*>(file->ParticleModelPointers),
                                     file->ParticleModelsOffset);
        ResolveParticleModels(file->NumParticleModels, file->ParticleModels);
    }
    if (file->PlayerStarts != 0) {
        file->PlayerStarts = addOffset(file->PlayerStarts, file);
    }
    if (file->Patches != 0) {
        file->Patches = addOffset(file->Patches, file);
    }
    if (file->InstanceOffset != 0) {
        file->InstanceOffset += ps2_ptr_cast<int>(file);
        ResolveInstances(file->NumInstances, file->Instances);
    }
    if (file->ParticleInstanceOffset != 0) {
        file->ParticleInstanceOffset += ps2_ptr_cast<int>(file);
        ResolveParticleInstances(file->NumParticleInstances, file->ParticleInstances);
    }
    if (file->Lights != 0) {
        file->Lights = addOffset(file->Lights, file);
    }
    if (file->SplineOffset != 0) {
        file->SplineOffset += ps2_ptr_cast<int>(file);
        file->SplineSegmentOffset += ps2_ptr_cast<int>(file);
        ResolveSplines(file->NumSplines, file->Splines, file->SplineSegments);
        ResolveSplineSegments(file->NumSplineSegments, file->Splines, file->SplineSegments);
    }
    if (file->CamerasOffset != 0) {
        file->CamerasOffset += ps2_ptr_cast<int>(file);
        file->CameraPointers = addOffset(file->CameraPointers, file);
        ResolveCameraPointers(file->NumCameras, ps2_ptr_cast<int*>(file->CameraPointers), file->CamerasOffset);
        ResolveCameras(file->NumCameras, file->Cameras);
    }
    if (file->HashOffset != 0) {
        file->HashOffset += ps2_ptr_cast<int>(file);
        ResolveHashTable(file->Hash);
    }
    ResolveDebugPrint("FINISHED RESOLVING DATA HEADER");
    return 1;
}

int cCourseResolve_Common::ResolveInstances(int count, tInstanceRecord* instances)
{
    ResolveDebugPrint("### RESOLVING INSTANCES");
    for (int i = 0; i < count; i++) {
        instances->m_Model = static_cast<tModelRecord*>(getModel(instances->m_iModel));
        instances->m_MaterialBlock = static_cast<tMaterialBlockRecord*>(RefMan.MaterialBlocks[instances->m_iMaterialBlock]);
        instances->Audio = 0;
        if (instances->PrevInstanceIndex < 0) {
            instances->PrevInstanceIndex = 0;
        } else {
            instances->PrevInstance = RefMan.getInstance(instances->PrevInstanceIndex);
        }
        if (instances->NextInstanceIndex < 0) {
            instances->NextInstanceIndex = 0;
        } else {
            instances->NextInstance = RefMan.getInstance(instances->NextInstanceIndex);
        }
        instances++;
    }
    return 1;
}

int cCourseResolve_Common::ResolveParticleInstances(int count, tParticleInstanceRecord* instances)
{
    ResolveDebugPrint("### RESOLVING PARTICLE INSTANCES");
    for (int i = 0; i < count; i++) {
        instances->ParticleModel =
            getParticleModel(&RefMan, instances->ParticleModelIndex);
        instances->Unknown64 = 0;
        instances++;
    }
    return 1;
}

int cCourseResolve_Common::ResolveModelPointers(int count, int* pointers, int offset)
{
    ResolveDebugPrint("### RESOLVING MODEL POINTERS");
    for (int i = 0; i < count; i++) {
        *pointers += offset;
        pointers++;
    }
    return 1;
}

int cCourseResolve_Common::ResolveModels(int count, tModelRecord* models)
{
    ResolveDebugPrint("### RESOLVING MODELS");
    for (int i = 0; i < count; i++) {
        ResolveModel(models);
        models = ps2_ptr_cast<tModelRecord*>(ps2_ptr_cast<char*>(models) + models->Length);
    }
    return 1;
}

int cCourseResolve_Common::ResolveModel(tModelRecord* model)
{
    ResolveDebugPrint("### RESOLVING MODEL");
    ResolveDebugPrint("%-24s  %-6d", "Model Length", model->Length);
    ResolveDebugPrint("%-24s  %-6d", "Num Meshes", model->m_iNumMeshes);
    ResolveDebugPrint("%-24s  %-6d", "Heirarchy Offset", model->m_iMeshes);
    ResolveDebugPrint("%-24s  %-6d", "Material Block Offset", model->m_iMaterialBlock);
    ResolveDebugPrint("%-24s  %-5.2f", "AnimTime", static_cast<double>(model->AnimTime));
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "Vertex Scale", static_cast<double>(model->Scale.Vector.X),
                      static_cast<double>(model->Scale.Vector.Y), static_cast<double>(model->Scale.Vector.Z));
    ResolveDebugPrint("%-24s  %-6d", "Num Contexts", model->NumContexts);
    ResolveDebugPrint("%-24s  %-6d", "Num Strips", model->NumStrips);
    ResolveDebugPrint("%-24s  %-6d", "Num Strip Verts", model->NumStripVerts);
    model->m_iMeshes += ps2_ptr_cast<int>(model);
    model->m_MaterialBlock = static_cast<tMaterialBlockRecord*>(RefMan.MaterialBlocks[model->m_iMaterialBlock]);
    ResolveModelHierarchies(model->m_iNumMeshes, model->m_Meshes);
    return 1;
}

int cCourseResolve_Common::ResolveModelHierarchies(int count, tModelMesh* hierarchies)
{
    ResolveDebugPrint("### RESOLVING MODEL HEIRARCHIES");
    for (int i = 0; i < count; i++) {
        ResolveDebugPrint("### RESOLVING MODEL HEIRARCHY");
        ResolveDebugPrint("%-24s  %-6d", "Parent ID", hierarchies->Parent);
        ResolveDebugPrint("%-24s  %-6d", "Mesh LOD HI Offset", hierarchies->MeshLodHiOffset);
        ResolveDebugPrint("%-24s  %-6d", "Mesh LOD MED Offset", hierarchies->MeshLodMedOffset);
        ResolveDebugPrint("%-24s  %-6d", "Mesh LOD LO Offset", hierarchies->MeshLodLoOffset);
        ResolveDebugPrint("%-24s  %-6d", "Animation Offset", hierarchies->AnimationOffset);
        if (hierarchies->MeshLodHiOffset != 0) {
            hierarchies->MeshLodHiOffset += ps2_ptr_cast<int>(hierarchies);
            ResolveMesh(hierarchies->MeshLodHi);
        }
        if (hierarchies->MeshLodMedOffset != 0) {
            hierarchies->MeshLodMedOffset += ps2_ptr_cast<int>(hierarchies);
            if (hierarchies->MeshLodHiOffset != hierarchies->MeshLodMedOffset) {
                ResolveMesh(hierarchies->MeshLodMed);
            }
        }
        if (hierarchies->MeshLodLoOffset != 0) {
            hierarchies->MeshLodLoOffset += ps2_ptr_cast<int>(hierarchies);
            if (hierarchies->MeshLodHiOffset != hierarchies->MeshLodLoOffset
                && hierarchies->MeshLodMedOffset != hierarchies->MeshLodLoOffset) {
                ResolveMesh(hierarchies->MeshLodLo);
            }
        }
        if (hierarchies->MatrixOffset == 0xFFFFFFFF) {
            hierarchies->Matrix = &t4Matrix::Identity;
        } else {
            hierarchies->MatrixOffset += ps2_ptr_cast<unsigned int>(hierarchies);
        }
        if (hierarchies->AnimationOffset != 0) {
            hierarchies->AnimationOffset += ps2_ptr_cast<int>(hierarchies);
            ResolveAnimation(hierarchies->Animation);
        }
        hierarchies++;
    }
    return 1;
}

int cCourseResolve_Common::ResolveMesh(tPS2Mesh* mesh)
{
    ResolveDebugPrint("### RESOLVING MESH");
    ResolveDebugPrint("%-24s  %-6d", "Length", mesh->Length);
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "BBox Min", static_cast<double>(mesh->BBoxMin.Vector.X),
                      static_cast<double>(mesh->BBoxMin.Vector.Y), static_cast<double>(mesh->BBoxMin.Vector.Z));
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "BBox Max", static_cast<double>(mesh->BBoxMax.Vector.X),
                      static_cast<double>(mesh->BBoxMax.Vector.Y), static_cast<double>(mesh->BBoxMax.Vector.Z));
    ResolveDebugPrint("%-24s  %-6d", "Flags", mesh->Flags);
    ResolveDebugPrint("%-24s  %-6d", "Num Contexts", mesh->NumContexts);
    ResolveDebugPrint("%-24s  %-6d", "Num Faces", mesh->NumFaces);
    mesh->Contexts = addOffset(mesh->Contexts, mesh);
    ps2::ptr32<tPS2MeshContext>* context = mesh->Contexts;
    for (int i = 0; i < mesh->NumContexts; i++) {
        *context = addOffset(*context, context);
        ResolveMeshContext(*context);
        context++;
    }
    return 1;
}

int cCourseResolve_Common::ResolveMeshContext(tPS2MeshContext* context)
{
    return 1;
}

int cCourseResolve_Common::ResolveParticleModelPointers(int count, int* pointers, int offset)
{
    ResolveDebugPrint("### RESOLVING PARTICLE MODEL POINTERS");
    for (int i = 0; i < count; i++) {
        *pointers += offset;
        pointers++;
    }
    return 1;
}

int cCourseResolve_Common::ResolveParticleModels(int count, tPS2ParticleModel* models)
{
    ResolveDebugPrint("### RESOLVING PARTICLE MODELS");
    for (int i = 0; i < count; i++) {
        ResolveParticleModel(models);
        models = ps2_ptr_cast<tPS2ParticleModel*>(ps2_ptr_cast<char*>(models) + models->Length);
    }
    return 1;
}

int cCourseResolve_Common::ResolveParticleModel(tPS2ParticleModel* model)
{
    ResolveDebugPrint("### RESOLVING PARTICLE MODEL");
    ResolveDebugPrint("%-24s  %-6d", "Model Length", model->Length);
    ResolveDebugPrint("%-24s  %-6d", "Num Meshes", model->NumHierarchies);
    ResolveDebugPrint("%-24s  %-6d", "Heirarchy Offset", model->HierarchyOffset);
    ResolveDebugPrint("%-24s  %-5.2f", "AnimTime", static_cast<double>(model->AnimTime));
    model->HierarchyOffset += ps2_ptr_cast<int>(model);
    ResolveParticleModelHierarchies(model->NumHierarchies, model->Hierarchies);
    return 1;
}

int cCourseResolve_Common::ResolveParticleModelHierarchies(int count, tPS2ParticleHierarchy* hierarchies)
{
    ResolveDebugPrint("### RESOLVING PARTICLE MODEL HEIRARCHIES");
    for (int i = 0; i < count; i++) {
        ResolveDebugPrint("### RESOLVING PARTICLE MODEL HEIRARCHY");
        ResolveDebugPrint("%-24s  %-6d", "Parent ID", hierarchies->ParentId);
        ResolveDebugPrint("%-24s  %-6d", "Mesh Offset", hierarchies->MeshOffset);
        ResolveDebugPrint("%-24s  %-6d", "Animation Offset", hierarchies->AnimationOffset);
        if (hierarchies->MeshOffset != 0) {
            hierarchies->MeshOffset += ps2_ptr_cast<int>(hierarchies);
            ResolveParticleMesh(hierarchies->Mesh);
        }
        if (hierarchies->MatrixOffset == 0xFFFFFFFF) {
            hierarchies->Matrix = &t4Matrix::Identity;
        } else {
            hierarchies->MatrixOffset += ps2_ptr_cast<unsigned int>(hierarchies);
        }
        if (hierarchies->AnimationOffset != 0) {
            hierarchies->AnimationOffset += ps2_ptr_cast<int>(hierarchies);
            ResolveAnimation(hierarchies->Animation);
        }
        hierarchies++;
    }
    return 1;
}

int cCourseResolve_Common::ResolveParticleMesh(tPS2ParticleMesh* mesh)
{
    ResolveDebugPrint("### RESOLVING PARTICLE MESH");
    ResolveDebugPrint("%-24s  %-6d", "Length", mesh->Length);
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "BBox Min", static_cast<double>(mesh->BBoxMin[0]),
                      static_cast<double>(mesh->BBoxMin[1]), static_cast<double>(mesh->BBoxMin[2]));
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "BBox Max", static_cast<double>(mesh->BBoxMax[0]),
                      static_cast<double>(mesh->BBoxMax[1]), static_cast<double>(mesh->BBoxMax[2]));
    ResolveDebugPrint("%-24s  %-6d", "Flags", mesh->Flags);
    ResolveDebugPrint("%-24s  %-6d", "Num Volumes", mesh->NumVolumes);
    mesh->VolumeOffset += ps2_ptr_cast<int>(mesh);
    return 1;
}

int cCourseResolve_Common::ResolveMaterialBlocks(int count, int* blocks)
{
    ResolveDebugPrint("### RESOLVING MATERIAL BLOCKS");
    int* block = blocks;
    for (int i = 0; i < count; i++) {
        tMaterialRef* material = ps2_ptr_cast<tMaterialRef*>(block + 1);
        for (int j = 0; j < *block; j++) {
            material->Pointer = RefMan.getMaterial(material->Index);
            material++;
        }
        block += *block + 1;
    }
    return 1;
}

int cCourseResolve_Common::ResolveAnimation(tAnimRecord* animation)
{
    ResolveDebugPrint("### RESOLVING ANIMATION");
    animation->m_pChannels = addOffset(animation->m_pChannels, animation);
    tChannelRef* channel = animation->m_pChannels;
    for (int i = 0; i < animation->m_NumChannels; i++) {
        channel->Offset += ps2_ptr_cast<int>(animation);
        ResolveChannel(channel->Pointer);
        channel++;
    }
    return 1;
}

int cCourseResolve_Common::ResolveChannel(tChannelRecord* channel)
{
    ResolveDebugPrint("### RESOLVING CHANNEL");
    channel->m_pSegment = addOffset(channel->m_pSegment, channel);
    return 1;
}

int cCourseResolve_Common::ResolveSplines(int count, tSplineRecord* splines, cSplineSegment* segments)
{
    ResolveDebugPrint("### RESOLVING SPLINES");
    for (int i = 0; i < count; i++) {
        tSplineRecord* spline = RefMan.getSpline(i);
        spline->mpStartSegment = RefMan.getSplineSegment(spline->StartSegmentIndex);
    }
    return 1;
}

int cCourseResolve_Common::ResolveSplineSegments(int count, tSplineRecord* splines, cSplineSegment* segments)
{
    ResolveDebugPrint("### RESOLVING SPLINE SEGMENTS");
    for (int i = 0; i < count; i++) {
        cSplineSegment* segment = RefMan.getSplineSegment(i);
        if (segment->PreviousIndex != -1) {
            segment->mpPrevious = RefMan.getSplineSegment(segment->PreviousIndex);
        } else {
            segment->mpPrevious = 0;
        }
        if (segment->NextIndex != -1) {
            segment->mpNext = RefMan.getSplineSegment(segment->NextIndex);
        } else {
            segment->mpNext = 0;
        }
        segment->mpSpline = RefMan.getSpline(segment->SplineIndex);
    }
    return 1;
}

int cCourseResolve_Common::ResolveCameraPointers(int count, int* pointers, int offset)
{
    ResolveDebugPrint("### RESOLVING CAMERA POINTERS");
    for (int i = 0; i < count; i++) {
        *pointers += offset;
        pointers++;
    }
    return 1;
}

int cCourseResolve_Common::ResolveCameras(int count, tPS2Camera* cameras)
{
    ResolveDebugPrint("### RESOLVING CAMERAS");
    for (int i = 0; i < count; i++) {
        ResolveCamera(cameras);
        cameras = ps2_ptr_cast<tPS2Camera*>(ps2_ptr_cast<char*>(cameras) + cameras->Length);
    }
    return 1;
}

int cCourseResolve_Common::ResolveCamera(tPS2Camera* camera)
{
    ResolveDebugPrint("### RESOLVING CAMERA");
    ResolveDebugPrint("%-24s  %-6d", "Camera Length", camera->Length);
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "Translation", static_cast<double>(camera->Translation[0]),
                      static_cast<double>(camera->Translation[1]), static_cast<double>(camera->Translation[2]));
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "Rotation", static_cast<double>(camera->Rotation[0]),
                      static_cast<double>(camera->Rotation[1]), static_cast<double>(camera->Rotation[2]));
    ResolveDebugPrint("%-24s  %-6d", "Type", camera->Type);
    ResolveDebugPrint("%-24s  %-6d", "Focal Length", camera->FocalLength);
    ResolveDebugPrint("%-24s  %-5.2f", "Aspect Ratio", static_cast<double>(camera->AspectRatio));
    ResolveDebugPrint("%-24s  %-5.2f  %-5.2f", "Aperture", static_cast<double>(camera->Aperture[0]),
                      static_cast<double>(camera->Aperture[1]));
    ResolveDebugPrint("%-24s  %-5.2f  %-5.2f", "Clip Plane", static_cast<double>(camera->ClipPlane[0]),
                      static_cast<double>(camera->ClipPlane[1]));
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "Interest Point", static_cast<double>(camera->InterestPoint[0]),
                      static_cast<double>(camera->InterestPoint[1]), static_cast<double>(camera->InterestPoint[2]));
    ResolveDebugPrint("%-24s  (%-5.2f, %-5.2f, %-5.2f)", "UpVector", static_cast<double>(camera->UpVector[0]),
                      static_cast<double>(camera->UpVector[1]), static_cast<double>(camera->UpVector[2]));
    if (camera->AnimationOffset != 0) {
        camera->AnimationOffset += ps2_ptr_cast<int>(camera);
        ResolveAnimation(camera->Animation);
    }
    return 1;
}

int cCourseResolve_Common::ResolveMaterials(int count, tMaterialRecord* materials)
{
    ResolveDebugPrint("### RESOLVING MATERIALS");
    for (int i = 0; i < count; i++, materials++) {
        ResolveMaterial(materials);
    }
    return 1;
}

int cCourseResolve_Common::ResolveMaterial(tMaterialRecord* material)
{
    if (material->m_iTextureFlip == -1) {
        material->m_iTextureFlip = 0;
    } else {
        material->TextureFlip = static_cast<tTextureFlipRecord*>(RefMan.TextureFlips[material->m_iTextureFlip]);
    }
    return 1;
}

int cCourseResolve_Common::ResolveHashTable(tCourseHashTable* hash)
{
    ResolveDebugPrint("### RESOLVING HASH TABLE");
    ResolveDebugPrint("%-24s  %-6d", "Hash Length", hash->Length);
    ResolveDebugPrint("%-24s  %-6d", "Num Patches", hash->NumPatches);
    ResolveDebugPrint("%-24s  %-6d", "Num Instances", hash->NumInstances);
    ResolveDebugPrint("%-24s  %-6d", "Num Models", hash->NumModels);
    ResolveDebugPrint("%-24s  %-6d", "Num Lights", hash->NumLights);
    ResolveDebugPrint("%-24s  %-6d", "Num Splines", hash->NumSplines);
    ResolveDebugPrint("%-24s  %-6d", "Num Cameras", hash->NumCameras);
    int i;
    hash->PatchOffset += ps2_ptr_cast<int>(hash);
    for (i = 0; i < hash->NumPatches; i++) {
        hash->PatchHashes[i].Value = ps2_ptr_cast<int>(RefMan.getPatch(hash->PatchHashes[i].Value));
    }
    hash->InstanceOffset += ps2_ptr_cast<int>(hash);
    for (i = 0; i < hash->NumInstances; i++) {
        hash->InstanceHashes[i].Value = ps2_ptr_cast<int>(RefMan.getInstance(hash->InstanceHashes[i].Value));
    }
    hash->ModelOffset += ps2_ptr_cast<int>(hash);
    for (i = 0; i < hash->NumModels; i++) {
        hash->ModelHashes[i].Value = ps2_ptr_cast<int>(getModel(hash->ModelHashes[i].Value));
    }
    hash->LightOffset += ps2_ptr_cast<int>(hash);
    for (i = 0; i < hash->NumLights; i++) {
        hash->LightHashes[i].Value = ps2_ptr_cast<int>(RefMan.getLight(hash->LightHashes[i].Value));
    }
    hash->SplineOffset += ps2_ptr_cast<int>(hash);
    for (i = 0; i < hash->NumSplines; i++) {
        hash->SplineHashes[i].Value = ps2_ptr_cast<int>(RefMan.getSpline(hash->SplineHashes[i].Value));
    }
    hash->CameraOffset += ps2_ptr_cast<int>(hash);
    for (i = 0; i < hash->NumCameras; i++) {
        hash->CameraHashes[i].Value = ps2_ptr_cast<int>(RefMan.getCamera(hash->CameraHashes[i].Value));
    }
    return 1;
}

tPS2TGroupEntry* cCourseRefMan::getEntry(int index)
{
    if (index >= Table->NumTGroups) {
        return 0;
    }
    return &Table->TGroupEntries[index];
}

tPS2TGroupRef* cCourseRefMan::getGroupSlot(int index)
{
    if (index >= Table->NumTGroups) {
        return 0;
    }
    return &Table->TGroups[index];
}

tPlayerStartRecord* cCourseRefMan::getPlayerStart(int index)
{
    if (index >= Header->NumPlayerStarts) {
        return 0;
    }
    return &Header->PlayerStarts[index];
}

tPatchRecord* cCourseRefMan::getPatch(int index)
{
    if (index >= Header->NumPatches) {
        return 0;
    }
    return &Header->Patches[index];
}

tInstanceRecord* cCourseRefMan::getInstance(int index)
{
    if (index >= Header->NumInstances) {
        return 0;
    }
    return &Header->Instances[index];
}

tParticleInstanceRecord* cCourseRefMan::getParticleInstance(int index)
{
    if (index >= Header->NumParticleInstances) {
        return 0;
    }
    return &Header->ParticleInstances[index];
}

tLightRecord* cCourseRefMan::getLight(int index)
{
    if (index >= Header->NumLights) {
        return 0;
    }
    return &Header->Lights[index];
}

tLightRecord* cCourseRefMan::getFirstLight()
{
    if (Header->NumLights < 0) {
        return 0;
    }
    return Header->Lights;
}

tLightRecord* cCourseRefMan::getSecondLight()
{
    if (Header->NumLights <= 0) {
        return 0;
    }
    return &Header->Lights[1];
}

tMaterialRecord* cCourseRefMan::getMaterial(int index)
{
    if (index >= Header->NumMaterials) {
        return 0;
    }
    return &Header->Materials[index];
}

tSplineRecord* cCourseRefMan::getSpline(int index)
{
    if (index >= Header->NumSplines) {
        return 0;
    }
    return &Header->Splines[index];
}

cSplineSegment* cCourseRefMan::getSplineSegment(int index)
{
    if (index >= Header->NumSplineSegments) {
        return 0;
    }
    return &Header->SplineSegments[index];
}

void* cCourseRefMan::getCamera(int index)
{
    if (!Header) {
        return 0;
    }
    ps2::ptr32<void>* table = Header->CameraPointers;
    if (!table) {
        return 0;
    }
    return table[index];
}

tCourseHashTable* cCourseRefMan::getHashTable()
{
    return Header->Hash;
}

int cCourseRefMan::getNumLightHashes()
{
    if (getHashTable()) {
        return getHashTable()->NumLights;
    }
    return 0;
}

tCourseHashEntry* cCourseRefMan::getLightHashes()
{
    if (getHashTable()) {
        return getHashTable()->LightHashes;
    }
    return 0;
}

int cCourseRefMan::getNumPatchHashes()
{
    if (getHashTable()) {
        return getHashTable()->NumPatches;
    }
    return 0;
}

tCourseHashEntry* cCourseRefMan::getPatchHashes()
{
    if (getHashTable()) {
        return getHashTable()->PatchHashes;
    }
    return 0;
}

int cCourseRefMan::getNumModelHashes()
{
    if (getHashTable()) {
        return getHashTable()->NumModels;
    }
    return 0;
}

tCourseHashEntry* cCourseRefMan::getModelHashes()
{
    if (getHashTable()) {
        return getHashTable()->ModelHashes;
    }
    return 0;
}

int cCourseRefMan::getNumInstanceHashes()
{
    if (getHashTable()) {
        return getHashTable()->NumInstances;
    }
    return 0;
}

tCourseHashEntry* cCourseRefMan::getInstanceHashes()
{
    if (getHashTable()) {
        return getHashTable()->InstanceHashes;
    }
    return 0;
}

int cCourseRefMan::getNumCameraHashes()
{
    if (getHashTable()) {
        return getHashTable()->NumCameras;
    }
    return 0;
}

tCourseHashEntry* cCourseRefMan::getCameraHashes()
{
    if (getHashTable()) {
        return getHashTable()->CameraHashes;
    }
    return 0;
}

int cCourseRefMan::getNumSplineHashes()
{
    if (getHashTable()) {
        return getHashTable()->NumSplines;
    }
    return 0;
}

tCourseHashEntry* cCourseRefMan::getSplineHashes()
{
    if (getHashTable()) {
        return getHashTable()->SplineHashes;
    }
    return 0;
}

int cCourseRefMan::indexMaterialBlocks()
{
    int count = Header->NumMaterialBlocks;
    void** out = MaterialBlocks;
    int* block = Header->MaterialBlocks;
    for (int i = 0; i < count; i++) {
        *out = block;
        out++;
        block += *block + 1; // its length, then its entries
    }
    return 1;
}

int cCourseRefMan::indexTextureFlips()
{
    int count = Header->NumTextureFlips;
    void** out = TextureFlips;
    int* flip = Header->TextureFlips;
    for (int i = 0; i < count; i++) {
        *out = flip;
        out++;
        flip += *flip + 1; // its length, then its entries
    }
    return 1;
}

int findHash(int low, int high, unsigned int key, tCourseHashEntry* table)
{
    if (high - low < 0) {
        return -1;
    }
    do {
        int mid = (high + low) >> 1;
        if (table[mid].Key == key) {
            return mid;
        }
        if (table[mid].Key < key) {
            low = mid + 1;
        } else {
            high = mid - 1;
        }
    } while (high - low >= 0);
    return -1;
}

int cCourseRefMan::findLightByHash(unsigned int key)
{
    if (!getLightHashes()) {
        return 0;
    }
    int index = findHash(0, getNumLightHashes() - 1, key, getLightHashes());
    if (index < 0) {
        return 0;
    }
    return getLightHashes()[index].Value;
}

int cCourseRefMan::findPatchByHash(unsigned int key)
{
    if (!getPatchHashes()) {
        return 0;
    }
    int index = findHash(0, getNumPatchHashes() - 1, key, getPatchHashes());
    if (index < 0) {
        return 0;
    }
    return getPatchHashes()[index].Value;
}

int cCourseRefMan::findModelByHash(unsigned int key)
{
    if (!getModelHashes()) {
        return 0;
    }
    int index = findHash(0, getNumModelHashes() - 1, key, getModelHashes());
    if (index < 0) {
        return 0;
    }
    return getModelHashes()[index].Value;
}

int cCourseRefMan::findInstanceByHash(unsigned int key)
{
    if (!getInstanceHashes()) {
        return 0;
    }
    int index = findHash(0, getNumInstanceHashes() - 1, key, getInstanceHashes());
    if (index < 0) {
        return 0;
    }
    return getInstanceHashes()[index].Value;
}

int cCourseRefMan::findCameraByHash(unsigned int key)
{
    if (!getCameraHashes()) {
        return 0;
    }
    int index = findHash(0, getNumCameraHashes() - 1, key, getCameraHashes());
    if (index < 0) {
        return 0;
    }
    return getCameraHashes()[index].Value;
}

int cCourseRefMan::findSplineByHash(unsigned int key)
{
    if (!getSplineHashes()) {
        return 0;
    }
    int index = findHash(0, getNumSplineHashes() - 1, key, getSplineHashes());
    if (index < 0) {
        return 0;
    }
    return getSplineHashes()[index].Value;
}

int cCourseRefMan::findObjectByHash(unsigned int key, int* type)
{
    if (!getSplineHashes()) {
        *type = kCourseObject_None;
        return 0;
    }
    int result = findPatchByHash(key);
    if (result) {
        *type = kCourseObject_Patch;
        return result;
    }
    result = findInstanceByHash(key);
    if (result) {
        *type = kCourseObject_Instance;
        return result;
    }
    result = findLightByHash(key);
    if (result) {
        *type = kCourseObject_Light;
        return result;
    }
    result = findSplineByHash(key);
    if (result) {
        *type = kCourseObject_Spline;
        return result;
    }
    result = findCameraByHash(key);
    if (result) {
        *type = kCourseObject_Camera;
        return result;
    }
    *type = kCourseObject_None;
    return 0;
}

// Prints nothing in the finished game.
void ResolveDebugPrint(const char*, ...)
{
}

} // namespace ssx::online::tricky::game
