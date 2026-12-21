// Copied from SSX 3 (the decomp's src/object/objnode.h).
#ifndef OBJECT_OBJNODE_H
#define OBJECT_OBJNODE_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "common.h"

namespace ssx::online::ssx3::game {

class cBxReplayFrame;
struct t4Matrix;

// What kind of world object a node drives (names from the PSP build).
enum tObjNodeType {
    ATYPE_DEBOUNCE, ATYPE_ANIMOBJECT, ATYPE_ANIMDELTA, ATYPE_ANIMCOMBO, ATYPE_ANIMTEETER, ATYPE_FLEXBRIDGE,
    ATYPE_DEAD, ATYPE_COUNTER, ATYPE_BOOST, ATYPE_FENCE, ATYPE_FLAG, ATYPE_MESHANIM, ATYPE_TRICKTRIGGER,
    ATYPE_PARTICLE, ATYPE_FLOATING, ATYPE_CONVEYOR, ATYPE_HIDE, ATYPE_OBJECT, ATYPE_RAILMAN, ATYPE_RESTORE,
    ATYPE_FLOATRAIL, ATYPE_SPRINGRAIL, ATYPE_DEADFADE, kNumObjNodeType
};

// A node in an object bucket list. Size 0x10; the PS2 build has a word before Next that the PSP build
// doesn't. Virtual order from the retail cObjNode vtable (0x00491F00).
class cObjNode {
public:
    cObjNode() { Next = 0; Prev = 0; }
    cObjNode(const int id);

    virtual ~cObjNode();
    virtual void update();
    virtual void apply();
    virtual void render();
    virtual void renderModel(const t4Matrix* mat, int flags);
    virtual bool compare(cObjNode* node) const;
    virtual bool equal(cObjNode* node) const;
    virtual unsigned int getSortIndex() const;
    virtual bool hasParent() const;
    virtual bool isType(int type) const;
    virtual unsigned int getSectionId();

    /* 0x0 */ int Unknown0;
    /* 0x4 */ cObjNode* Next;
    /* 0x8 */ cObjNode* Prev;
    // vtable pointer at 0xC
};

// A node with a type and root-transform flags (cTypeObjNodeState). Size 0x14 (PSP 0x10). Virtual order from
// the retail cTypeObjNode vtable (0x00491E80): it adds one slot (14) to cObjNode's.
class cTypeObjNode : public cObjNode {
public:
    cTypeObjNode(const int id, tObjNodeType type);
    virtual ~cTypeObjNode();
    short getType() const { return ObjNodeType; }
    virtual void update();
    virtual void render();
    virtual bool isType(int type) const;
    virtual bool shouldRebound();

    void setRootTransformDirty() { Flags |= 1; }
    void resetRootTransformDirty() { Flags &= ~1; }
    static int getObjNodeCount(int type) { return ObjNodeCount[type]; } // PSP name
    bool isRootTransformDirty() const { return Flags & 1; } // PSP inline

    /* 0x10 */ short ObjNodeType; // 0x10-0x13 is the cTypeObjNodeState base
    /* 0x12 */ unsigned short Flags;

    static int ObjNodeCount[kNumObjNodeType];
};

// A node with a render sort index (cSortObjNodeState). Size 0x18 (PSP 0x14). Its retail vtable (0x00491E00)
// adds no slots.
class cSortObjNode : public cTypeObjNode {
public:
    cSortObjNode(const int id, tObjNodeType type);
    virtual ~cSortObjNode();
    // Sorts by ascending sort index.
    virtual bool compare(cObjNode* node) const { return SortIndex <= node->getSortIndex(); }
    virtual bool equal(cObjNode* node) const { return SortIndex == node->getSortIndex(); }
    virtual unsigned int getSortIndex() const { return SortIndex; }
    static void init()
    {
        ObjNodeSortIndex = 1;
        ObjNodeNoSortIndex = 1;
    }
    static unsigned int nextSortIndex() { return ObjNodeSortIndex++; }
    static unsigned int nextNoSortIndex() { return ObjNodeNoSortIndex++; }
    static unsigned int getStaticSortIndex() { return ObjNodeSortIndex; }        // PSP name
    static unsigned int getStaticNoSortIndex() { return ObjNodeNoSortIndex; }    // PSP name
    static void setStaticSortIndex(int index) { ObjNodeSortIndex = index; }      // PSP name
    static void setStaticNoSortIndex(int index) { ObjNodeNoSortIndex = index; }  // PSP name

    /* 0x14 */ unsigned int SortIndex; // the cSortObjNodeState base

    static unsigned int ObjNodeSortIndex;
    static unsigned int ObjNodeNoSortIndex;
};

// Keeps the objects in buckets. Each bucket has a main list (Head..Tail) and a list of nodes waiting
// to be added (AddHead..AddTail), each bounded by sentinel nodes. Size 0x8 (the PSP build adds an int Count).
class cBucketMan {
public:
    // One bucket. Size 0x44 (0x34 in the PSP build, whose cObjNode is smaller).
    struct tBucketHeader {
        /* 0x00 */ int Flags;
        /* 0x04 */ cObjNode Head;
        /* 0x14 */ cObjNode Tail;
        /* 0x24 */ cObjNode AddHead;
        /* 0x34 */ cObjNode AddTail;
    };

    cBucketMan();
    cObjNode* first(int bucket);
    cObjNode* next(cObjNode* node, const int bucket);
    cObjNode* addfirst(int bucket);
    cObjNode* addnext(cObjNode* node, const int bucket);
    cObjNode* last(int bucket);
    cObjNode* prev(cObjNode* node, const int bucket);
    void add(cObjNode* node, const int bucket);
    void purgeBucket(int bucket);
    void purgeBucket(int bucket, unsigned int sectionId);
    void mergeBucket(int bucket);
    void applyBucket(int bucket);
    void renderBucket(int bucket);
    void updateBucket(int bucket);
    void init(int numBuckets);
    void setsortflag(int bucket); // PSP name
    void remove(cObjNode* node);
    void unlink(cObjNode* node); // PSP name: remove, then clear the links
    void purge();

    /* 0x0 */ int NumBuckets;
    /* 0x4 */ tBucketHeader* Buckets;
};

// ONLINE: each race has its own (cSSXApp::Buckets), in place of the one gBucketMan.

// Inline bodies (their out-of-line copies are in inline/objnode_360700).
// Empty in the base class (slot name from the PSP vtable).
inline void cObjNode::update()
{
}

inline void cObjNode::apply() {}

// Empty in the base class (slot name from the PSP vtable).
inline void cObjNode::render()
{
}

inline void cObjNode::renderModel(const t4Matrix *, int) {}

inline bool cObjNode::compare(cObjNode* node) const
{
    return false;
}

inline bool cObjNode::equal(cObjNode* node) const
{
    return false;
}

inline unsigned int cObjNode::getSortIndex() const
{
    return 0;
}

inline bool cObjNode::hasParent() const
{
    return false;
}

inline bool cObjNode::isType(int type) const
{
    return false;
}

inline unsigned int cObjNode::getSectionId()
{
    return 0xFFFFFFFF;
}

// Empty in the base class (slot name from the PSP vtable).
inline void cTypeObjNode::update()
{
}

// Empty in the base class (slot name from the PSP vtable).
inline void cTypeObjNode::render()
{
}

inline bool cTypeObjNode::shouldRebound()
{
    return true;
}

inline bool cTypeObjNode::isType(int type) const
{
    return ObjNodeType == type;
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_OBJNODE_H */
