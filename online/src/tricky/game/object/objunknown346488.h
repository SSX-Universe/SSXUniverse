// Copied from SSX Tricky's decomp (object/objunknown346488.h): changed only to run in SSX Online (// ONLINE:); what a loaded course is made of, without what the game keeps of it while it is ridden.
#ifndef OBJECT_OBJUNKNOWN346488_H
#define OBJECT_OBJUNKNOWN346488_H

#include "util/courseresolve.h"
#include "intersect/bxtree.h"
#include "intersect/worldinttypes.h"

namespace ssx::online::tricky::game {
struct tCourseScripts; // object/scriptnode.h
// Descriptive name: the collision meshes of one model.
struct tPolyModelMeshList {
    tPolyModelMeshList()
    {
        Count = 0;
        Meshes = 0;
    }

    /* 0x0 */ ps2::ptr32<tPolyModelMesh> Meshes;
    /* 0x4 */ int Count;
};

// Descriptive name: the sphere trees of one model.
struct tSphereTreeList {
    tSphereTreeList()
    {
        Count = 0;
        Trees = 0;
    }
    ~tSphereTreeList() {}

    /* 0x0 */ ps2::ptr32<bxSphereTree> Trees;
    /* 0x4 */ int Count;
};

// Descriptive name: The loaded course: its resolver, scripts, sphere trees and collision meshes.
class cCourseData {
public:
    /* 0x00 */ cCourseResolve Resolver;
    /* 0x14 */ tCourseScripts* Scripts;
    /* 0x18 */ tSphereTreeList* SphereTrees;
    /* 0x1C */ bxSphereTree* AllSphereTrees; // the trees that the entries of SphereTrees share out
    /* 0x20 */ tPolyModelMeshList* PolyModelMeshes;
    /* 0x24 */ tPolyModelMesh* AllPolyModelMeshes; // the same for PolyModelMeshes
};

} // namespace ssx::online::tricky::game

#endif /* OBJECT_OBJUNKNOWN346488_H */
