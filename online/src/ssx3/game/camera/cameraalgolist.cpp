// Copied from SSX 3 (the decomp's src/camera/cameraalgolist.cpp).
#include "common.h"
#include "camera/cameraalgolist.h"

namespace ssx::online::ssx3::game {

cCameraAlgoList::cCameraAlgoList()
{
    Head = 0;
    Length = 0;
}

cCameraAlgoList::~cCameraAlgoList()
{
    removeAll();
}

void cCameraAlgoList::insert(cCameraAlgorithm* algorithm, float blendTime, bool replace)
{
    algorithm->snapCurrent();
    cCameraAlgoListNode* node = new cCameraAlgoListNode(replace);
    node->Algorithm = algorithm;
    if (blendTime == 1.0f) {
        node->Weight = 1.0f;
    } else {
        node->Weight = 0.0f;
    }
    node->BlendRate = blendTime;
    if (Head) {
        Head->Prev = node;
    }
    node->Next = Head;
    Head = node;
    Length++;
}

cCameraAlgoListNode* cCameraAlgoList::remove(cCameraAlgoListNode* node)
{
    cCameraAlgoListNode* next = node->Next;
    if (node->Prev == 0) {
        Head = node->Next;
    } else {
        node->Prev->Next = node->Next;
    }
    if (node->Next) {
        node->Next->Prev = node->Prev;
    }
    delete node;
    Length--;
    return next;
}

void cCameraAlgoList::removeAll()
{
    cCameraAlgoListNode* node = begin();
    while (node) {
        cCameraAlgoListNode* next = node->getNext();
        delete node;
        node = next;
    }
    Length = 0;
    Head = 0;
}

} // namespace ssx::online::ssx3::game
