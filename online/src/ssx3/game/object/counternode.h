// Copied from SSX 3 (the decomp's src/object/counternode.h).
#ifndef OBJECT_COUNTERNODE_H
#define OBJECT_COUNTERNODE_H

#include "common.h"
#include "object/instancenode.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

struct tMakeCounterData;

// A counter node's saved state (PSP layout). Size 0x8.
class cCounterNodeState {
public:
    /* 0x0 */ int Count;
    /* 0x4 */ int Counted;
};

// An instance that counts its collisions (PSP name). Only what decompiled code uses is declared.
class cCounterNode : public cInstanceNode, public cCounterNodeState {
public:
    cCounterNode(const int id, tInstanceRecord* instance, tMakeCounterData* data);
    virtual ~cCounterNode();
    virtual void update();
    virtual void signal(int signal, float value);
};

// Inline bodies (their out-of-line copies are in inline/counternode_361530).
inline cCounterNode::~cCounterNode()
{
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_COUNTERNODE_H */
