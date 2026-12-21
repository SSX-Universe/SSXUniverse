// Copied from SSX 3 (the decomp's src/object/objnode.cpp).
#include "common.h"
#include "outside.h"
#include "object/objnode.h"

namespace ssx::online::ssx3::game {

// The live node count of each type (this unit's .data).
int cTypeObjNode::ObjNodeCount[kNumObjNodeType] = { 0 };

// This unit's .sdata string literals (global char arrays in retail; decompiled code refers to some by their D_
// names, so they stay defined).
char D_004A4020[] = "Buckets";

cObjNode::cObjNode(const int id)
{
    SSXApp->Buckets->add(this, id);
}

// Used when a node is rebuilt from a replay; the base node reads nothing.
cObjNode::~cObjNode()
{
    SSXApp->Buckets->remove(this);
}

// Counts the nodes of each type.
cTypeObjNode::cTypeObjNode(const int id, tObjNodeType type) : cObjNode(id)
{
    ObjNodeType = type;
    Flags = 0;
    ObjNodeCount[ObjNodeType]++;
}

cTypeObjNode::~cTypeObjNode()
{
    ObjNodeCount[ObjNodeType]--;
}

// Dead nodes are numbered separately from the others.
cSortObjNode::cSortObjNode(const int id, tObjNodeType type) : cTypeObjNode(id, type)
{
    if (type == ATYPE_DEAD) {
        SortIndex = nextNoSortIndex();
    } else {
        SortIndex = nextSortIndex();
    }
}

cSortObjNode::~cSortObjNode()
{
}

// Saves the type and root-transform flags.
cBucketMan::cBucketMan()
{
    Buckets = 0;
    NumBuckets = 0;
}

void cBucketMan::init(int numBuckets)
{
    Buckets = new tBucketHeader[numBuckets];
    NumBuckets = numBuckets;
    for (int i = 0; i < NumBuckets; i++) {
        Buckets[i].Head.Next = &Buckets[i].Tail;
        Buckets[i].Head.Prev = 0;
        Buckets[i].Tail.Next = 0;
        Buckets[i].Tail.Prev = &Buckets[i].Head;
        Buckets[i].AddHead.Next = &Buckets[i].AddTail;
        Buckets[i].AddHead.Prev = 0;
        Buckets[i].AddTail.Next = 0;
        Buckets[i].AddTail.Prev = &Buckets[i].AddHead;
        Buckets[i].Flags = 0;
    }
}

void cBucketMan::purge()
{
    for (int i = 0; i < NumBuckets; i++) {
        purgeBucket(i);
    }
    delete[] Buckets;
    Buckets = 0;
    NumBuckets = 0;
}

// Links a node in at the front of the main list of a bucket, or of its waiting list while flag 1 is set.
void cBucketMan::add(cObjNode* node, const int bucket)
{
    if (Buckets[bucket].Flags & 1) {
        node->Next = Buckets[bucket].AddHead.Next;
        Buckets[bucket].AddHead.Next->Prev = node;
        node->Prev = &Buckets[bucket].AddHead;
        Buckets[bucket].AddHead.Next = node;
    } else {
        node->Next = Buckets[bucket].Head.Next;
        Buckets[bucket].Head.Next->Prev = node;
        node->Prev = &Buckets[bucket].Head;
        Buckets[bucket].Head.Next = node;
    }
}

// Moves the waiting nodes into the main list in sorted order; a node equal to one already there replaces it.
void cBucketMan::mergeBucket(int bucket)
{
    cObjNode* node = addfirst(bucket);
    while (node != 0) {
        cObjNode* waiting = addnext(node, bucket);
        node->Prev->Next = node->Next;
        node->Next->Prev = node->Prev;
        cObjNode* other;
        for (other = last(bucket); other != 0; other = prev(other, bucket)) {
            if (node->compare(other)) {
                if (node->equal(other)) {
                    node->Next = other->Next;
                    other->Next->Prev = node;
                    node->Prev = other->Prev;
                    other->Prev->Next = node;
                    other->Next = 0;
                    other->Prev = 0;
                    delete other;
                } else {
                    node->Next = other->Next;
                    other->Next->Prev = node;
                    node->Prev = other;
                    other->Next = node;
                }
                break;
            }
        }
        if (other == 0) {
            node->Next = Buckets[bucket].Head.Next;
            Buckets[bucket].Head.Next->Prev = node;
            node->Prev = &Buckets[bucket].Head;
            Buckets[bucket].Head.Next = node;
        }
        node = waiting;
    }
}

// Unlinks a node from its bucket list; nodes that aren't linked are left alone.
void cBucketMan::remove(cObjNode* node)
{
    if (node->Next != 0 && node->Prev != 0) {
        node->Prev->Next = node->Next;
        node->Next->Prev = node->Prev;
    }
}

void cBucketMan::unlink(cObjNode* node)
{
    remove(node);
    node->Next = 0;
    node->Prev = 0;
}

// Returns the first node in a bucket's main list, or 0 when the list is empty.
cObjNode* cBucketMan::first(int bucket)
{
    cObjNode* node = Buckets[bucket].Head.Next;

    if (node == &Buckets[bucket].Tail) {
        return 0;
    }
    return node;
}

// The last node of the bucket's main list, or 0 when it is empty.
cObjNode* cBucketMan::last(int bucket)
{
    cObjNode* node = Buckets[bucket].Tail.Prev;
    return node == &Buckets[bucket].Head ? 0 : node;
}

// The node after node in the bucket's main list, or 0 at the Tail sentinel.
cObjNode* cBucketMan::next(cObjNode* node, const int bucket)
{
    cObjNode* next = node->Next;
    return next == &Buckets[bucket].Tail ? 0 : next;
}

// The node before node in the bucket's main list, or 0 at the Head sentinel.
cObjNode* cBucketMan::prev(cObjNode* node, const int bucket)
{
    cObjNode* prev = node->Prev;
    return prev == &Buckets[bucket].Head ? 0 : prev;
}

// The first node waiting to be added to the bucket, or 0 when there is none.
cObjNode* cBucketMan::addfirst(int bucket)
{
    cObjNode* node = Buckets[bucket].AddHead.Next;
    if (node == &Buckets[bucket].AddTail) {
        return 0;
    }
    return node;
}

// The node after node in the bucket's add list, or 0 at the AddTail sentinel.
cObjNode* cBucketMan::addnext(cObjNode* node, const int bucket)
{
    cObjNode* next = node->Next;
    return next == &Buckets[bucket].AddTail ? 0 : next;
}

// Each node may remove itself while updating, so the next node is fetched first. Retail calls first()
// once more at the end and ignores the result.
void cBucketMan::updateBucket(int bucket)
{
    cObjNode* node = first(bucket);
    while (node) {
        cObjNode* nextNode = next(node, bucket);
        node->update();
        node = nextNode;
    }
    first(bucket);
}

void cBucketMan::applyBucket(int bucket)
{
    for (cObjNode* node = first(bucket); node; node = next(node, bucket)) {
        node->apply();
    }
}

void cBucketMan::renderBucket(int bucket)
{
    for (cObjNode* node = first(bucket); node; node = next(node, bucket)) {
        node->render();
    }
}

// Deletes every object in the bucket.
void cBucketMan::purgeBucket(int bucket)
{
    cObjNode* node = first(bucket);
    while (node) {
        cObjNode* nextNode = next(node, bucket);
        delete node;
        node = nextNode;
    }
}

// Deletes every object in the bucket that belongs to the section.
void cBucketMan::purgeBucket(int bucket, unsigned int sectionId)
{
    cObjNode* node = first(bucket);
    while (node) {
        cObjNode* nextNode = next(node, bucket);
        if (node->getSectionId() == sectionId) {
            delete node;
        }
        node = nextNode;
    }
}

void cBucketMan::setsortflag(int bucket)
{
    Buckets[bucket].Flags |= 1;
}

} // namespace ssx::online::ssx3::game
