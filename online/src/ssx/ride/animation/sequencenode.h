// Copied from SSX (2000)'s decomp (animation/sequencenode.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_ANIMATION_SEQUENCENODE_H
#define RIDE1_ANIMATION_SEQUENCENODE_H

#include "riding.h"

namespace ssx::online::ssx1::ride {
// A sequence or a list of them as a link of the ring they make (descriptive names): the functions at the end of
// animation/animblend, which are called on the object itself. The list ends in a sentinel held by its owner.
struct tSequenceNode {
    void resetNode(tSequenceNode* node);
    void removeNode(tSequenceNode* node);
    void removeAll();
    void func_001EAAE0(); // this and the next are empty, and nothing calls them
    void func_001EAAE8();
    void insertBefore(tSequenceNode* node);
    void initList();
    tSequenceNode* getNode(int index);
    int getCount();
    void setPrev(tSequenceNode* node);
    void setNext(tSequenceNode* node);
    tSequenceNode* getPrev();
    tSequenceNode* getNext();
    void unlink();
    void linkBefore(tSequenceNode* node);
    char Skipped00[0x28]; // the members of cBoarderSequence (animation/animbank.h), here and below
    int IsPlaying;
    int Skipped2C;
    tSequenceNode* Next; // 0x30
    tSequenceNode* Prev; // 0x34
    char Skipped38[0x19C];
    char Sentinel[0x38]; // 0x1D4
    tSequenceNode* end() { return ps2_ptr_cast<tSequenceNode*>(Sentinel); }
};
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_ANIMATION_SEQUENCENODE_H */
