// Copied from SSX (2000)'s decomp (render/mdrmodel.cpp): changed only to run in SSX Online (// ONLINE:); the offsets of a loaded file.
#include "common.h"
#include "render/mdrmodel.h"

namespace ssx::online::ssx1::game {

// Turns the offsets of a loaded file into addresses and returns the address of what follows the meshes.
int* fixupModel(tMdrModelFile* file)
{
    if (file->NumMeshes != 0) {
        ps2::ptr32<tMdrMesh>* meshes = file->Meshes;
        for (int i = 0; i < file->NumMeshes; i++) {
            tMdrMesh* mesh = ps2_ptr_cast<tMdrMesh*>(ps2_ptr_cast<int>(meshes->get()) + ps2_ptr_cast<int>(file));
            *meshes = mesh;
            meshes++;
            fixupMesh(mesh);
            fixupMeshChain(mesh);
        }
    }
    return ps2_ptr_cast<int*>(ps2_ptr_cast<char*>(file) + file->Trailer);
}

// The index-th of the meshes' data blocks, counting only the meshes that have one.
tMdrMeshData* getMeshData(tMdrModelFile* file, int index)
{
    int found = 0;
    ps2::ptr32<tMdrMesh>* meshes = file->Meshes;
    for (int i = 0; i < file->NumMeshes; i++) {
        tMdrMeshData* data = ps2_ptr_cast<tMdrMeshData*>((*meshes)->Data);
        if (data != 0) {
            if (found++ == index) {
                return data;
            }
        }
        meshes++;
    }
    return 0;
}

// Turns the offset of the mesh's data into an address, and the ones in the data.
int fixupMesh(tMdrMesh* mesh)
{
    int result = 0;
    if (mesh->Data == static_cast<int>(0xDEADBEEF)) {
        mesh->Data = 0;
    } else {
        mesh->Data += ps2_ptr_cast<int>(mesh);
        result = fixupMeshData(ps2_ptr_cast<tMdrMeshData*>(mesh->Data));
    }
    return result;
}

// Finds the mesh's DMA chain, adds a tag after it and fixes the chain up.
void fixupMeshChain(tMdrMesh* mesh)
{
    unsigned long long* chain = ps2_ptr_cast<unsigned long long*>(
        ps2_ptr_cast<unsigned long long>(ps2_ptr_cast<char*>(mesh) + 0xBF) & 0xFFFFFF80);
    unsigned long long* end = ps2_ptr_cast<unsigned long long*>(ps2_ptr_cast<char*>(chain) + mesh->ChainEnd);
    mesh->Chain = ps2_ptr_cast<unsigned int>(chain); // PORT
    mesh->ChainEnd = ps2_ptr_cast<int>(end);
    // ONLINE: as nothing sends it to a VU1, without its programs
}

// Turns the offsets of a mesh's list into addresses; returns the address after the last entry's records.
int fixupMeshData(tMdrMeshData* data)
{
    int end = 0;
    data->Entries += ps2_ptr_cast<int>(data);
    tMdrMeshEntry* entry = ps2_ptr_cast<tMdrMeshEntry*>(data->Entries);
    int numEntries = data->NumEntries;
    for (int i = 0; i < numEntries; i++) {
        entry->Data += ps2_ptr_cast<int>(data);
        end = entry->Data + entry->Count * 0x20;
        entry++;
    }
    return end;
}

} // namespace ssx::online::ssx1::game
