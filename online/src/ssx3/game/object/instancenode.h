// Copied from SSX 3 (the decomp's src/object/instancenode.h).
#ifndef OBJECT_INSTANCENODE_H
#define OBJECT_INSTANCENODE_H

#include "common.h"
#include "wscript/wscriptnulltype.h"
#include "vector.h"
#include "outside.h"
#include "object/objnode.h"
#include "object/worldrecords.h"

namespace ssx::online::ssx3::game {

class cInstanceNode;
class cWorldIntersectType;
struct tCollideInfo;
struct tIntersectInfo;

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
    void runCollideScript(const tCollideInfo* collide, const tIntersectInfo* intersect, cRider* being);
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
    virtual void onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cRider* being);
    virtual void setDebounce(float time);
    virtual void updateIntersectInfo(tIntersectInfo& info);
    virtual void applyForce(const tIntersectInfo& info, const t4Vector& force);
    virtual bool hasBoundBox();
    virtual const tBoundBox* getBoundBox() const;
    virtual bool isFlexRail() const;

    // ONLINE: in place of drawing it: where each of its meshes is and how much of it is left to see. False for nowhere.
    virtual bool pose(t4Matrix* mats, float& fade);

    /* 0x18 */ tInstanceRecord* Instance;
};

// The node of an instance that has died (type ATYPE_DEAD). Size 0x1C.
class cDeadNode : public cInstanceNode {
public:
    virtual bool pose(t4Matrix*, float&) { return false; } // ONLINE: nothing is drawn of it
    virtual ~cDeadNode();
    cDeadNode(tInstanceRecord* instance);
    void expire(const bool runScript); // July 17 names (empty in retail)
    void loseFocus();
    void signal(int signal, float value);
};

// Hides an instance (type ATYPE_HIDE). Size 0x1C.
class cHideNode : public cInstanceNode {
public:
    virtual bool pose(t4Matrix*, float&) { return false; } // ONLINE: nothing is drawn of it
    cHideNode(tInstanceRecord* instance);
    virtual ~cHideNode();
    virtual void expire(const bool runScript); // empty in retail
    virtual void loseFocus();
    virtual void signal(int signal, float value);
    virtual void onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cRider* being);
};

// Restores an instance that was hidden (PSP name). Size 0x1C.
class cRestoreNode : public cInstanceNode {
public:
    virtual bool pose(t4Matrix*, float&) { return false; } // ONLINE: nothing is drawn of it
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

    virtual bool pose(t4Matrix* mats, float& fade);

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

inline void cHideNode::onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cRider* being)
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
inline void cInstanceNode::onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cRider* being)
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
