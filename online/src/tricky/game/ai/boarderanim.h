// Copied from SSX Tricky's decomp (ai/boarderanim.h): changed only to run in SSX Online (// ONLINE:). Of all the
// animations it plays here only those of the front end.
#ifndef AI_BOARDERANIM_H
#define AI_BOARDERANIM_H

#include "ai/animbank.h"
#include "ai/boardermodel.h"
#include "ai/boardersequence.h"
#include "ai/skelsequencelist.h"

namespace ssx::online::tricky::game {
enum tAnimID { kAID_Invalid = -1, kAID_FEINIT, kAID_FE_TRANS1, kAID_FE_TRANS2, kAID_FE_TRANS3, kAID_FE_TRANS4, kAID_FE_CYCLE, kAID_Count };

// What happens to a sequence in each step.
enum { UPDATE_HOLD_LAST, UPDATE_CYCLE };

// The layers.
enum { kSEQR_Body, kSEQR_Num };

struct tRiderSequenceInfo {
    int UpdateRule;
    int SequencerID; // its layer
    int FadeInFrames;
    int FadeOutFrames;
};

class cBoarderAnim {
public:
    // ONLINE: poses these skeletons, for the rider of this number, with the animations of these banks.
    cBoarderAnim(cBoarderSkeleton* skeletons, int numSkeletons, int rider, cAnimBankMan* banks)
        : Rider(rider), Skeletons(skeletons), NumSkeletons(numSkeletons), Banks(banks) { reset(); }
    ~cBoarderAnim() { reset(); }
    cBoarderAnim(const cBoarderAnim&) = delete;
    void operator=(const cBoarderAnim&) = delete;
    void reset();
    int play(int id, int offset);
    void updateAnimation(float timeWarp);
    void expireAnimation();
    int isCurrentAnimEndFlag(int layer);
    int getCurrentAnimID(int layer) const { return CurrentAnimID[layer]; }

private:
    tAnimKey getAnimKey(int id) const;
    int startSequence(cBoarderSequence* sequence, tSkelSequenceList* list, int id, int offset);
    void updateRule(cBoarderSequence* sequence, float timeWarp);
    void expireRule(cBoarderSequence* sequence);
    int onExpireNOP(cBoarderSequence* sequence, int id);
    void onUpdateHOLD_LAST(cBoarderSequence* sequence, float timeWarp);
    void onUpdateCYCLE(cBoarderSequence* sequence, float timeWarp);
    void setupAnimation();

    int Rider;
    cBoarderSkeleton* Skeletons;
    int NumSkeletons;
    cAnimBankMan* Banks;
    tSkelSequenceList Layers[kSEQR_Num];
    int CurrentAnimID[kSEQR_Num];
    float HeadingOffset;
    unsigned int GraftingMask;
    float FrameRateFactor;
    bool IsFlipped;
};

} // namespace ssx::online::tricky::game

#endif /* AI_BOARDERANIM_H */
