// Copied from SSX 3 (the decomp's src/object/animdelta.h).
#ifndef OBJECT_ANIMDELTA_H
#define OBJECT_ANIMDELTA_H

#include "common.h"
#include "object/animobject.h"

namespace ssx::online::ssx3::game {

class cBxReplayFrame;

// An object animation applied as a delta.
class cAnimDeltaNode : public cAnimObjectNode {
public:
    cAnimDeltaNode(const int id, tInstanceRecord* instance, const struct tMakeAnimDeltaData* data);
    cAnimDeltaNode(int id, tObjNodeType type, tInstanceRecord* instance, const tMakeAnimObjectData* data);
    virtual ~cAnimDeltaNode();
    virtual void* getNodeState();
    virtual void signal(int signal, float value);
    virtual bool updateNode();

    /* 0x6C */ float Delta;
};

// Inline bodies (their out-of-line copies are in inline/animdelta_361DE0).
inline cAnimDeltaNode::~cAnimDeltaNode()
{
}

inline void* cAnimDeltaNode::getNodeState()
{
    return static_cast<cAnimObjectNodeState*>(this);
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_ANIMDELTA_H */
