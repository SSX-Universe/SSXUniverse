// Copied from SSX 3 (the decomp's src/intersect/aifwddiff.h).
#ifndef INTERSECT_AIFWDDIFF_H
#define INTERSECT_AIFWDDIFF_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

// One cell of the AI's forward-difference cache (PSP layout). Size 0x40.
struct tAIFwdInfo {
    /* 0x00 */ t4Vector mNorm0;
    /* 0x10 */ t4Vector mNorm1;
    /* 0x20 */ t4Vector mMin;
    /* 0x30 */ t4Vector mMax;
};

// A patch's cached forward differences (PSP layout). Size 0x1CD0.
struct tAIFwdDiff {
    tAIFwdDiff();

    /* 0x0000 */ unsigned int mKey;
    /* 0x0004 */ tAIFwdDiff* mNext;
    /* 0x0008 */ tAIFwdDiff* mPrev;
    /* 0x000C */ tAIFwdDiff* mHashLink;
    /* 0x0010 */ t4Vector mVertex[10][10];
    /* 0x0650 */ tAIFwdInfo mInfo[9][9];
    /* 0x1A90 */ tAIFwdInfo mLowInfo[3][3];
};

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_AIFWDDIFF_H */
