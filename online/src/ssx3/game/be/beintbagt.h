// Copied from SSX 3 (the decomp's src/be/beintbagt.h).
#ifndef BE_BEINTBAGT_H
#define BE_BEINTBAGT_H

#include "common.h"
#include "outside.h"
#include "ai/ridermetrix.h"
#include "ai/rideranim.h"

namespace ssx::online::ssx3::game {

// One variant of a grab's uber tricks.
struct tBEUber {
    /* 0x0 */ unsigned short Anim;      // a tAIAnimID
    /* 0x2 */ unsigned short CycleAnim; // a tAIAnimID
    /* 0x4 */ unsigned short Name;      // an eTrickNameGrab
    /* 0x6 */ unsigned short Cost;      // the price shown on the uber trick screen
};

// One entry per grab slot (seven in the PSP build, which has a second table for the other stance). Only the
// animations are known.
struct tBEGrabDB {
    /* 0x00 */ unsigned short Anim; // a tAIAnimID
    /* 0x02 */ unsigned short Unknown02;
    /* 0x04 */ unsigned short Unknown04;
    /* 0x06 */ unsigned short TweakAnim; // a tAIAnimID
    /* 0x08 */ unsigned short Unknown08;
    /* 0x0A */ unsigned short Unknown0A;
    /* 0x0C */ unsigned short numUbers;
    /* 0x0E */ unsigned short Unknown0E;
    /* 0x10 */ tBEUber* UberVars;
};
// The grab table (name from a July 17 assert, "kGrabDB[i].numUbers < 8 * sizeof(ubers[i].canBuyMask)").
extern const tBEGrabDB kGrabDB[];

// Back-end interface to the BAGT trick tables. Only the members decompiled so far are declared.
class cBEBAGTInterface : public cBEInterface {
public:
    static cBEBAGTInterface* getThis();
    tAIAnimID getGrabAnim(int aiIndex, int grab) const;
    // 0x1B6 means the grab has no tweak, or no uber.
    tAIAnimID getTweakAnim(int aiIndex, int grab) const;
    tAIAnimID getUberAnim(int aiIndex, int grab, bool secondUber) const;
    tAIAnimID getUberCycleAnim(int aiIndex, int grab, bool secondUber) const;
    eTrickNameGrab getUberName(int aiIndex, int grab, bool secondUber) const;
    // The variant the rider's career picked for the grab's first or second uber, or -1 if it has none.
    int chooseUberVar(int rider, int grab, bool secondUber) const;
    int setSecondUber(int rider, int grab, int variant); // sets the second uber's variant; returns 1
    int clearUberVariantNew(int rider, int grab, int variant);  // clears the variant's Unknown2 bit; returns 1
    int isUberVariantNew(int rider, int grab, int variant) const; // the variant's Unknown2 bit
    int isUberVariantAvailable(int rider, int grab, int variant) const; // the variant's Unknown4 bit
    // The grab's uber variant table; *count gets its length.
    tBEUber* getUberVariants(int rider, int grab, int* count) const;
    int getGrabPoints(eTrickNameGrab grab) const;
    int getGrabPointsPerSec(eTrickNameGrab grab) const;

    static cBEBAGTInterface* instance;
    int getGrabCycleAnim(int aiIndex, int grab) const;
    int getGrabName(int aiIndex, int grab) const;
    int getTweakCycleAnim(int aiIndex, int grab) const;
    int getTweakName(int aiIndex, int grab) const;
};

// Sets up a character's default uber variant choices (unnamed).
void initDefaultUberVariants(int character, tBEBAGTData* data);

} // namespace ssx::online::ssx3::game

#endif /* BE_BEINTBAGT_H */
