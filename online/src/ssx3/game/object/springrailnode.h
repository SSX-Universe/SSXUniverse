// Copied from SSX 3 (the decomp's src/object/springrailnode.h).
#ifndef OBJECT_SPRINGRAILNODE_H
#define OBJECT_SPRINGRAILNODE_H

#include "common.h"
#include "object/flexrailnode.h"

namespace ssx::online::ssx3::game {

// One node of a spring rail (PSP layout). Size 0x60.
struct tSpringRailNode {
    tSpringRailNode() { InstId.m_ID = 0xFFFFFFFF; }

    /* 0x00 */ t4Vector P;
    /* 0x10 */ t4Vector V;
    /* 0x20 */ t4Vector O;
    /* 0x30 */ t4Vector W;
    /* 0x40 */ t4Vector T;
    /* 0x50 */ tResourceID InstId;
    /* 0x54 */ int Mesh;
};

struct tIntersectInfo;

// PSP layout. Size 0xC.
class cSpringRailNodeState {
public:
    /* 0x0 */ float ASpring;
    /* 0x4 */ float ADamp;
    /* 0x8 */ float TorqueScale;
};

// A sprung rail. Only what decompiled code uses is declared. Vtable 0x0048FD90.
class cSpringRailNode : public cFlexRailNode, public cSpringRailNodeState {
public:
    cSpringRailNode(tInstanceRecord* instance, const tMakeSpringRailData* data);
    virtual ~cSpringRailNode();
    virtual void updateIntersectInfo(tIntersectInfo& info);
    virtual void applyForce(const tIntersectInfo& info, const t4Vector& force);
    virtual void updateNodes();
    virtual void updateMats();
    virtual int getMesh(int index);
    virtual void updateBoundBox();
    void getPosition(tSpringRailNode& node) const;

    /* 0x70 */ tSpringRailNode* Nodes; // PSP 0x6C
};

// Inline bodies (their out-of-line copies are in inline/springrailnode_3615C0).
inline int cSpringRailNode::getMesh(int index)
{
    return Nodes[index].Mesh;
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_SPRINGRAILNODE_H */
