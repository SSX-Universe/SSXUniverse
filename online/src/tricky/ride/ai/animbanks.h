// Copied from SSX Tricky's decomp (ai/animbank.h): changed only to run in SSX Online (// ONLINE:); the banks of a race. A bank
// itself and what plays its animations are ../../game/ai/animbank.h.
#ifndef RIDE_AI_ANIMBANKS_H
#define RIDE_AI_ANIMBANKS_H

#include "riding.h"
#include "ai/animbank.h"
#include "ai/boardersequence.h"

#include <memory>
#include <vector>

namespace ssx::online::tricky::ride {
// The banks that are loaded by number, after the files of kAnimBankNames.
enum tAnimBankId {
    kAnimBank_Common = 0,
    kAnimBank_BX = 1, // one for each kind of board
    kAnimBank_Alpine = 2,
    kAnimBank_Freestyle = 3,
    kAnimBank_Eddie = 5, // some of the riders have one of their own
    kAnimBank_Luther = 6,
    kAnimBank_Kaori = 7,
    kAnimBank_Marisol = 8,
    kAnimBank_Psymon = 9,
    kAnimBank_Brodi = 10,
    kAnimBank_JP = 11,
    kAnimBank_AlpineUber = 410, // the first of twelve, one for each rider; so are the next two
    kAnimBank_BXUber = 422,
    kAnimBank_FreestyleUber = 434
};
enum { kNumAnimBanks = 446 };

// ONLINE: the name of a bank's file, and the numbers of the banks a race loads (cAnimBankMan::loadRace) for one rider on one
// board: those everybody needs, and the one of their uber tricks.
const char* getAnimBankName(int bank);
std::vector<int> getAnimBanks(int rider, int board);

// Finds the animations in the banks of a race.
class cAnimBankMan {
public:
    cAnimBankMan();
    // ONLINE: takes a bank's file, which has been read, unpacked and looked over before (../../ride_animations.cpp), unless it has
    // that one already. The file is copied, as the game writes the riders' sounds into it.
    void add(int bank, const char* data, size_t size);
    bool has(int bank) const { return bank < static_cast<int>(Entries.size()) && Entries[bank].Header; }
    // Which animation has this number in kAnimationNames.
    tAnimKey getKey(int index) const { return Keys[index]; }
    // ONLINE: the one that is played for it: an animation that isn't loaded gives the first that is (setAnimID).
    tAnimKey getPlayedKey(int index) const;
    // Makes the object that plays an animation, with one for each of its children.
    tSequenceAnim* createAnim(tAnimKey key);
    float getMarkTime(tAnimKey key, int mark);
    int getSoundFrame(tAnimKey key, int index);
    void setSound(tAnimKey key, int index, int sound);
    void getPosition(tAnimKey key, t4Vector& position);

private:
    struct tFile {
        std::unique_ptr<int[]> Data; // ints, as the tracks' offsets are
    };
    std::vector<tAnimBankEntry> Entries; // by the bank's number
    std::vector<tFile> Files;
    std::vector<tAnimKey> Keys; // the bank and number of each animation
};

// Puts an animation in a sequence's slot, unless it is there already (cBoarderSequence::setAnimID).
void setAnimID(cBoarderSequence* sequence, int index, int animation);

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_ANIMBANKS_H */
