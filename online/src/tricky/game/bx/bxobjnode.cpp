// Copied from SSX Tricky's decomp (bx/bxobjnode.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "bx/bxobjnode.h"
#include "object/courseplay.h"

namespace ssx::online::tricky::game {
unsigned int cBxSortObjNode::ObjNodeSortIndex;
unsigned int cBxSortObjNode::ObjNodeNoSortIndex;

cBxObjNode::cBxObjNode(const int bucket)
{
    gBucketMan.add(this, bucket);
}

cBxObjNode::~cBxObjNode()
{
    gBucketMan.remove(this);
}

cBxTypeObjNode::cBxTypeObjNode(const int bucket, const int type) : cBxObjNode(bucket)
{
    ObjNodeType = type;
}

cBxSortObjNode::cBxSortObjNode(const int bucket, const int type) : cBxTypeObjNode(bucket, type)
{
    if (type == ATYPE_DEAD) {
        SortIndex = nextNoSortIndex();
    } else {
        SortIndex = nextSortIndex();
    }
    CreatedTick = 0;
}

cBucketMan::cBucketMan()
{
    Buckets = 0;
    NumBuckets = 0;
    Upcoming = 0;
}

void cBucketMan::init(int numBuckets)
{
    Buckets = new tBucketHeader[numBuckets];
    NumBuckets = numBuckets;
    for (int i = 0; i < NumBuckets; i++) {
        tBucketHeader* bucket = &Buckets[i];
        bucket->Head.Next = &bucket->Tail;
        bucket->Head.Prev = 0;
        bucket->Tail.Next = 0;
        bucket->Tail.Prev = &bucket->Head;
        bucket->AddHead.Next = &bucket->AddTail;
        bucket->AddHead.Prev = 0;
        bucket->AddTail.Next = 0;
        bucket->AddTail.Prev = &bucket->AddHead;
        bucket->Flags = 0;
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

// Links a node in at the front of the main list of a bucket, or of its waiting list if the bucket is sorted.
void cBucketMan::add(cBxObjNode* node, const int bucket)
{
    if (Buckets[bucket].Flags & tBucketHeader::kSorted) {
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
    cBxObjNode* node = addfirst(bucket);
    while (node != 0) {
        cBxObjNode* waiting = addnext(node, bucket);
        node->Prev->Next = node->Next;
        node->Next->Prev = node->Prev;
        // From the end back to the first node that it belongs behind.
        cBxObjNode* other;
        for (other = last(bucket); other != 0; other = prev(other, bucket)) {
            if (node->compare(other)) {
                if (node->equal(other)) {
                    // Takes the other's place.
                    node->Next = other->Next;
                    other->Next->Prev = node;
                    node->Prev = other->Prev;
                    other->Prev->Next = node;
                    other->Next = 0;
                    other->Prev = 0;
                    delete other;
                } else {
                    // Goes behind it.
                    node->Next = other->Next;
                    other->Next->Prev = node;
                    node->Prev = other;
                    other->Next = node;
                }
                break;
            }
        }
        // It belongs before all of them.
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
void cBucketMan::remove(cBxObjNode* node)
{
    if (node->Next != 0 && node->Prev != 0) {
        if (node == Upcoming) { // ONLINE
            Upcoming = node->Next->Next ? node->Next : 0;
        }
        node->Prev->Next = node->Next;
        node->Next->Prev = node->Prev;
    }
}

void cBucketMan::unlink(cBxObjNode* node)
{
    remove(node);
    node->Next = 0;
    node->Prev = 0;
}

void cBucketMan::moveToBucket(cBxObjNode* node, int bucket)
{
    remove(node);
    add(node, bucket);
}

// Moves every node of fromBucket to bucket, and sorts them in if the bucket is sorted.
void cBucketMan::moveBucket(int bucket, int fromBucket)
{
    cBxObjNode* node = first(fromBucket);
    while (node != 0) {
        cBxObjNode* nextNode = next(node, fromBucket);
        remove(node);
        add(node, bucket);
        node = nextNode;
    }
    if (Buckets[bucket].Flags & tBucketHeader::kSorted) {
        mergeBucket(bucket);
    }
}

// The first node of a bucket, or 0 if it's empty.
cBxObjNode* cBucketMan::first(int bucket)
{
    cBxObjNode* node = Buckets[bucket].Head.Next;

    if (node == &Buckets[bucket].Tail) {
        return 0;
    }
    return node;
}

cBxObjNode* cBucketMan::last(int bucket)
{
    cBxObjNode* node = Buckets[bucket].Tail.Prev;
    return node == &Buckets[bucket].Head ? 0 : node;
}

cBxObjNode* cBucketMan::next(cBxObjNode* node, const int bucket)
{
    cBxObjNode* following = node->Next;
    return following == &Buckets[bucket].Tail ? 0 : following;
}

cBxObjNode* cBucketMan::prev(cBxObjNode* node, const int bucket)
{
    cBxObjNode* preceding = node->Prev;
    return preceding == &Buckets[bucket].Head ? 0 : preceding;
}

cBxObjNode* cBucketMan::addfirst(int bucket)
{
    cBxObjNode* node = Buckets[bucket].AddHead.Next;
    if (node == &Buckets[bucket].AddTail) {
        return 0;
    }
    return node;
}

cBxObjNode* cBucketMan::addnext(cBxObjNode* node, const int bucket)
{
    cBxObjNode* following = node->Next;
    return following == &Buckets[bucket].AddTail ? 0 : following;
}

// A node may delete itself in update, so the next one is taken first.
void cBucketMan::updateBucket(int bucket)
{
    for (cBxObjNode* node = first(bucket); node; node = Upcoming) { // ONLINE: Upcoming
        Upcoming = next(node, bucket);
        node->update();
    }
    Upcoming = 0;
}

void cBucketMan::renderBucket(int bucket)
{
    for (cBxObjNode* node = first(bucket); node; node = next(node, bucket)) {
        node->render();
    }
}

void cBucketMan::purgeBucket(int bucket)
{
    cBxObjNode* node = first(bucket);
    while (node) {
        cBxObjNode* nextNode = next(node, bucket);
        delete node;
        node = nextNode;
    }
}

void cBucketMan::setsortflag(int bucket)
{
    Buckets[bucket].Flags |= tBucketHeader::kSorted;
}

void cBucketMan::limitBucket(int bucket, int limit)
{
    int numNodes;
    do {
        numNodes = 0;
        cBxObjNode* oldest = first(bucket);
        for (cBxObjNode* node = oldest; node != 0; node = next(node, bucket)) {
            numNodes++;
            unsigned int createdTick = node->getCreatedTick();
            unsigned int oldestTick = oldest->getCreatedTick();
            if (createdTick <= oldestTick) {
                oldest = node;
            }
        }
        if (numNodes < limit) {
            return;
        }
        delete oldest;
        numNodes--;
    } while (numNodes >= limit);
}

// The default constructor: defined inline in bxobjnode.h, written here because the class has its vtable here.

// The compiler writes these two from gamevecdelete.h and gamedelete.h.

} // namespace ssx::online::tricky::game
