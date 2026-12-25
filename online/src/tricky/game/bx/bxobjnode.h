// Copied from SSX Tricky's decomp (bx/bxobjnode.h): changed only to run in SSX Online (// ONLINE:).
#ifndef BX_BXOBJNODE_H
#define BX_BXOBJNODE_H

#include "common.h"
#include "replay/recordheader.h"

namespace ssx::online::tricky::game {
class cAnimObjectNode;
class cControllerNode;

// The types of object node: what a script's command asks for and what a replay frame stores. The type's name and the prefix are
// SSX 3's (its numbers differ), the names are the classes'. The ones with 0x100 are the animated objects.
enum tObjNodeType {
    ATYPE_ROLLER = 0,
    ATYPE_DEBOUNCE = 2,
    ATYPE_DEAD = 5,
    ATYPE_COUNTER = 6,
    ATYPE_BOOST = 7,
    ATYPE_TIMER = 8,
    ATYPE_RAIL = 9,
    ATYPE_UVSCROLL = 10,
    ATYPE_TEXFLIP = 11,
    ATYPE_FENCE = 12,
    ATYPE_FLAG = 13,
    ATYPE_CRACKED = 14,
    ATYPE_LAPBOOST = 15,
    ATYPE_RANDOMBOOST = 16,
    ATYPE_CROWDBOX = 17,
    ATYPE_ZBOOST = 18,
    ATYPE_UVSCROLLTEXFLIP = 19,
    ATYPE_MESHANIM = 20,
    ATYPE_TRICKTRIGGER = 21,
    ATYPE_PARTICLE = 22,
    ATYPE_MOVIE = 23,
    ATYPE_TUBEENDBOOST = 24,
    ATYPE_ANIMOBJECT = 0x100,
    ATYPE_ANIMDELTA = 0x101,
    ATYPE_ANIMCOMBO = 0x102,
    ATYPE_ANIMTEXFLIP = 0x103,
    ATYPE_CAMERA = 1000,
    ATYPE_SCRIPT = 1001,
    ATYPE_SPLINEPATH = 1002,
    ATYPE_EMITTER = 1003,
    ATYPE_COLLIDEEMITTER = 1004,
    ATYPE_RAILMAN = 1005,
    ATYPE_RESTORE = 1006,
    ATYPE_BOARDER = 1007,
};

// The saved state of a node with a type, written to the replay as one block. Size 0xC.
class cBxTypeObjNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ int ObjNodeType; // a tObjNodeType
};

// The saved state of a node with a render sort index. Size 0x10.
class cBxSortObjNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ unsigned int SortIndex;
    /* 0x0C */ unsigned int CreatedTick; // descriptive name: the tick of the AI in which the node was made, 0 without a game
};

// Something that is updated and drawn in each frame: a node of one of the buckets below (SSX 3's cObjNode). Size 0xC.
class cBxObjNode {
public:
    // ONLINE: a deleted node keeps its memory until the end of the step (object/courseplay.cpp).
    static void* operator new(size_t size);
    static void operator delete(void* memory);
    cBxObjNode()
    {
        Next = 0;
        Prev = 0;
    }
    cBxObjNode(const int bucket);
    virtual ~cBxObjNode();
    virtual void update() {}
    virtual void render() {}
    // Whether the node comes after another in a sorted bucket, and whether it takes the other's place.
    virtual bool compare(cBxObjNode* node) const { return false; }
    virtual bool equal(cBxObjNode* node) const { return false; }
    virtual unsigned int getSortIndex() const { return 0; }
    // Descriptive name: when the node was made, if it keeps that.
    virtual unsigned int getCreatedTick() { return 0; }

    /* 0x00 */ cBxObjNode* Next;
    /* 0x04 */ cBxObjNode* Prev;
    /* 0x08 */ // vtable pointer
};

// Descriptive names: the buckets of gBucketMan, after the nodes cGame puts there. They are updated and drawn in turn. 10 stays
// empty in a race.
enum tBucket {
    kBucket_Background = 0, // the sky and the terrain
    kBucket_Models = 1, // the course's models, the lens flares and the fog
    kBucket_Effects = 2, // particles, falling snow and videos, but also cAIWorld
    kBucket_Objects = 3, // the nodes that move the course's objects
    kBucket_Emitters = 4, // the particles that scripts start on the course's objects
    kBucket_PreAI = 5,
    kBucket_Lesson = 6,
    kBucket_AI = 7,
    kBucket_Riders = 8,
    kBucket_Cameras = 9,
    kBucket_PostAI = 11,
    kBucket_Overlays = 12,
    kBucket_Dead = 13, // the objects that are gone (cDeadNode)
    kNumBuckets = 14
};

// Keeps the nodes in buckets (SSX 3 name). A bucket has a main list and a list of nodes that wait to be sorted into it. The
// lists begin and end with a node that isn't used. Size 0x8.
class cBucketMan {
public:
    // One bucket. Size 0x34.
    struct tBucketHeader {
        // Descriptive name, a bit of Flags: the bucket is sorted, so new nodes wait until mergeBucket puts them in.
        enum { kSorted = 1 };

        /* 0x00 */ int Flags;
        /* 0x04 */ cBxObjNode Head;
        /* 0x10 */ cBxObjNode Tail;
        /* 0x1C */ cBxObjNode AddHead;
        /* 0x28 */ cBxObjNode AddTail;
    };

    cBucketMan();
    cBxObjNode* first(int bucket);
    cBxObjNode* next(cBxObjNode* node, const int bucket);
    cBxObjNode* addfirst(int bucket);
    cBxObjNode* addnext(cBxObjNode* node, const int bucket);
    cBxObjNode* last(int bucket);
    cBxObjNode* prev(cBxObjNode* node, const int bucket);
    void add(cBxObjNode* node, const int bucket);
    void purgeBucket(int bucket);
    void mergeBucket(int bucket);
    void renderBucket(int bucket);
    void updateBucket(int bucket);
    void init(int numBuckets);
    void setsortflag(int bucket);
    void remove(cBxObjNode* node);
    void unlink(cBxObjNode* node); // remove, and clears the node's links
    // Descriptive name: takes a node out of its bucket and adds it to another.
    void moveToBucket(cBxObjNode* node, int bucket);
    // Descriptive name: moves every node of one bucket to another.
    void moveBucket(int bucket, int fromBucket);
    // Descriptive name: deletes the oldest nodes until fewer than the limit are left. Nothing calls it.
    void limitBucket(int bucket, int limit);
    void purge();

    /* 0x0 */ int NumBuckets;
    /* 0x4 */ tBucketHeader* Buckets;
    cBxObjNode* Upcoming; // ONLINE: whose update is next, as the one before may delete it
};


// A node with a type. Size 0x18.
class cBxTypeObjNode : public cBxObjNode, public cBxTypeObjNodeState {
public:
    cBxTypeObjNode() {}
    cBxTypeObjNode(const int bucket, const int type);
    virtual ~cBxTypeObjNode() {}
    virtual void update() {}
    virtual void render() {}
    virtual int shouldRebound() { return ObjNodeType != 0; }

    bool isType(int type) { return ObjNodeType == type; }
    // Whether the type has ATYPE_ANIMOBJECT's bit.
    bool isAnimObject() { return (ObjNodeType >> 8) & 1; }
};

// A node with a number that it is sorted by: the base of the nodes that move the course's objects. Size 0x28.
class cBxSortObjNode : public cBxTypeObjNode, public cBxSortObjNodeState {
public:
    cBxSortObjNode(const int bucket, const int type);
    virtual ~cBxSortObjNode() {}
    virtual void update() {}
    virtual void render() {}
    virtual bool compare(cBxObjNode* node) const { return SortIndex <= node->getSortIndex(); }
    virtual bool equal(cBxObjNode* node) const { return SortIndex == node->getSortIndex(); }
    virtual unsigned int getSortIndex() const { return SortIndex; }
    virtual unsigned int getCreatedTick() { return CreatedTick; }

    static void init()
    {
        ObjNodeSortIndex = 1;
        ObjNodeNoSortIndex = 1;
    }
    static unsigned int nextSortIndex() { return ObjNodeSortIndex++; }
    static unsigned int nextNoSortIndex() { return ObjNodeNoSortIndex++; }

    // The next number of a node, and of a dead one (ATYPE_DEAD), which are numbered apart.
    static unsigned int ObjNodeSortIndex;
    static unsigned int ObjNodeNoSortIndex;
};


} // namespace ssx::online::tricky::game

#endif /* BX_BXOBJNODE_H */
