// Copied from SSX Tricky's decomp (ai/skelsequencelist.h): changed only to run in SSX Online (// ONLINE:).
#ifndef AI_SKELSEQUENCELIST_H
#define AI_SKELSEQUENCELIST_H

#include "ai/skelsequence.h"

namespace ssx::online::tricky::game {
class cBoarderSequence;

// The animation sequences of one layer of a rider. Descriptive names, but for remove, expire and clearExpireRules.
class tSkelSequenceList {
public:
    tSkelSequenceList() { init(); }
    // Makes every sequence of the list fade out.
    void fadeOutAll(int frames);
    // Turns every sequence of the list by an angle.
    void changeHeadingOffset(float delta);
    // Sets the mirror flag of every sequence of the list.
    void setIsFlipped(bool isFlipped);
    // The list's sequence with this id.
    cBoarderSequence* getSequence(int id);
    // Makes a sequence.
    cBoarderSequence* newSequence();
    void clearExpireRules();
    // Adds the sequence at the front of the list.
    void addHead(cSkelSequence* node);
    void remove(cSkelSequence* node);
    // Empties the list.
    void init();
    // Returns the sequence with this index.
    cSkelSequence* get(int index);
    // Returns the number of sequences in the list.
    int getCount();
    void expire(cSkelSequence* node);
    // Removes every sequence from the list.
    void clear();

    /* 0x00 */ cSkelSequence Head;
    /* 0x38 */ cSkelSequence Tail;
};

} // namespace ssx::online::tricky::game

#endif /* AI_SKELSEQUENCELIST_H */
