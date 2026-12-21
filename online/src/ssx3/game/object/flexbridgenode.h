// Copied from SSX 3 (the decomp's src/object/flexbridgenode.h).
#ifndef OBJECT_FLEXBRIDGENODE_H
#define OBJECT_FLEXBRIDGENODE_H

#include "common.h"
#include "vector.h"
#include "object/instancenode.h"
#include "object/spring.h"
#include "wscript/wscriptnulltype.h"

namespace ssx::online::ssx3::game {

class cGridMesh;
class cBxReplayFrame;
class cWorldIntersectType;

// A flex bridge's settings in the world data (PSP layout). Size 0x28. The PSP debug info lists the spring
// settings as its own members; they are laid out exactly as a tSpringData.
struct tMakeFlexBridgeData : tSpringData {
    tMakeFlexBridgeData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeFlexBridgeData(const WScriptNullType& null)
    {
        LSpring = 500.0f;
        LDamp = 1.0f;
        ASpring = 2400.0f;
        ADamp = 0.1f;
        ForceScale = 0.1f;
        TorqueScale = 10.0f;
        LengthScale = 0.0f;
        Width = 16;
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x20 */ tResourceID InstId;
    /* 0x24 */ WScriptNullType Null;
};

// A flex bridge's saved state (PSP layout). Size 0x30.
class cFlexBridgeNodeState {
public:
    /* 0x00 */ t4Vector BottomLeftOffset;
    /* 0x10 */ t4Vector BottomRightOffset;
    /* 0x20 */ float RailHeight;
    /* 0x24 */ int TextureId;
};

// A bendable bridge: a spring strip across a grid of vertices (PSP layout). Size 0xB0.
class cFlexBridgeNode : public cInstanceNode, public cFlexBridgeNodeState {
public:
    void updateGrid(); // PSP name
    cFlexBridgeNode(const int id, tInstanceRecord* instance, tMakeFlexBridgeData* data);
    virtual ~cFlexBridgeNode();
    virtual void update();
    virtual void render();
    virtual void* getNodeState();
    virtual bool hasIntersect() const;
    virtual bool hasBoundBox();
    virtual const tBoundBox* getBoundBox() const;

    void setupGrid();
    void initSpringNodes();
    virtual void updateIntersectInfo(tIntersectInfo& info);
    virtual void applyForce(const tIntersectInfo& info, const t4Vector& force);
    virtual int intersect(cWorldIntersectType& type, tIntersectInfo* info, int max, int flags);

    /* 0x50 */ cSpring Mesh;
    /* 0x78 */ cGridMesh* GridMesh;
    /* 0x7C */ t4Vector* Verts;
    /* 0x80 */ t4Vector* FaceNorms;
    /* 0x84 */ unsigned char* Faces;
    /* 0x90 */ tBoundBox BoundBox;
};

// Inline bodies (their out-of-line copies are in inline/flexbridgenode_361558).
// Returns the node itself, not its cFlexBridgeNodeState.
inline void* cFlexBridgeNode::getNodeState()
{
    return this;
}

inline bool cFlexBridgeNode::hasIntersect() const
{
    return true;
}

inline bool cFlexBridgeNode::hasBoundBox()
{
    return true;
}

inline const tBoundBox* cFlexBridgeNode::getBoundBox() const
{
    return &BoundBox;
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_FLEXBRIDGENODE_H */
