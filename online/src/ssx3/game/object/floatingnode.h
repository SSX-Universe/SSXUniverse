// Copied from SSX 3 (the decomp's src/object/floatingnode.h).
#ifndef OBJECT_FLOATINGNODE_H
#define OBJECT_FLOATINGNODE_H

#include "common.h"
#include "vector.h"
#include "object/movenode.h"
#include "object/modifierblock.h"

namespace ssx::online::ssx3::game {

struct t4Matrix;
struct tMakeFloatingData;
class cBxReplayFrame;

// The bounding box of a floating node's instance and its radius. Size 0x30.
struct tFloatBoundBoxInfo {
    /* 0x00 */ tBoundBox BoundBox;
    /* 0x20 */ float Radius;
};

// The spring simulation of a floating node, saved in replays (PSP names). Size 0x48.
class cFloatingNodeState {
public:
    /* 0x00 */ float ZSpring;
    /* 0x04 */ float ZDamp;
    /* 0x08 */ float ForceScale;
    /* 0x0C */ float ASpring;
    /* 0x10 */ float ADamp;
    /* 0x14 */ float TorqueScale;
    /* 0x18 */ float Force;
    /* 0x1C */ float Vel;
    /* 0x20 */ float Zo;
    /* 0x24 */ float Z;
    /* 0x28 */ float OX;
    /* 0x2C */ float OoX;
    /* 0x30 */ float WX;
    /* 0x34 */ float TX;
    /* 0x38 */ float OY;
    /* 0x3C */ float OoY;
    /* 0x40 */ float WY;
    /* 0x44 */ float TY;
};

// An object that floats on water. cFloatingNodeState is at 0x2C (PSP 0x28). Size 0x7C.
class cFloatingNode : public cMoveNode, public cFloatingNodeState {
public:
    virtual bool updateNode();
    cFloatingNode(const int id, tInstanceRecord* instance, tMakeFloatingData* data);
    virtual ~cFloatingNode();

    void initInfo();
    void purgeInfo();
    virtual void restoreOverlapSystem();
    virtual void updateOverlapSystem();
    virtual void updateIntersectInfo(tIntersectInfo& info);
    virtual void applyForce(const tIntersectInfo& info, const t4Vector& force);
    virtual void makeAnimMats(const t4Matrix* root, t4Matrix* mats);
    void* getNodeState();
    bool hasBoundBox();
    bool hasAnimMats() const;
    const tBoundBox* getBoundBox() const;
    const t4Matrix* getAnimMats();
    const t4Matrix* getAnimMat(int index);
    void updateRootTransform();

    /* 0x74 */ t4Matrix* AnimMats;
    /* 0x78 */ tFloatBoundBoxInfo* Info;
};

// Inline bodies (their out-of-line copies are in inline/floatingnode_361768).
inline void* cFloatingNode::getNodeState()
{
    return static_cast<cFloatingNodeState*>(this);
}

inline bool cFloatingNode::hasBoundBox()
{
    return true;
}

inline const tBoundBox* cFloatingNode::getBoundBox() const
{
    if (ModifierBlock) {
        return ModifierBlock->getBoundBox();
    }
    return reinterpret_cast<const tBoundBox*>(Info);
}

inline bool cFloatingNode::hasAnimMats() const
{
    return true;
}

inline const t4Matrix* cFloatingNode::getAnimMats()
{
    if (isRootTransformDirty()) {
        updateRootTransform();
    }
    return AnimMats;
}

inline const t4Matrix* cFloatingNode::getAnimMat(int index)
{
    if (isRootTransformDirty()) {
        updateRootTransform();
    }
    return &AnimMats[index];
}

inline void cFloatingNode::updateRootTransform()
{
    makeAnimMats(getRootTransform(), AnimMats);
    resetRootTransformDirty();
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_FLOATINGNODE_H */
