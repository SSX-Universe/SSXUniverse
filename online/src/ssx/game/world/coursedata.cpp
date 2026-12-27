// Copied from SSX (2000)'s decomp (world/coursedata.cpp): changed only to run in SSX Online (// ONLINE:); the loading and the look-ups.
#include "common.h"
#include "world/coursedata.h"
#include "core/arena.h"
#include "object/instancerecord.h"
#include "object/scriptrecords.h"
#include "object/spline3d.h"
#include "intersect/tree.h"
#include "intersect/bxtree.h"
#include "intersect/worldinttypes.h"
#include "math/eamath.h"
#include "render/mdrmodel.h"
#include "world/coursetables.h"

namespace ssx::online::ssx1::game {

// A script of the .wfx file.
struct tWorldScriptEntry {
    /* 0x0 */ int Kind;
    /* 0x4 */ union { int Data; ps2::ptr32<char> Commands; };
};

// A model's shapes in the .wfx file.
struct tWorldShapeEntry {
    /* 0x0 */ union { int DataOffset; ps2::ptr32<char> Data; };
    /* 0x4 */ int Size;
    /* 0x8 */ int Count;
};

inline short getScriptSet(const tInstanceRecord* inst) { return inst->ScriptSet; }
inline short getTreeList(const tInstanceRecord* inst) { return inst->CollisionIndex; }

// Without a course.
cCourseData::cCourseData()
{
    Header = 0;
    FirstLightmap = -1;
    GroupData = 0;
    GroupRecords = 0;
    Groups = 0;
    Scripts = 0;
    SphereTrees = 0;
    PolyModelMeshes = 0;
    NumGroups = 0;
    AllSphereTrees = 0;
    AllPolyModelMeshes = 0;
    SoundBoxes = 0;
    Models = 0;
    TexFlips = 0;
    Materials = 0;
    Rails = 0;
    ModelBase = 0;
    ModelBlock = 0;
}

cCourseData::~cCourseData()
{
}

// ONLINE: from the files' contents, which lie in the arena (the .wdr's on a 128-byte boundary) and have been checked; the
// rest of what the game does here is ../course_files.cpp's.
void loadCourse(cCourseData* table, char* wdx, char* wdf, char* wdr, char* wfx)
{
    tWorldHeader* header = ps2_ptr_cast<tWorldHeader*>(wdx);
    table->Header = header;
    // The compiled-out assertions count: the size of GCC's expression table follows the number of instructions, and
    // the order of its entries decides the names' stack slots.
    table->Models = ps2_ptr_cast<tWorldModelEntry*>(header + 1);
    table->Groups = ps2_ptr_cast<tWorldGroupEntry*>(table->Models + header->NumModels);
    table->TexFlips = ps2_ptr_cast<tWorldTexFlip*>(table->Groups + header->GroupsWide * header->GroupsHigh);
    table->Materials = ps2_ptr_cast<tWorldMaterial*>(table->TexFlips + header->NumTexFlips);
    table->Rails = ps2_ptr_cast<char*>(table->Materials + header->NumMaterials);

    table->GroupData = wdf; // ONLINE
    int count = table->Header->GroupsWide * table->Header->GroupsHigh;
    table->NumGroups = count;
    table->GroupRecords = static_cast<char*>(port::arena_calloc(count, sizeof(tPS2TGroup))) /* ONLINE */;
    tPS2TGroup* group = ps2_ptr_cast<tPS2TGroup*>(table->GroupRecords);
    tWorldGroupEntry* entry = table->Groups;
    char* wdfData = table->GroupData;
    for (int i = 0; i < table->NumGroups; i++, entry++) {
        if (entry->HasGroup) {
            group->Header = ps2_ptr_cast<tGroupHeader*>(wdfData + ps2_ptr_cast<int>(entry->Group));
            setupCourseTables(group, table->Header->NodesWide * table->Header->NodesWide);
            entry->Group = group;
            group++;
        } else {
            entry->Group = 0;
        }
    }

    table->ModelBlock = wdr; // ONLINE
    table->ModelBase = ps2_ptr_cast<int>(wdr);
    for (int m = 0; m < table->Header->NumModels; m++) {
        int* model = ps2_ptr_cast<int*>(m * 8 + ps2_ptr_cast<int>(table->Models));
        *model += table->ModelBase;
        fixupModel(ps2_ptr_cast<tMdrModelFile*>(*model));
    }
    loadCourseScripts(table, wfx);
}
// Frees the course.
void freeCourse(cCourseData* table)
{
    char* header = ps2_ptr_cast<char*>(table->Header);
    port::arena_free(header);
    table->Header = 0;
    table->Models = 0;
    table->Groups = 0;
    table->Materials = 0;
    table->Rails = 0;
    port::arena_free(table->GroupData);
    table->GroupData = 0;
    port::arena_free(table->GroupRecords);
    table->GroupRecords = 0;
    table->ModelBase = 0;
    port::arena_free(table->ModelBlock);
    table->ModelBlock = 0;
    freeCourseScripts(table);
}

inline tWorldShapeEntry* getTreeList(const tWorldScripts* scripts, int index) { return &scripts->TreeLists[index]; }
inline tWorldShapeEntry* getMeshList(const tWorldScripts* scripts, int index) { return &scripts->MeshLists[index]; }
// Loads the course's scripts and the collision shapes of its models, sphere trees and polygon meshes (the .wfx file).
void loadCourseScripts(cCourseData* table, char* file)
{
    table->Scripts = ps2_ptr_cast<tWorldScripts*>(file); // ONLINE
    if (!table->Scripts) {
        return;
    }
    if (table->Scripts->Version != 1.01f) {
        port::arena_free(table->Scripts);
        table->Scripts = 0;
    }
    if (!table->Scripts) {
        return;
    }
    table->Scripts->SetsOffset = ps2_ptr_cast<int>(table->Scripts) + table->Scripts->SetsOffset;
    table->Scripts->TreeListsOffset = ps2_ptr_cast<int>(table->Scripts) + table->Scripts->TreeListsOffset;
    table->Scripts->MeshListsOffset = ps2_ptr_cast<int>(table->Scripts) + table->Scripts->MeshListsOffset;
    table->Scripts->ScriptsOffset = ps2_ptr_cast<int>(table->Scripts) + table->Scripts->ScriptsOffset;
    int commands = ps2_ptr_cast<int>(ps2_ptr_cast<tWorldScriptEntry*>(table->Scripts->Scripts) + table->Scripts->NumScripts);
    for (int s = 0; s < table->Scripts->NumScripts; s++) {
        tWorldScriptEntry* script = &ps2_ptr_cast<tWorldScriptEntry*>(table->Scripts->Scripts)[s];
        script->Data = commands + script->Data;
    }
    int count = table->Scripts->NumTreeLists;
    if (count > 0) {
        table->SphereTrees = new tSphereTreeList[count];
        int i;
        int treeId = 0;
        int total = 0;
        for (i = 0; i < table->Scripts->NumTreeLists; i++) {
            total += getTreeList(table->Scripts, i)->Count;
        }
        table->AllSphereTrees = new bxSphereTree[total];
        int used = 0;
        for (i = 0; i < table->Scripts->NumTreeLists; i++) {
            tWorldShapeEntry* entry = getTreeList(table->Scripts, i);
            tSphereTreeList* list = &table->SphereTrees[i];
            list->Trees = &table->AllSphereTrees[used];
            list->Count = entry->Count;
            used += list->Count;
            entry->DataOffset = ps2_ptr_cast<int>(table->Scripts) + entry->DataOffset;
            unsigned char* data = ps2_ptr_cast<unsigned char*>(entry->Data);
            for (int j = 0; j < list->Count; j++) {
                data += list->Trees[j].Load(data, treeId++);
            }
        }
    }

    int meshCount = table->Scripts->NumMeshLists;
    if (meshCount > 0) {
        table->PolyModelMeshes = new tPolyModelMeshList[meshCount];
        int i;
        int total = 0;
        for (i = 0; i < table->Scripts->NumMeshLists; i++) {
            total += getMeshList(table->Scripts, i)->Count;
        }
        table->AllPolyModelMeshes = new tPolyModelMesh[total];
        int used = 0;
        for (i = 0; i < table->Scripts->NumMeshLists; i++) {
            tWorldShapeEntry* entry = getMeshList(table->Scripts, i);
            tPolyModelMeshList* list = &table->PolyModelMeshes[i];
            list->Meshes = &table->AllPolyModelMeshes[used];
            list->Count = entry->Count;
            used += list->Count;
            entry->DataOffset = ps2_ptr_cast<int>(table->Scripts) + entry->DataOffset;
            char* data = entry->Data;
            for (int j = 0; j < list->Count; j++) {
                tPolyModelMesh* mesh = &list->Meshes[j];
                int* head = ps2_ptr_cast<int*>(data);
                int numFaces = head[0];
                int numVertices = head[1];
                int padding = head[2];
                data += 3 * sizeof(int);
                mesh->NumFaces = numFaces;
                mesh->Face = ps2_ptr_cast<int(*)[3]>(data);
                mesh->NumVertices = numVertices;
                data += numFaces * sizeof(int[3]);
                data += padding;
                mesh->Vertex = ps2_ptr_cast<t4Vector*>(data);
                data += numVertices * sizeof(t4Vector);
                mesh->Normal = ps2_ptr_cast<t4Vector*>(data);
                data += numFaces * sizeof(t4Vector);
            }
        }
    }
}

// Frees the scripts and the collision shapes.
void freeCourseScripts(cCourseData* obj)
{
    if (obj->Scripts) {
        port::arena_free(obj->Scripts);
        obj->Scripts = 0;
    }
    if (obj->PolyModelMeshes) {
        delete[] obj->PolyModelMeshes;
        obj->PolyModelMeshes = 0;
    }
    if (obj->SphereTrees) {
        delete[] obj->SphereTrees;
        obj->SphereTrees = 0;
    }
    if (obj->AllPolyModelMeshes) {
        delete[] obj->AllPolyModelMeshes;
        obj->AllPolyModelMeshes = 0;
    }
    if (obj->AllSphereTrees) {
        delete[] obj->AllSphereTrees;
        obj->AllSphereTrees = 0;
    }
}

// The number of an instance's script of one kind, -1 for none.
int getWScriptHeaderId(cCourseData* table, tInstanceRecord* inst, int kind)
{
    tWorldScripts* scripts = table->Scripts;
    if (scripts == 0) {
        return -1;
    }
    int set = getScriptSet(inst);
    if (set < 0) {
        return -1;
    }
    return set < scripts->NumSets ? scripts->Sets[set].Scripts[kind] : -1; // ONLINE
}

// A script by its number.
tScriptData* getWScriptScript(cCourseData* table, int script)
{
    if (!table->Scripts || script < 0 || script >= table->Scripts->NumScripts) { // ONLINE
        return 0;
    }
    return &table->Scripts->Scripts[script];
}

// The textures of an animated material.
tTexFlipRecord* getTexFlip(cCourseData* table, int id)
{
    return ps2_ptr_cast<tTexFlipRecord*>(&table->TexFlips[id]);
}

// The record of a rail or spline.
tSplineRecord* getRailResource(cCourseData* table, int id)
{
    return ps2_ptr_cast<tSplineRecord*>(table->Rails + id * 0x34);
}

// The node of the grid under a position, and the node's column and row.
tPS2INode* cCourseData::getINodeAt(const t4Vector& position, int* x, int* y)
{
    tWorldHeader* header = Header;
    if (!header) {
        return 0;
    }
    int nodeSize = header->GroupSize / header->NodesWide;
    const float* place = &position.Vector.X;
    float dy = place[1] - header->OriginY;
    float dx = place[0] - header->OriginX;
    *x = static_cast<int>(dx / nodeSize);
    *y = static_cast<int>(dy / nodeSize);
    return getINode(*x, *y);
}

// The node at a column and row, counted over the whole course; 0 outside or while its group isn't loaded.
tPS2INode* cCourseData::getINode(int x, int y)
{
    if (x < 0 || x >= Header->GroupsWide * Header->NodesWide || !Header || y < 0 ||
        y >= Header->GroupsHigh * Header->NodesWide) {
        return 0;
    }
    int groupX = x / Header->NodesWide;
    int groupY = y / Header->NodesWide;
    int index = groupY * Header->GroupsWide + groupX;
    tPS2TGroup* group = findGroup(index);
    return group ? &(&group->Nodes[(y - groupY * Header->NodesWide) * Header->NodesWide])[x - groupX * Header->NodesWide]
                 : 0;
}

// Descriptive name: one of the course's lists of collision trees.
static inline tSphereTreeList* getSphereTreeList(cCourseData* course, int index)
{
    return &course->SphereTrees[index];
}

// The collision trees of an instance's model.
tSphereTreeList* cCourseData::getSphereTreeInfo(tInstanceId id)
{
    return getSphereTreeList(this, getTreeList(findCourseInstance(this, id)));
}

// A patch of a node.
tPatchRecord* getPatch(cCourseData* table, int section, int node, int patch)
{
    if (section == 0xFFFF) {
        return 0;
    }
    tPS2TGroup* group = table->Groups[section].Group;
    tPS2INode* inode = &group->Nodes[node];
    tGroupRef* refs = &group->Refs[inode->FirstPatch];
    return &group->Patches[refs[patch].Index];
}

// An instance by its group and its place there, or 0.
tInstanceRecord* findCourseInstance(cCourseData* table, tInstanceId id)
{
    if (id.Section >= table->NumGroups) { // ONLINE: one that a script names
        return 0;
    }
    tPS2TGroup* group = table->getSection(id.Section);
    if (group && id.Index < group->Header->NumInstances) {
        return &group->Instances[id.Index];
    }
    return 0;
}

// A segment by its group and its place there.
cSplineSegment* getSplineSegment(cCourseData* table, const tInstanceId* ref)
{
    tPS2TGroup* group = table->getSection(ref->Section);
    return ps2_ptr_cast<cSplineSegment*>(ps2_ptr_cast<char*>(group->Unknown18) + ref->Index * 0x80);
}

// A spline segment from its reference.
cSplineSegment* getSplineSegment(cCourseData* table, int* ref)
{
    const tInstanceId* id = ps2_ptr_cast<const tInstanceId*>(ref);
    tPS2TGroup* group = table->getSection(id->Section);
    if (!group) { // ONLINE
        return 0;
    }
    return ps2_ptr_cast<cSplineSegment*>(ps2_ptr_cast<char*>(group->Segments) + id->Index * 0x80);
}

// Descriptive name: a value kept inside a range, as in Tricky's tu_0025EDF0.
inline int clampCell(int value, int low, int high)
{
    return value < low ? low : high < value ? high : value;
}

tPS2INode* cCourseData::getINodeInGroup(const tPS2TGroup* group, float x, float y)
{
    int column = clampCell(static_cast<int>(Header->NodesWide * (x + Header->GroupSize / 2) / Header->GroupSize), 0,
                           Header->NodesWide - 1);
    int row = clampCell(static_cast<int>(Header->NodesWide * (y + Header->GroupSize / 2) / Header->GroupSize), 0,
                        Header->NodesWide - 1);
    tPS2INode* nodes = &group->Nodes[row * Header->NodesWide];
    return &nodes[column];
}

// Whether a group isn't loaded.
bool cCourseData::isGroupFree(int index)
{
    return Groups[index].Group == 0;
}

tPolyModelMeshList::~tPolyModelMeshList()
{
}

tSphereTreeList::~tSphereTreeList()
{
}

} // namespace ssx::online::ssx1::game
