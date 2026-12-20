// Copied from SSX 3 (the decomp's src/object/animteeter.h).
#ifndef OBJECT_ANIMTEETER_H
#define OBJECT_ANIMTEETER_H

#include "common.h"
#include "object/animnode.h"

namespace ssx::online::ssx3::game {

// The saved state of a teetering node (names from the PSP build). Size 0x30.
class cAnimTeeterNodeState {
public:
    /* 0x00 */ float TorqueSum;
    /* 0x04 */ float AnimSpeed;
    /* 0x08 */ float TorqueScale;
    /* 0x0C */ float BounceFactor;
    /* 0x10 */ float FromTime;
    /* 0x14 */ float ToTime;
    /* 0x18 */ float MaxAnimSpeed;
    /* 0x1C */ float Damp;
    /* 0x20 */ float Spring;
    /* 0x24 */ float PivotTime;
    /* 0x28 */ float W;
    /* 0x2C */ int AnimSign;
};

// An animated node that rocks about a pivot when pushed.
class cAnimTeeterNode : public cAnimTeeterNodeState, public cAnimNode {
public:
    cAnimTeeterNode(const int id, tInstanceRecord* instance, const struct tMakeAnimTeeterData* data);
    cAnimTeeterNode(const int id, tObjNodeType type, tInstanceRecord* instance);
    virtual ~cAnimTeeterNode();
    virtual void* getNodeState();
    virtual bool updateNode();
    int getAnimDir() const;
    virtual float getAnimSpeed();
    virtual void applyForce(const tIntersectInfo& info, const t4Vector& force);
};

// Inline bodies (their out-of-line copies are in inline/animteeter_361400).
inline cAnimTeeterNode::~cAnimTeeterNode()
{
}

inline void* cAnimTeeterNode::getNodeState()
{
    return static_cast<cAnimTeeterNodeState*>(this);
}

// Which way the animation is running: 1 or -1.
inline int cAnimTeeterNode::getAnimDir() const
{
    int dir = -1;
    if (AnimSpeed >= 0.0f) {
        dir = 1;
    }
    return dir;
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_ANIMTEETER_H */
