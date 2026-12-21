// Copied from SSX 3 (the decomp's src/object/fencenode.h).
#ifndef OBJECT_FENCENODE_H
#define OBJECT_FENCENODE_H

#include "common.h"
#include "object/instancenode.h"
#include "wscript/wscriptargs.h"
#include "intersect/intersectinfo.h"

namespace ssx::online::ssx3::game {

// A fence's replay state (PSP name and layout). Size 0x24.
class cFenceNodeState {
public:
    /* 0x00 */ tMakeFenceData FenceData;
    /* 0x10 */ float Force;
    /* 0x14 */ float ForceMax;
    /* 0x18 */ float ForceStep;
    /* 0x1C */ int NextPropTime;
    /* 0x20 */ int PrevPropTime;
};

class cGridMesh;

// A fence (PSP name and members): a cInstanceNode with a cFenceNodeState, a grid mesh and 16 vertices. Only the
// members used by decompiled code are declared. Size 0x10C on the PS2.
class cFenceNode : public cInstanceNode, public cFenceNodeState {
public:
    // A fence a neighbour's wave reaches (PSP signature).
    cFenceNode(const int id, tInstanceRecord* instance, tMakeFenceData* data, bool next, float force);
    // A fence that something hit (PS2 only).
    cFenceNode(const int id, tInstanceRecord* instance, tMakeFenceData* data, const tCollideInfo* collide);
    virtual ~cFenceNode();
    virtual void update();
    virtual void render();
    virtual void onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being);
    void setupFence();
    void updateGrid();
    void makeNeighbour(tInstanceRecord* instance, bool next);
    void neighbourCollide(bool next, float force);
    void setForce(float force);

    /* 0x040 */ cGridMesh* GridMesh;
    /* 0x044 */ t3Vector Verts[16];
    /* 0x104 */ tInstanceRecord* NextInstance;
    /* 0x108 */ tInstanceRecord* PrevInstance;
};

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_FENCENODE_H */
