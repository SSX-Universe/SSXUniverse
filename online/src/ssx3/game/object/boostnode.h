// Copied from SSX 3 (the decomp's src/object/boostnode.h).
#ifndef OBJECT_BOOSTNODE_H
#define OBJECT_BOOSTNODE_H

#include "common.h"
#include "object/instancenode.h"

namespace ssx::online::ssx3::game {

struct tMakeBoostData;
class cBeing;

// A boost pad's state (PSP names). Size 0x30, saved whole in the replay.
struct cBoostNodeState {
    /* 0x00 */ t4Vector Boost; // the direction it pushes
    /* 0x10 */ float MaxSpeed; // negative for type 2
    /* 0x14 */ float Drag;     // below 0 the node drags instead of boosting
    /* 0x18 */ int BoostTime;  // timer ticks
    /* 0x1C */ int Time;
    /* 0x20 */ int Type;
};

// A boost pad (PSP name). cInstanceNode is followed by the state at 0x20.
class cBoostNode : public cInstanceNode, public cBoostNodeState {
public:
    cBoostNode(const int id, const tObjNodeType type, tInstanceRecord* instance, tMakeBoostData* data);
    virtual ~cBoostNode();
    virtual void update();
    virtual void signal(int signal, float value);
    // New virtuals, in the PSP declaration order (retail vtable 0x004914E0, slots 47 to 50).
    virtual void applyBoost(cBeing* being);
    virtual void applyDrag(cBeing* being);
    virtual void boostStart();
    virtual void boostEnd();
};

// Inline bodies (their out-of-line copies are in inline/boostnode_360AF0).
inline void cBoostNode::boostStart() {}

inline void cBoostNode::boostEnd() {}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_BOOSTNODE_H */
