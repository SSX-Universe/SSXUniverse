// Copied from SSX 3 (the decomp's src/object/flexrailnode.h).
#ifndef OBJECT_FLEXRAILNODE_H
#define OBJECT_FLEXRAILNODE_H

#include "common.h"
#include "wscript/wscriptnulltype.h"
#include "object/instancenode.h"
#include "outside.h"
#include "intersect/nash.h"

namespace ssx::online::ssx3::game {

class cFlexRailNode;
class cRailModifier;
class cSimpleTube;
struct tIntersectInfo;

// What a space node stands for. Only the values used by decompiled code are listed.
// What an octree node stands for (PSP enum).
enum eSpaceNodeType {
    kSNT_Error = 0,
    kSNT_SplineSegment = 1,
    kSNT_Rail = 2,
    kSNT_FlexRail = 3,
    kSNT_CameraTrigger = 4,
    kSNT_AudioVolume = 5,
    kSNT_Light = 6,
    kSNT_FogVol = 7,
    kSNT_Halo = 8,
    kSNT_Num = 9,
};

// An octree node tagged with what it stands for (PSP layout). Size 0xC.
class cTypedSpaceNode : public nash::Node {
public:
    /* 0x8 */ eSpaceNodeType type;
};

// A moving rail's node in the collision octree (PSP layout). Size 0x10.
class cRailSpaceNode : public cTypedSpaceNode {
public:
    cRailSpaceNode()
    {
        type = kSNT_Rail;
    }

    /* 0xC */ cRailModifier* Rail;
};

// A flex rail's node in the collision octree. Size 0x10.
class cFlexRailSpaceNode : public cTypedSpaceNode {
public:
    // PSP: the only constructor; it passes kSNT_FlexRail to cTypedSpaceNode(eSpaceNodeType).
    cFlexRailSpaceNode()
    {
        type = kSNT_FlexRail;
    }

    /* 0xC */ cFlexRailNode* FlexNode;
};

// A flex rail's saved state (PSP layout). Size 0x30.
class cFlexRailNodeState {
public:
    /* 0x00 */ int NumNodes;
    /* 0x04 */ int RailFlags;
    /* 0x10 */ tBoundBox BoundBox;
};

// What a rail is made from (PSP layout; the PSP names the arrays InstId1-8 and Mesh1-8). Size 0x48.
struct tMakeFlexRailData {
    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ _tResourceID InstIds[8]; // the plain base: retail builds no array constructor loop
    /* 0x24 */ int Meshes[8];
    /* 0x44 */ int Flags;
};

// PSP layouts. Size 0x58.
struct tMakeFloatRailData : tMakeFlexRailData {
    tMakeFloatRailData()
    {
        InstId.m_ID = 0xFFFFFFFF;
        InstIds[0].m_ID = 0xFFFFFFFF;
        InstIds[1].m_ID = 0xFFFFFFFF;
        InstIds[2].m_ID = 0xFFFFFFFF;
        InstIds[3].m_ID = 0xFFFFFFFF;
        InstIds[4].m_ID = 0xFFFFFFFF;
        InstIds[5].m_ID = 0xFFFFFFFF;
        InstIds[6].m_ID = 0xFFFFFFFF;
        InstIds[7].m_ID = 0xFFFFFFFF;
    }
    tMakeFloatRailData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        InstIds[0].m_ID = 0xFFFFFFFF;
        InstIds[1].m_ID = 0xFFFFFFFF;
        InstIds[2].m_ID = 0xFFFFFFFF;
        InstIds[3].m_ID = 0xFFFFFFFF;
        InstIds[4].m_ID = 0xFFFFFFFF;
        InstIds[5].m_ID = 0xFFFFFFFF;
        InstIds[6].m_ID = 0xFFFFFFFF;
        InstIds[7].m_ID = 0xFFFFFFFF;
        Meshes[0] = -1;
        Meshes[1] = -1;
        Meshes[2] = -1;
        Meshes[3] = -1;
        Meshes[4] = -1;
        Meshes[5] = -1;
        Meshes[6] = -1;
        Meshes[7] = -1;
        Flags = 1;
        LSpring = 0.5f;
        LDamp = 0.5f;
        ForceScale = 1.0f;
        Null = null;
    }

    /* 0x48 */ float LSpring;
    /* 0x4C */ float LDamp;
    /* 0x50 */ float ForceScale;
    /* 0x54 */ WScriptNullType Null;
};

struct tMakeSpringRailData : tMakeFlexRailData {
    tMakeSpringRailData()
    {
        InstId.m_ID = 0xFFFFFFFF;
        InstIds[0].m_ID = 0xFFFFFFFF;
        InstIds[1].m_ID = 0xFFFFFFFF;
        InstIds[2].m_ID = 0xFFFFFFFF;
        InstIds[3].m_ID = 0xFFFFFFFF;
        InstIds[4].m_ID = 0xFFFFFFFF;
        InstIds[5].m_ID = 0xFFFFFFFF;
        InstIds[6].m_ID = 0xFFFFFFFF;
        InstIds[7].m_ID = 0xFFFFFFFF;
    }
    tMakeSpringRailData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        InstIds[0].m_ID = 0xFFFFFFFF;
        InstIds[1].m_ID = 0xFFFFFFFF;
        InstIds[2].m_ID = 0xFFFFFFFF;
        InstIds[3].m_ID = 0xFFFFFFFF;
        InstIds[4].m_ID = 0xFFFFFFFF;
        InstIds[5].m_ID = 0xFFFFFFFF;
        InstIds[6].m_ID = 0xFFFFFFFF;
        InstIds[7].m_ID = 0xFFFFFFFF;
        Meshes[0] = -1;
        Meshes[1] = -1;
        Meshes[2] = -1;
        Meshes[3] = -1;
        Meshes[4] = -1;
        Meshes[5] = -1;
        Meshes[6] = -1;
        Meshes[7] = -1;
        Flags = 1;
        ASpring = 0.5f;
        ADamp = 0.5f;
        TorqueScale = 1.0f;
        Null = null;
    }

    /* 0x48 */ float ASpring;
    /* 0x4C */ float ADamp;
    /* 0x50 */ float TorqueScale;
    /* 0x54 */ WScriptNullType Null;
};

// A bendable rail. Only what decompiled code uses is declared; updateNodes and updateMats are its own
// first two virtuals (vtable 0x004900D0, slots 47 and 48).
class cFlexRailNode : public cInstanceNode, public cFlexRailNodeState {
public:
    cFlexRailNode(tObjNodeType type, tInstanceRecord* instance, const tMakeFlexRailData* data);
    virtual ~cFlexRailNode();
    virtual void update();
    virtual void render();
    virtual bool isFlexRail() const;
    virtual void updateNodes();
    virtual void updateMats();
    virtual int getMesh(int index);
    virtual void updateBoundBox() = 0;
    void applyForce(const tIntersectInfo& info, const t4Vector& force); // PSP vtable slot (empty on the PS2)
    void updateIntersectInfo(tIntersectInfo& info); // PSP vtable slot (empty on the PS2)
    // PSP name and signature (the same arguments as cRailModifier::splineIntersect).
    void splineIntersect(const t4Vector& pos, const t4Vector& min, const t4Vector& max, unsigned int flags, bool& hit,
                         float& dist, tIntersectInfo* info);
    // Inline on the PS2.
    inline void updateMat(t4Matrix& mat, const t4Vector& p0, const t4Vector& p1, const t4Vector& p2,
                          const t4Vector& p3);
    void updateSpaceHash();
    void addSpaceHash();
    void remSpaceHash();

    /* 0x50 */ t4Matrix* Mats;
    /* 0x54 */ cFlexRailSpaceNode* Node; // the rail's node in the collision octree
    /* 0x58 */ cSimpleTube* Tube;
};

// Inline bodies (their out-of-line copies are in inline/flexrailnode_361578 and inline/flexrailnode_3615D8).
inline void cFlexRailNode::updateNodes() {}

inline void cFlexRailNode::updateMats() {}

inline void cFlexRailNode::applyForce(const tIntersectInfo& info, const t4Vector& force) {}

inline void cFlexRailNode::updateIntersectInfo(tIntersectInfo& info) {}

// A flex rail node has no mesh of its own.
inline int cFlexRailNode::getMesh(int index)
{
    return 0;
}

inline bool cFlexRailNode::isFlexRail() const
{
    return true;
}

// The spline basis the rail segments use (PSP name).
extern t4Matrix CatmullRom;

// Builds the cubic of one segment from its four control points: each coordinate's row is the basis times the four
// points' values of that coordinate, and the result is transposed so that the rows are the coefficients.
inline void cFlexRailNode::updateMat(t4Matrix& mat, const t4Vector& p0, const t4Vector& p1, const t4Vector& p2,
                                     const t4Vector& p3)
{
    // The PSP reads the coordinates through the accessors t4vect::x()/y()/z(); the component pointers stand in for
    // them (written as p0.x etc., GCC forms each point's address in a register before the first segment).
    const float* c0 = &p0.x;
    const float* c1 = &p1.x;
    const float* c2 = &p2.x;
    const float* c3 = &p3.x;
    t4Vector x = CatmullRom * t4Vector(c0[0], c1[0], c2[0], c3[0]);
    t4Vector y = CatmullRom * t4Vector(c0[1], c1[1], c2[1], c3[1]);
    t4Vector z = CatmullRom * t4Vector(c0[2], c1[2], c2[2], c3[2]);
    mat.setXAxis(x);
    mat.setYAxis(y);
    mat.setZAxis(z);
    mat.setOffset(t4Vector(0.0f, 0.0f, 0.0f, 1.0f));
    mat.transpose();
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_FLEXRAILNODE_H */
