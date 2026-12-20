// Copied from SSX 3 (the decomp's src/ui/uidef.cpp).
#include "fe/hudworld.h"
#include "ui/uimenu.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

// A sentinel (a list's start/end node) links back to itself.
bool cListNode::isSentinel()
{
    return next() == this || prev() == this;
}

// Unlinks the node from its neighbours and leaves it pointing at itself. A neighbour that was linked to this
// node as its own end becomes self-linked on that side.
void cListNode::removeFromList()
{
    cListNode* prevNode = prev();
    cListNode* nextNode = next();
    if (prevNode && prevNode != this) {
        if (nextNode == this) {
            prevNode->setNext(prevNode);
        } else {
            prevNode->setNext(nextNode);
        }
    }
    if (nextNode && nextNode != this) {
        if (prevNode == this) {
            nextNode->setPrev(nextNode);
        } else {
            nextNode->setPrev(prevNode);
        }
    }
    setNext(this);
    setPrev(this);
}

void* cListNode::traverseFlat(cListOperator* op)
{
    return op->onListNode(this);
}

void* cListNode::traverseRecurse(cListOperator* op)
{
    return op->onListNode(this);
}

cList::cList()
{
    clear();
}

cListNode* cList::first()
{
    cListNode* node = mStart.mpNext;
    if (node->next() == node)
    {
        return 0;
    }
    return node;
}

// The last node, or 0 if the list is empty (the mirror of first()).
cListNode* cList::last()
{
    cListNode* node = mEnd.mpPrev;
    if (node->prev() == node)
    {
        return 0;
    }
    return node;
}

// The node at a position in the list, or 0 if the list is shorter.
cListNode* cList::getByIndex(int index)
{
    cListNode* node = first();
    while (index > 0) {
        if (node == 0) {
            return 0;
        }
        if (node->isSentinel()) {
            break;
        }
        node = node->next();
        index--;
    }
    if (node != 0 && !node->isSentinel()) {
        return node;
    }
    return 0;
}

// Always returns 0. Nothing in retail calls it or points to it.
cListNode* cList::getByID(int id)
{
    return 0;
}

void cList::addToFront(cListNode* node)
{
    cListNode* next = mStart.mpNext;
    node->mpNext = next;
    node->mpPrev = next->mpPrev;
    next->mpPrev = node;
    mStart.mpNext = node;
}

void cList::addToEnd(cListNode* node)
{
    cListNode* prev = mEnd.mpPrev;
    node->mpPrev = prev;
    node->mpNext = prev->mpNext;
    prev->mpNext = node;
    mEnd.mpPrev = node;
}

void cList::clear()
{
    mStart.mpPrev = &mStart;
    mStart.mpNext = &mEnd;
    mEnd.mpPrev = &mStart;
    mEnd.mpNext = &mEnd;
}

// Deletes every node, then empties the list.
void cList::destroyList()
{
    cListNode* node = mStart.next();
    while (node->next() != node) {
        cListNode* next = node->next();
        delete node;
        node = next;
    }
    clear();
}

int cList::size()
{
    int count = 0;
    for (cListNode* node = mStart.next(); node->next() != node; node = node->next()) {
        count++;
    }
    return count;
}

// Visits the nodes until one returns a result. The next node is read first, so a node may remove itself.
void* cList::traverseFlat(cListOperator* op)
{
    cListNode* node = mStart.next();
    while (node->next() != node) {
        cListNode* nextNode = node->next();
        void* result = node->traverseFlat(op);
        if (result) {
            return result;
        }
        node = nextNode;
    }
    return 0;
}

void* cList::traverseRecurse(cListOperator* op)
{
    cListNode* node = mStart.next();
    while (node->next() != node) {
        cListNode* nextNode = node->next();
        void* result = node->traverseRecurse(op);
        if (result) {
            return result;
        }
        node = nextNode;
    }
    return 0;
}

} // namespace ssx::online::ssx3::game
