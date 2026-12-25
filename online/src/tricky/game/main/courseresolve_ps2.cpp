// Copied from SSX Tricky's decomp (main/courseresolve_ps2.cpp): changed only to run in SSX Online (// ONLINE:); without what makes the meshes' DMA chains ready for the console (graphics_model.cpp reads them as they are).
// Descriptive file name (the real one isn't known).
#include "common.h"
#include "object/instancerecord.h"
#include "util/courseresolve.h"

namespace ssx::online::tricky::game {
cCourseResolve_PS2::cCourseResolve_PS2()
{
    cCourseResolve_Common::InitCopy_();
}

cCourseResolve_PS2::~cCourseResolve_PS2()
{
    cCourseResolve_Common::InitCopy2_();
}

int cCourseResolve_PS2::ResolveDataHeader(tResolveFile* file)
{
    ResolveDebugPrint("RESOLVING PS2 DATA HEADER");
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
    ResolveDebugPrint("%-24s  %-6d", "Num Player Starts", file->NumPlayerStarts);
    ResolveDebugPrint("%-24s  %-6d", "Num Patches", file->NumPatches);
    ResolveDebugPrint("%-24s  %-6d", "Num Instances", file->NumInstances);
    ResolveDebugPrint("%-32s  %-6d", "Num Particle Instances", file->NumParticleInstances);
    ResolveDebugPrint("%-24s  %-6d", "Num Materials", file->NumMaterials);
    ResolveDebugPrint("%-24s  %-6d", "Num Material Blocks", file->NumMaterialBlocks);
    ResolveDebugPrint("%-24s  %-6d", "Num Lights", file->NumLights);
    ResolveDebugPrint("%-24s  %-6d", "Num Splines", file->NumSplines);
    ResolveDebugPrint("%-24s  %-6d", "Num Spline Segments", file->NumSplineSegments);
    ResolveDebugPrint("%-24s  %-6d", "Num Texture Flips", file->NumTextureFlips);
    ResolveDebugPrint("%-24s  %-6d", "Num Models", file->NumModels);
    ResolveDebugPrint("%-24s  %-6d", "Num Textures", file->NumTextures);
    ResolveDebugPrint("%-24s  %-6d", "Num Cameras", file->NumCameras);
    ResolveDebugPrint("%-24s  %-6d", "Light Map Size", file->LightMapSize);
    ResolveDebugPrint("%-24s  %-6d", "Player Start Offset", ps2_ptr_cast<int>(file->PlayerStarts));
    ResolveDebugPrint("%-24s  %-6d", "Patch Offset", ps2_ptr_cast<int>(file->Patches));
    ResolveDebugPrint("%-24s  %-6d", "Instance Offset", file->InstanceOffset);
    ResolveDebugPrint("%-24s  %-6d", "Material Offset", file->MaterialOffset);
    ResolveDebugPrint("%-24s  %-6d", "Material Blocks Offset", file->MaterialBlocksOffset);
    ResolveDebugPrint("%-24s  %-6d", "Lights Offset", ps2_ptr_cast<int>(file->Lights));
    ResolveDebugPrint("%-24s  %-6d", "Spline Offset", file->SplineOffset);
    ResolveDebugPrint("%-24s  %-6d", "Spline Segment Offset", file->SplineSegmentOffset);
    ResolveDebugPrint("%-24s  %-6d", "Texture Flip Offset", ps2_ptr_cast<int>(file->TextureFlips));
    ResolveDebugPrint("%-24s  %-6d", "Model Pointer Offset", ps2_ptr_cast<int>(file->ModelPointers));
    ResolveDebugPrint("%-24s  %-6d", "Models Offset", file->ModelsOffset);
    ResolveDebugPrint("%-32s  %-6d", "Particle Model Pointer Offset",
                      ps2_ptr_cast<int>(file->ParticleModelPointers));
    ResolveDebugPrint("%-32s  %-6d", "Particle Models Offset", file->ParticleModelsOffset);
    ResolveDebugPrint("%-24s  %-6d", "Camera Pointer Offset", ps2_ptr_cast<int>(file->CameraPointers));
    ResolveDebugPrint("%-24s  %-6d", "Cameras Offset", file->CamerasOffset);
    ResolveDebugPrint("%-24s  %-6d", "Hash Offset", file->HashOffset);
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
        file->VifData += ps2_ptr_cast<int>(file);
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
    // ONLINE: the original adds the address of the texture flips a second time here; the materials have theirs already.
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
    ResolveDebugPrint("FINISHED RESOLVING PS2 DATA HEADER");
    return 1;
}

int cCourseResolve_PS2::ResolveMeshContext(tPS2MeshContext* context)
{
    ResolveDebugPrint("### RESOLVING PS2 MESH CONTEXT");
    ResolveDebugPrint("%-24s  %-6d", "Length", context->Length);
    ResolveDebugPrint("%-24s  %-6d", "Material Index", context->MaterialIndex);
    ResolveDebugPrint("%-24s  %-6d", "VIF Offset", context->VifOffset);
    context->VifOffset += RefMan.Header->VifData;
    return 1;
}

int cCourseResolve_PS2::ResolveParticleMesh(tPS2ParticleMesh* mesh)
{
    ResolveDebugPrint("### RESOLVING MESH");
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

void ResolveDebugPrint2(const char* format, ...)
{
}

// Descriptive name: returns the start of the packets that the mesh contexts point into.
int getVifData(cCourseResolve_PS2* resolve)
{
    return resolve->RefMan.Header->VifData;
}

} // namespace ssx::online::tricky::game
