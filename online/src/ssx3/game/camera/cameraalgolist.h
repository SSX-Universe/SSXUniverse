// Copied from SSX 3 (the decomp's src/camera/cameraalgolist.h).
#ifndef CAMERA_CAMERAALGOLIST_H
#define CAMERA_CAMERAALGOLIST_H

#include "common.h"
#include "camera/cameraalgorithms.h"

namespace ssx::online::ssx3::game {

// One algorithm in a camera algorithm list. Only the members used by decompiled code are declared.
class cCameraAlgoListNode {
public:
    cCameraAlgoListNode(bool deleteAlgorithmOnDestruction)
    {
        Prev = 0;
        Next = 0;
        Algorithm = 0;
        m_deleteAlgorithmOnDestruction = deleteAlgorithmOnDestruction;
    }
    ~cCameraAlgoListNode();
    cCameraAlgorithm* getAlgorithm() const { return Algorithm; }
    cCameraAlgoListNode* getNext() const { return Next; }

    /* 0x00 */ cCameraAlgorithm* Algorithm;
    /* 0x04 */ float Weight;
    /* 0x08 */ float BlendRate;
    /* 0x0C */ float SmoothWeight;
    /* 0x10 */ cCameraAlgoListNode* Prev;
    /* 0x14 */ cCameraAlgoListNode* Next;
    /* 0x18 */ bool m_deleteAlgorithmOnDestruction;
};

inline cCameraAlgoListNode::~cCameraAlgoListNode()
{
    if (Algorithm && m_deleteAlgorithmOnDestruction) {
        delete Algorithm;
    }
    Algorithm = 0;
    m_deleteAlgorithmOnDestruction = false;
}

// A linked list of camera algorithms. Size 0x8.
class cCameraAlgoList {
public:
    cCameraAlgoList();
    ~cCameraAlgoList();
    cCameraAlgoListNode* begin() const { return Head; }
    int length() const { return Length; }
    // Unlinks and deletes the node; returns the one after it.
    cCameraAlgoListNode* remove(cCameraAlgoListNode* node);
    void insert(cCameraAlgorithm* algorithm, float blendTime, bool replace);
    void removeAll();

    /* 0x0 */ cCameraAlgoListNode* Head;
    /* 0x4 */ int Length;
};

} // namespace ssx::online::ssx3::game

#endif /* CAMERA_CAMERAALGOLIST_H */
