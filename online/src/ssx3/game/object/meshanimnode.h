// Copied from SSX 3 (the decomp's src/object/meshanimnode.h).
#ifndef OBJECT_MESHANIMNODE_H
#define OBJECT_MESHANIMNODE_H

#include "common.h"
#include "object/instancenode.h"

#include <vector>

namespace ssx::online::ssx3::game {

// The part of a mesh anim node saved in replays (PSP names). Size 0xC.
struct cMeshAnimNodeState {
    /* 0x0 */ float Life;
    /* 0x4 */ float AngVel;
    /* 0x8 */ float FadeTime;
};

// An instance whose meshes fly apart (PSP layout).
class cMeshAnimNode : public cInstanceNode, public cMeshAnimNodeState {
public:
    cMeshAnimNode(const int id, tInstanceRecord* instance, struct tMakeMeshAnimData* data, const tCollideInfo* collide,
                  cInstanceNode* parent);
    virtual ~cMeshAnimNode();
    virtual void expire(const bool runScript);
    virtual void loseFocus();
    void init();
    void update();
    virtual bool pose(t4Matrix* mats, float& fade);

    /* 0x030 */ std::vector<tQuaternion> Qrot; // per-mesh rotations
    /* 0x1B0 */ std::vector<t4Vector> Axis;
    /* 0x330 */ std::vector<float> Angle;
    /* 0x390 */ t4Vector Disperse;
    /* 0x3A0 */ t4Vector InitVel;
    /* 0x3B0 */ std::vector<t4Vector> Pos;
    /* 0x530 */ std::vector<t4Vector> Vel;
    /* 0x6B0 */ int Type;
    /* 0x6B4 */ float Drag;
    /* 0x6B8 */ char Unknown6B8[0x8]; // the size retail allocates is 0x6C0
};

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_MESHANIMNODE_H */
