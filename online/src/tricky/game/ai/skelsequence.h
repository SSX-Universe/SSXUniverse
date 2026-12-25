// Copied from SSX Tricky's decomp (ai/skelsequence.h): changed only to run in SSX Online (// ONLINE:).
#ifndef AI_SKELSEQUENCE_H
#define AI_SKELSEQUENCE_H

#include "common.h"

namespace ssx::online::tricky::game {
class cSkelSequenceState {
public:
    /* 0x08 */ float Weight;
    /* 0x0C */ float FadeSpeed;
    /* 0x10 */ float FrameRateFactor;
    /* 0x14 */ float HeadingOffset;
    /* 0x18 */ unsigned int GraftingMask;
    /* 0x1C */ char Unknown1C; // only set to 0
    /* 0x20 */ int IsLooping;
    /* 0x24 */ int HasExpired;
    /* 0x28 */ int Unknown28; // 1 once startSequence has set the sequence up; nothing reads it
};

class cSkelSequence : public cSkelSequenceState {
public:
    cSkelSequence() { clear(); }
    virtual void destroy();
    virtual void clear();
    virtual void update();
    virtual ~cSkelSequence() {} // ONLINE: destroy deletes through this class
    // Descriptive name: Sets the next sequence.
    void setNext(cSkelSequence* node);
    // Descriptive name: Sets the previous sequence.
    void setPrevious(cSkelSequence* node);
    // Descriptive name: Returns the next sequence.
    cSkelSequence* getNext();
    // Descriptive name: Returns the previous sequence.
    cSkelSequence* getPrevious();
    // Descriptive name: Takes the sequence out of its list.
    void unlink();
    // Descriptive name: Puts the sequence into a list after another one.
    void insertAfter(cSkelSequence* node);

    /* 0x2C */ cSkelSequence* Previous;
    /* 0x30 */ cSkelSequence* Next;
};

} // namespace ssx::online::tricky::game

#endif
