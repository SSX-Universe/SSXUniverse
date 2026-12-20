// Copied from SSX 3 (the decomp's src/object/animnode.h).
#ifndef OBJECT_ANIMNODE_H
#define OBJECT_ANIMNODE_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "common.h"
#include "object/movenode.h"

namespace ssx::online::ssx3::game {

class cMeshAnimFrame;
struct tIntersectInfo;

// How fast one mesh of an animated node is moving (PSP name and layout). Size 0x20.
struct tMeshVelocity {
    /* 0x00 */ t4Vector Vel;
    /* 0x10 */ t4Vector AngVel;
};

// The saved state of an animated node (PSP base class and names; the PS2 bool is 4 bytes).
class cAnimNodeState {
public:
    /* 0x00 */ float CurrTime;
    /* 0x04 */ float CacheTime;
    /* 0x08 */ float FrameStart;
    /* 0x0C */ float FrameEnd;
    /* 0x10 */ bool MeshVelocityDirty;
};

// An animated moving object. Size 0x50 on the PS2; only the members used by decompiled code are declared.
class cAnimNode : public cAnimNodeState, public cMoveNode {
public:
    cAnimNode(const int id, tObjNodeType type, tInstanceRecord* instance, bool forceVisible);
    virtual ~cAnimNode();
    virtual int frameUpdateEvent(float frame);
    virtual bool updateNode();
    virtual bool hasAnimMats() const;
    virtual const t4Matrix* getAnimMats();
    virtual float getAnimFrame() const;
    virtual void makeAnimMats(const t4Matrix* root, t4Matrix* mats);

    // PSP inline.
    void clearFrameEvent()
    {
        FrameStart = 1.0e10f;
        FrameEnd = 1.0e10f;
    }
    virtual void updateRootTransform();
    virtual void cacheFrame(); // vtable slot 52
    virtual float getAnimSpeed(); // vtable slot 53
    t4Matrix* getAnimMat(int index);
    void setAnimMeshCache();
    void calcPosition(tInstanceRecord* instance, int mesh, t4Vector& position);
    void updateMeshVelocity();
    const t4Matrix* getFrameMat(int index) const; // PSP name
    void updateIntersectInfo(tIntersectInfo& info);
    bool frameUpdate();

    /* 0x40 */ int NumAnimMeshes;
    /* 0x44 */ t4Matrix* AnimMats;
    /* 0x48 */ cMeshAnimFrame* AnimFrames;
    /* 0x4C */ tMeshVelocity* MeshVelocity; // one per mesh
};

// Inline bodies (their out-of-line copies are in inline/animnode_361060).
inline bool cAnimNode::updateNode()
{
    return true;
}

// CurrTime is in seconds; animations run at 30 frames a second.
inline float cAnimNode::getAnimFrame() const
{
    return CurrTime * 30.0f;
}

inline float cAnimNode::getAnimSpeed()
{
    return 0.0f;
}

inline bool cAnimNode::hasAnimMats() const
{
    return true;
}

inline const t4Matrix* cAnimNode::getAnimMats()
{
    if (Flags & 1) { // the root transform is dirty
        updateRootTransform();
    }
    return AnimMats;
}

inline t4Matrix* cAnimNode::getAnimMat(int index)
{
    if (isRootTransformDirty()) {
        updateRootTransform();
    }
    return &AnimMats[index];
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_ANIMNODE_H */
