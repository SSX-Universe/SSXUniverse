// Copied from SSX 3 (the decomp's src/object/instancenode.h).
#ifndef OBJECT_INSTANCENODE_H
#define OBJECT_INSTANCENODE_H

#include "common.h"
#include "wscript/wscriptnulltype.h"
#include "vector.h"
#include "wscript/wscriptman.h"
#include "object/objnode.h"

namespace ssx::online::ssx3::game {

class cInstanceNode;
class cBeing;
class cWorldIntersectType;
struct tCollideInfo;
struct tIntersectInfo;

// A placed world instance. The PS2 record is laid out differently from the PSP one (m_pActiveNode is at
// 0x98 there). Only the members used by decompiled code are declared.
struct tPolyModelList;

// A collision model (PSP names; the PSP leaves the last three members unnamed).
struct tSphTreeInfo;
struct tSphTreeList;

struct tCollideModelRecord {
    /* 0x0 */ unsigned short m_usMethod; // 1 polygon meshes, 3 sphere trees
    /* 0x2 */ unsigned short m_usNumMesh;
    // The meshes' data: an offset from the record until the chunk is resolved.
    union {
        /* 0x4 */ int Unknown4Offset;
        /* 0x4 */ ps2::ptr32<unsigned char> Unknown4;
    };
    // Which one depends on the collision method (the PSP debug info leaves the member unnamed).
    union {
        /* 0x8 */ ps2::ptr32<tPolyModelList> m_pPolyModelList;
        /* 0x8 */ ps2::ptr32<tSphTreeInfo> m_pSphTreeInfo;
        /* 0x8 */ ps2::ptr32<tSphTreeList> m_pSphTreeList;
        /* 0x8 */ int Unknown8Offset;
    };
    // The array the list at 0x8 points at (mesh pointers or sphere trees); an offset until resolved.
    union {
        /* 0xC */ int UnknownCOffset;
        /* 0xC */ ps2::ptr32<void> UnknownC;
    };
};

struct tMeshCollideRecord;

// An instance's collision record (PSP layout). Size 0x10, followed by one tMeshCollideRecord per mesh.
struct tCollideRecord {
    tCollideRecord() { InstanceScriptId.m_ID = 0xFFFFFFFF; }

    // The settings of mesh number mesh (PSP name). Defined in world/chunkresolve.h.
    inline const tMeshCollideRecord& meshCollide(int mesh) const;

    /* 0x0 */ int Method;
    /* 0x4 */ int InitFlags;
    /* 0x8 */ tResourceID InstanceScriptId;
    /* 0xC */ ps2::ptr32<tCollideModelRecord> CollideModel;
};

// A model record. Only the members used by decompiled code are declared. The two references are offsets from
// the start of the record until resolved.
struct tModelRecord {
    /* 0x0 */ tResourceID m_RID;
    /* 0x4 */ int m_iNumMeshes;
    /* 0x8 */ int m_MeshHeirarchy;
    /* 0xC */ int m_MaterialBlock;
    /* 0x10 */ int m_iFlags; // PSP name (0x18 there); bit 1 a reflection map, bit 3 a decal layer (cPS2GraphicsMan::RenderModel)
    /* 0x14 */ float m_fAnimTime; // the length of the model's animation (PSP 0x1C)
    /* 0x18 */ t3Vector m_fvVertexScale; // PSP name; the packed vertex positions are scaled by it / 32767
    /* 0x24 */ int m_iPacketData; // the model's DMA chains; an offset from the record until resolved
};

struct tInstanceAudio;

struct tInstanceRecord {
    /* 0x0 */ char m_iIntersect[0x8]; // PSP name and place (int[2] there)
    /* 0x8 */ int m_iFlags;
    /* 0xC */ ps2::ptr32<cInstanceNode> m_pActiveNode;
    /* 0x10 */ t4Matrix m_fmTransform;
    /* 0x50 */ t4Vector m_fvBSphere; // the bounding sphere (PSP name)
    /* 0x60 */ t3Vector m_fvMin;
    /* 0x6C */ t3Vector m_fvMax;
    /* 0x78 */ tResourceID m_RID;
    // 0x7C-0x7F are reset to 0, 0xFF and -1 when the instance manager creates its records.
    /* 0x7C */ unsigned char Unknown7C;
    /* 0x7D */ unsigned char Unknown7D;
    /* 0x7E */ short Unknown7E;
    // The model's resource ID in the file; a pointer once the chunk is resolved.
    union {
        /* 0x80 */ ps2::ptr32<tModelRecord> m_pModel;
        /* 0x80 */ _tResourceID m_ModelID;
    };
    /* 0x84 */ float m_fScale; // PSP 0xC
    /* 0x88 */ ps2::ptr32<tCollideRecord> m_pCollideRecord; // PSP 0x9C
    /* 0x8C */ ps2::ptr32<tInstanceAudio> m_pInstanceAudio; // PSP 0xA0
    /* 0x90 */ char m_sLightCacheID[0x2];
    /* 0x92 */ unsigned short m_sRenderFlags; // the high byte indexes cAvalanche::m_nodeList
    /* 0x94 */ int m_MaterialBlock; // PSP 0xA8, the model's material block
    /* 0x98 */ int m_iPacketData; // the instance's DMA chains; an offset from the record until resolved
    /* 0x9C */ char Unknown9C[0x4]; // size of the record is 0xA0
};

// The free list threads through the first word of each unused instance record.
struct tInstanceList {
    /* 0x0 */ tInstanceList* Next;
};

// One entry of the instance manager's array. Size 0xB0: a tInstanceRecord plus 0x10 unknown bytes.
struct tInstanceManRecord {
    tInstanceManRecord()
    {
        Record.m_RID.m_ID = 0xFFFFFFFF;
        Record.Unknown7C = 0;
        Record.Unknown7D = 0xFF;
        Record.Unknown7E = -1;
    }

    tInstanceRecord Record;
    char UnknownA0[0x10];
};

// Owns the array of placed world instances. Size 0x10.
class cInstanceMan {
public:
    cInstanceMan(int instanceSectionId, int numInstances);
    ~cInstanceMan();
    void copyInstance(tInstanceRecord* dst, tInstanceRecord* src);
    void freeInstance(tInstanceRecord* instance);
    tInstanceRecord* allocInstance();
    tInstanceRecord* allocInstance(tResourceID id);
    // Unnamed (docs/unnamed_symbols.md): readReplayInstance tries it before the world's own instances.
    tInstanceRecord* getInstanceRecord(tResourceID id);

    /* 0x0 */ unsigned int InstanceSectionId;
    /* 0x4 */ int NumInstances;
    /* 0x8 */ tInstanceList* FreeInstances;
    /* 0xC */ tInstanceManRecord* Instances;
};

// A node that drives a placed world instance. Size 0x1C (PSP 0x18). Virtual order from the retail vtable
// (0x00491C80, 46 slots): slots 15-46 are its new virtuals, in the PSP declaration order (names and
// signatures from the PSP build); cMoveNode overrides exactly the PSP overrides among them.
class cInstanceNode : public cSortObjNode {
public:
    cInstanceNode(const int id, tObjNodeType type, tInstanceRecord* instance);
    virtual ~cInstanceNode();
    tInstanceRecord* getInstance(); // PSP name
    virtual unsigned int getSectionId(); // cObjNode slot 11
    virtual void update();              // cObjNode slot 2

    void setActiveNode(tInstanceRecord* instance);
    void clearActiveNode(tInstanceRecord* instance);
    void runInitScript();
    static bool hasAnimationChannels(const tInstanceRecord* instance);
    bool runExpireScript();
    bool runOnLoseFocusScript();
    void runCollideScript(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being);
    void getBoundBoxInfo(tBoundBox& box, float& radius) const;
    static void buildMeshMat(const tInstanceRecord* instance, int mesh, t4Matrix& transform);

    virtual bool updateNode();
    virtual bool isMoveNode();
    virtual bool isComplete();
    virtual void throwMe(const t4Vector& velocity);
    virtual void* getNodeState();
    virtual bool hasFocusCount() const;
    virtual int incFocusCount(tInstanceRecord* instance);
    virtual int decFocusCount(tInstanceRecord* instance);
    virtual int getFocusCount() const;
    virtual const t4Matrix* getRootTransform();
    virtual const t4Matrix* getRootTransform(tInstanceRecord* instance);
    virtual bool hasAnimMats() const;
    virtual const t4Matrix* getAnimMats();
    virtual const t4Matrix* getInstAnimMats(tInstanceRecord* instance);
    virtual const t4Matrix* getAnimMat(int index);
    virtual float getAnimFrame() const;
    virtual int getAnimDir() const;
    virtual int frameUpdateEvent(float frame);
    virtual void makeAnimMats(const t4Matrix* root, t4Matrix* mats);
    virtual void expire(const bool runScript);
    virtual void loseFocus();
    void makeThisDead();
    virtual void signal(int signal, float value);
    virtual void makeActive();
    virtual bool hasIntersect() const;
    virtual int intersect(cWorldIntersectType& type, tIntersectInfo* info, int mesh, int flags);
    virtual void onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being);
    virtual void setDebounce(float time);
    virtual void updateIntersectInfo(tIntersectInfo& info);
    virtual void applyForce(const tIntersectInfo& info, const t4Vector& force);
    virtual bool hasBoundBox();
    virtual const tBoundBox* getBoundBox() const;
    virtual bool isFlexRail() const;

    /* 0x18 */ tInstanceRecord* Instance;
};

// The node of an instance that has died (type ATYPE_DEAD). Size 0x1C.
class cDeadNode : public cInstanceNode {
public:
    virtual ~cDeadNode();
    cDeadNode(tInstanceRecord* instance);
    void expire(const bool runScript); // July 17 names (empty in retail)
    void loseFocus();
    void signal(int signal, float value);
};

// Hides an instance (type ATYPE_HIDE). Size 0x1C.
class cHideNode : public cInstanceNode {
public:
    cHideNode(tInstanceRecord* instance);
    virtual ~cHideNode();
    virtual void expire(const bool runScript); // empty in retail
    virtual void loseFocus();
    virtual void signal(int signal, float value);
    virtual void onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being);
};

// Restores an instance that was hidden (PSP name). Size 0x1C.
class cRestoreNode : public cInstanceNode {
public:
    cRestoreNode(tInstanceRecord* instance);
    virtual ~cRestoreNode();
    void expire(const bool runScript); // PSP vtable slot (empty on the PS2)
    void signal(int signal, float value); // PSP vtable slot (empty on the PS2)
};

// What to do with an instance when it dies (PSP layout). Size 0xC.
struct tMakeDeadData {
    tMakeDeadData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeDeadData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = 0;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Type;
    /* 0x08 */ WScriptNullType Null;
};

// An instance that fades out after dying. Only the members used by decompiled code are declared.
class cDeadFadeNode : public cInstanceNode {
public:
    cDeadFadeNode(const int id, tInstanceRecord* instance, struct tMakeDeadFadeData* data, cInstanceNode* oldNode);
    virtual ~cDeadFadeNode();
    virtual void signal(int signal, float value);

    virtual void loseFocus();
    void update();
    virtual void render();

    /* 0x1C */ tMakeDeadData Data;
    /* 0x28 */ float Fade; // PSP 0x24
    /* 0x2C */ float FadeRate;
    /* 0x30 */ float Dist;
    /* 0x34 */ float DistRate;
    /* 0x38 */ t4Matrix* AnimMats;
};

// Gives the instance a node of the given type, replacing its current one unless that one stays. Returns -1
// for a new node, 1 when the current node stays and 0 when it was only destroyed.
int checkActiveNode(cInstanceNode* node, int type, void* data);

// Inline bodies (their out-of-line copies are in inline/instancenode_360A28).
inline cDeadNode::~cDeadNode()
{
}

inline void cDeadNode::expire(const bool runScript) {}

inline void cDeadNode::loseFocus() {}

inline void cDeadNode::signal(int signal, float value) {}

inline void cDeadFadeNode::signal(int signal, float value)
{
}

inline cHideNode::~cHideNode()
{
}

inline void cHideNode::expire(const bool runScript)
{
}

inline void cHideNode::loseFocus()
{
}

inline void cHideNode::signal(int signal, float value)
{
}

inline void cHideNode::onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being)
{
}

inline cRestoreNode::~cRestoreNode()
{
}

inline void cRestoreNode::expire(const bool runScript) {}

inline void cRestoreNode::signal(int signal, float value) {}

// Inline bodies (their out-of-line copies are in inline/instancenode_3608E8).
inline void cInstanceNode::update()
{
    updateNode();
}

inline bool cInstanceNode::updateNode()
{
    return true;
}

inline bool cInstanceNode::isMoveNode()
{
    return false;
}

inline unsigned int cInstanceNode::getSectionId()
{
    return Instance->m_RID.m_Section;
}

inline bool cInstanceNode::isComplete()
{
    return true;
}

// Empty in the base class (slot name from the PSP vtable).
inline void cInstanceNode::throwMe(const t4Vector& velocity)
{
}

inline void* cInstanceNode::getNodeState()
{
    return 0;
}

inline bool cInstanceNode::hasFocusCount() const
{
    return false;
}

inline int cInstanceNode::incFocusCount(tInstanceRecord* instance)
{
    return 0;
}

inline int cInstanceNode::decFocusCount(tInstanceRecord* instance)
{
    return 0;
}

inline int cInstanceNode::getFocusCount() const
{
    return 0;
}

inline tInstanceRecord* cInstanceNode::getInstance()
{
    return Instance;
}

inline const t4Matrix* cInstanceNode::getRootTransform()
{
    return &Instance->m_fmTransform;
}

// Ignores its argument: always the node's own instance.
inline const t4Matrix* cInstanceNode::getRootTransform(tInstanceRecord* instance)
{
    return &Instance->m_fmTransform;
}

inline bool cInstanceNode::hasAnimMats() const
{
    return false;
}

inline const t4Matrix* cInstanceNode::getAnimMats()
{
    return 0;
}

inline const t4Matrix* cInstanceNode::getInstAnimMats(tInstanceRecord* instance)
{
    return 0;
}

inline const t4Matrix* cInstanceNode::getAnimMat(int index)
{
    return 0;
}

inline float cInstanceNode::getAnimFrame() const
{
    return 0.0f;
}

inline int cInstanceNode::getAnimDir() const
{
    return 0;
}

inline int cInstanceNode::frameUpdateEvent(float frame)
{
    return 0;
}

// Empty in the base class (slot name from the PSP vtable).
inline void cInstanceNode::signal(int signal, float value)
{
}

// Empty in the base class (slot name from the PSP vtable).
inline void cInstanceNode::makeActive()
{
}

inline bool cInstanceNode::hasIntersect() const
{
    return false;
}

inline int cInstanceNode::intersect(cWorldIntersectType& type, tIntersectInfo* info, int mesh, int flags)
{
    return 0;
}

// Empty in the base class (slot name from the PSP vtable).
inline void cInstanceNode::onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being)
{
}

// Empty in the base class (slot name from the PSP vtable).
inline void cInstanceNode::setDebounce(float time)
{
}

// Empty in the base class (slot name from the PSP vtable).
inline void cInstanceNode::updateIntersectInfo(tIntersectInfo& info)
{
}

// Empty in the base class (slot name from the PSP vtable).
inline void cInstanceNode::applyForce(const tIntersectInfo& info, const t4Vector& force)
{
}

inline bool cInstanceNode::hasBoundBox()
{
    return false;
}

inline const tBoundBox* cInstanceNode::getBoundBox() const
{
    return 0;
}

inline bool cInstanceNode::isFlexRail() const
{
    return false;
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_INSTANCENODE_H */
