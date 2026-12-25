// Copied from SSX Tricky's decomp (world/coursedata.cpp): changed only to run in SSX Online (// ONLINE:); the loading of a course's script file only.
#include "common.h"
#include "core/arena.h"
#include "object/instancerecord.h"
#include "object/objunknown346488.h"
#include "object/railmannode.h"
#include "util/surfprop.h"
#include "world/coursedata.h"

namespace ssx::online::tricky::game {
// The head of a packed collision mesh; its faces, vertices and normals follow (descriptive name).
struct tPackedMesh {
    /* 0x0 */ int NumFaces;
    /* 0x4 */ int NumVertices;
    /* 0x8 */ int Padding; // bytes between the faces and the vertices
};

// The packed sphere trees and collision meshes of one list of the course's script file.
// Descriptive names, both.
inline tPackedModels* getSphereTreeList(const tCourseScripts* scripts, int index)
{
    return &scripts->SphereTreeLists[index];
}

inline tPackedModels* getPolyModelList(const tCourseScripts* scripts, int index)
{
    return &scripts->PolyModelLists[index];
}

// Loads the course's script file: the instances' and rails' flags, the scripts, the sphere trees and collision meshes.
// ONLINE: from the file as it is in the arena, unpacked and checked; false if it isn't this course's.
bool loadCourseScripts(cCourseData* obj, void* file)
{
    // Descriptive name: what an instance has when the course has no script file.
    static tInstanceScripts gDefaultInstanceScripts;
    memset(&gDefaultInstanceScripts, 0, sizeof(tInstanceScripts));
    gDefaultInstanceScripts.Mass = 1000.0f;
    gDefaultInstanceScripts.Elasticity = 0.5f;
    gDefaultInstanceScripts.Index = -1;
    gDefaultInstanceScripts.ModelIndex = -1;
    gDefaultInstanceScripts.Flags |= INST_VISIBLE;
    gDefaultInstanceScripts.Flags &= ~INST_DRAWN_BY_NODE;
    gDefaultInstanceScripts.Flags |= INST_DRAWN_BY_COURSE;
    gDefaultInstanceScripts.Flags <<= 16;
    gDefaultInstanceScripts.SurfaceType = eST_Undefined;

    int i;
    tInstanceRecord* inst;
    int numInstances = obj->Resolver.RefMan.Header->NumInstances;
    for (i = 0; i < numInstances; i++) {
        inst = obj->Resolver.RefMan.getInstance(i);
        inst->Scripts = &gDefaultInstanceScripts;
        inst->m_iFlags = gDefaultInstanceScripts.Flags;
    }
    obj->Scripts = static_cast<tCourseScripts*>(file);
    // Not a file of this course and this version of the format.
    if (obj->Scripts->Version != 0x1500 || obj->Scripts->NumInstances != obj->Resolver.RefMan.Header->NumInstances) {
        obj->Scripts = 0;
        return false;
    }

    // Turn the offsets in the file into pointers.
    obj->Scripts->NamedScriptsOffset = ps2_ptr_cast<int>(obj->Scripts) + obj->Scripts->NamedScriptsOffset;
    obj->Scripts->IndicesOffset = ps2_ptr_cast<int>(obj->Scripts) + obj->Scripts->IndicesOffset;
    obj->Scripts->SphereTreeListsOffset = ps2_ptr_cast<int>(obj->Scripts) + obj->Scripts->SphereTreeListsOffset;
    obj->Scripts->PolyModelListsOffset = ps2_ptr_cast<int>(obj->Scripts) + obj->Scripts->PolyModelListsOffset;
    obj->Scripts->ScriptsOffset = ps2_ptr_cast<int>(obj->Scripts) + obj->Scripts->ScriptsOffset;
    obj->Scripts->InstanceScriptsOffset = ps2_ptr_cast<int>(obj->Scripts) + obj->Scripts->InstanceScriptsOffset;
    obj->Scripts->InstanceIndicesOffset = ps2_ptr_cast<int>(obj->Scripts) + obj->Scripts->InstanceIndicesOffset;
    obj->Scripts->RailsOffset = ps2_ptr_cast<int>(obj->Scripts) + obj->Scripts->RailsOffset;
    int commands = ps2_ptr_cast<int>(obj->Scripts->Scripts + obj->Scripts->NumScripts);
    for (i = 0; i < obj->Scripts->NumScripts; i++) {
        tScriptData* script = &obj->Scripts->Scripts[i];
        script->CommandsOffset = commands + script->CommandsOffset;
    }
    commands = ps2_ptr_cast<int>(obj->Scripts->Scripts + obj->Scripts->NumScripts);
    for (i = 0; i < obj->Scripts->NumNamedScripts; i++) {
        tScriptData* script = &obj->Scripts->NamedScripts[i].Script;
        script->CommandsOffset = commands + script->CommandsOffset;
    }

    // Give each instance its scripts and flags, and each rail its surface and flags.
    int* index = obj->Scripts->InstanceIndices;
    for (i = 0; i < numInstances; i++) {
        inst = obj->Resolver.RefMan.getInstance(i);
        tInstanceScripts* scripts = &obj->Scripts->InstanceScripts[*index++];
        inst->Scripts = scripts;
        inst->m_iFlags = scripts->Flags;
        if ((inst->m_iFlags >> INST_START_SHIFT) & INST_SPLIT_CHAIN) {
            inst->m_Model->Flags |= MODEL_SPLIT_CHAIN;
        }
        // The original has this twice.
        if ((inst->m_iFlags >> INST_START_SHIFT) & INST_SPLIT_CHAIN) {
            inst->m_Model->Flags |= MODEL_SPLIT_CHAIN;
        }
    }

    int numRails = obj->Scripts->NumRails;
    for (i = 0; i < numRails; i++) {
        tSplineRecord* rail = obj->Resolver.RefMan.getSpline(i);
        tRailScript script = obj->Scripts->Rails[i];
        rail->m_eSurfaceType = script.SurfaceType;
        rail->m_iFlags = (script.Flags & RAIL_START_FLAGS) | (script.Flags >> RAIL_START_SHIFT);
    }

    // Load the sphere trees: one array for all of them, and for each list the part of it that is its own.
    int numLists = obj->Scripts->NumSphereTreeLists;
    if (numLists > 0) {
        obj->SphereTrees = static_cast<tSphereTreeList*>(port::arena_calloc(numLists, sizeof(tSphereTreeList))) /* ONLINE: in the arena */;
        int id = 0;
        int count = 0;
        for (i = 0; i < obj->Scripts->NumSphereTreeLists; i++) {
            count += getSphereTreeList(obj->Scripts, i)->Count;
        }
        obj->AllSphereTrees = static_cast<bxSphereTree*>(port::arena_calloc(count, sizeof(bxSphereTree)));
        int first = 0;
        for (i = 0; i < obj->Scripts->NumSphereTreeLists; i++) {
            tPackedModels* packed = getSphereTreeList(obj->Scripts, i);
            tSphereTreeList* list = &obj->SphereTrees[i];
            list->Trees = &obj->AllSphereTrees[first];
            list->Count = packed->Count;
            first += list->Count;
            packed->DataOffset = ps2_ptr_cast<int>(obj->Scripts) + packed->DataOffset;
            unsigned char* data = ps2_ptr_cast<unsigned char*>(packed->Data);
            for (int j = 0; j < list->Count; j++) {
                data += list->Trees[j].Load(data, id++);
            }
        }
    }

    // The collision meshes in the same way. A mesh points into the file.
    int numModels = obj->Scripts->NumPolyModelLists;
    if (numModels > 0) {
        obj->PolyModelMeshes = static_cast<tPolyModelMeshList*>(port::arena_calloc(numModels, sizeof(tPolyModelMeshList)));
        int k;
        int count = 0;
        for (k = 0; k < obj->Scripts->NumPolyModelLists; k++) {
            count += getPolyModelList(obj->Scripts, k)->Count;
        }
        obj->AllPolyModelMeshes = static_cast<tPolyModelMesh*>(port::arena_calloc(count, sizeof(tPolyModelMesh)));
        int first = 0;
        for (k = 0; k < obj->Scripts->NumPolyModelLists; k++) {
            tPackedModels* packed = getPolyModelList(obj->Scripts, k);
            tPolyModelMeshList* list = &obj->PolyModelMeshes[k];
            list->Meshes = &obj->AllPolyModelMeshes[first];
            list->Count = packed->Count;
            first += list->Count;
            packed->DataOffset = ps2_ptr_cast<int>(obj->Scripts) + packed->DataOffset;
            char* data = packed->Data;
            for (int j = 0; j < list->Count; j++) {
                tPolyModelMesh* mesh = &list->Meshes[j];
                tPackedMesh* head = ps2_ptr_cast<tPackedMesh*>(data);
                int numFaces = head->NumFaces;
                int numVertices = head->NumVertices;
                int padding = head->Padding;
                data += sizeof(tPackedMesh);
                mesh->NumFaces = numFaces;
                mesh->NumVertices = numVertices;
                mesh->Face = ps2_ptr_cast<int(*)[3]>(data);
                data += numFaces * sizeof(int[3]);
                data += padding;
                mesh->Vertex = ps2_ptr_cast<t4Vector*>(data);
                data += numVertices * sizeof(t4Vector);
                mesh->Normal = ps2_ptr_cast<t4Vector*>(data);
                data += numFaces * sizeof(t4Vector);
            }
        }
    }
    return true;
}

// Frees what loadCourseScripts loaded.
void freeCourseScripts(cCourseData* obj)
{
    if (obj->Scripts) {
        port::arena_free(obj->Scripts);
        obj->Scripts = 0;
    }
    if (obj->PolyModelMeshes) {
        port::arena_free(obj->PolyModelMeshes);
        obj->PolyModelMeshes = 0;
    }
    if (obj->SphereTrees) {
        port::arena_free(obj->SphereTrees);
        obj->SphereTrees = 0;
    }
    if (obj->AllPolyModelMeshes) {
        port::arena_free(obj->AllPolyModelMeshes);
        obj->AllPolyModelMeshes = 0;
    }
    if (obj->AllSphereTrees) {
        port::arena_free(obj->AllSphereTrees);
        obj->AllSphereTrees = 0;
    }
}

} // namespace ssx::online::tricky::game
