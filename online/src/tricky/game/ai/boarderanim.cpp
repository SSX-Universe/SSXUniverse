// Copied from SSX Tricky's decomp (ai/boarderanim.cpp): changed only to run in SSX Online (// ONLINE:). Of all the
// animations it plays here only those of the front end.
#include "common.h"
#include "ai/boarderanim.h"

namespace ssx::online::tricky::game {
// What each does, in the front end's part of the game's table (ai/boarderanim_data.inc).
static const tRiderSequenceInfo gRiderSequenceInfo[kAID_Count] = {
    { UPDATE_CYCLE, kSEQR_Body, 0, 0 }, // kAID_FEINIT
    { UPDATE_HOLD_LAST, kSEQR_Body, 7, 0 }, // kAID_FE_TRANS1
    { UPDATE_HOLD_LAST, kSEQR_Body, 7, 0 }, // kAID_FE_TRANS2
    { UPDATE_HOLD_LAST, kSEQR_Body, 7, 0 }, // kAID_FE_TRANS3
    { UPDATE_HOLD_LAST, kSEQR_Body, 7, 0 }, // kAID_FE_TRANS4
    { UPDATE_CYCLE, kSEQR_Body, 7, 0 }, // kAID_FE_CYCLE
};

// ONLINE: what SET_RIDER_ANIMS says for them, as names.
tAnimKey cBoarderAnim::getAnimKey(int id) const
{
    static const char* const kRiders[12] = { "ED", "KA", "LU", "MA", "MO", "ZO", "JP", "EL", "PS", "SE", "BR", "MR" };
    static const char* const kAnims[kAID_Count] = { "FEINIT", "FE_TRANS1", "FE_TRANS2", "FE_TRANS3", "FE_TRANS4", "FE_CYCLE" };
    if (id < 0 || id >= kAID_Count || Rider < 0 || Rider >= 12) {
        return kAnimIDInvalid;
    }
    char name[32] = "fe";
    strcat(name, kRiders[Rider]);
    strcat(name, kAnims[id]);
    return Banks->getKey(name);
}

void cBoarderAnim::reset()
{
    for (int i = 0; i < kSEQR_Num; i++) {
        Layers[i].clear();
        CurrentAnimID[i] = kAID_Invalid;
    }
    HeadingOffset = 0.0f;
    GraftingMask = ALL_JOINTS;
    FrameRateFactor = 1.0f;
    IsFlipped = false;
}

// Descriptive names: the first sequence of a layer, and the node that ends the list.
static inline cSkelSequence* getHead(tSkelSequenceList* list) { return list->Head.Next; }
static inline cSkelSequence* getTail(tSkelSequenceList* list) { return &list->Tail; }

int cBoarderAnim::startSequence(cBoarderSequence* sequence, tSkelSequenceList* list, int id, int offset)
{
    tAnimKey animation = getAnimKey(id); // ONLINE: by its name, not by mapAIDToGAD
    if (animation == kAnimIDInvalid) {
        sequence->destroy();
        return kAID_Invalid;
    }
    const tRiderSequenceInfo* info = &gRiderSequenceInfo[id];
    sequence->HasExpireRule = true;
    sequence->setId(id);
    sequence->Unknown28 = 1;
    sequence->setAnimID(0, animation, *Banks);
    sequence->IsFlipped = IsFlipped;
    sequence->HeadingOffset = HeadingOffset;
    sequence->setCount(1);
    sequence->GraftingMask = GraftingMask;
    int frame = 0; // ONLINE: always PLAY_FROM_START
    frame += offset;
    sequence->setFrame(0, frame);
    sequence->FrameRateFactor = FrameRateFactor;
    switch (info->UpdateRule) {
    case UPDATE_HOLD_LAST:
        sequence->HoldFrame = sequence->getNumFrames() - 1;
        break;
    case UPDATE_CYCLE:
        sequence->IsLooping = true;
        break;
    }
    sequence->Weight = 1.0f;
    sequence->setFadeOutFrame(info->FadeOutFrames);
    int frames = info->FadeInFrames;
    if (frames == 0) {
        list->clear();
    } else if (list->Head.Next != &list->Tail) {
        list->clearExpireRules();
        list->fadeOutAll(frames);
        sequence->Weight = 0.0f;
        sequence->fadeIn(frames);
    }
    list->addHead(sequence);
    return id;
}

void cBoarderAnim::updateAnimation(float timeWarp)
{
    for (int i = 0; i < kSEQR_Num; i++) {
        cSkelSequence* end = &(Layers + i)->Tail;
        for (cSkelSequence* node = (Layers + i)->Head.Next; node != end; node = node->Next) {
            updateRule(static_cast<cBoarderSequence*>(node), timeWarp);
        }
    }
    setupAnimation();
}

void cBoarderAnim::updateRule(cBoarderSequence* sequence, float timeWarp)
{
    switch (gRiderSequenceInfo[sequence->Id].UpdateRule) {
    case UPDATE_HOLD_LAST:
        onUpdateHOLD_LAST(sequence, timeWarp);
        break;
    case UPDATE_CYCLE:
        onUpdateCYCLE(sequence, timeWarp);
        break;
    }
    // ONLINE: nobody hears them here.
    sequence->update();
}

void cBoarderAnim::expireRule(cBoarderSequence* sequence)
{
    int id = sequence->Id;
    int layer = gRiderSequenceInfo[id].SequencerID;
    if (sequence->HasExpireRule) {
        CurrentAnimID[layer] = onExpireNOP(sequence, id);
    } else {
        Layers[layer].expire(sequence);
    }
}

void cBoarderAnim::expireAnimation()
{
    cBoarderSequence* ended[12];
    int count = 0;
    for (int i = 0; i < kSEQR_Num; i++) {
        cSkelSequence* end = getTail(&Layers[i]);
        for (cSkelSequence* node = getHead(&Layers[i]); node != end; node = node->Next) {
            if (node->HasExpired) {
                ended[count++] = static_cast<cBoarderSequence*>(node);
            }
        }
    }
    for (int j = 0; j < count; j++) {
        expireRule(ended[j]);
    }
}

void cBoarderAnim::setupAnimation()
{
    cBoarderSequence* sequences[12];
    cBoarderSequence* sequence;
    int count = 0;
    for (int i = 0; i < kSEQR_Num; i++) {
        cSkelSequence* end = getTail(&Layers[i]);
        for (sequence = static_cast<cBoarderSequence*>(getHead(&Layers[i])); sequence != end;
             sequence = static_cast<cBoarderSequence*>(sequence->Next)) {
            if (sequence->Weight > 0.0f) {
                sequences[count++] = sequence;
            }
        }
    }
    for (int i = 0; i < NumSkeletons; i++) {
        cBoarderSkeleton* skeleton = &Skeletons[i];
        int partId = skeleton->PartId;
        skeleton->reset();
        for (int j = 0; j < count; j++) {
            sequence = sequences[j];
            for (int k = 0; k < sequence->Count; k++) {
                tSequenceAnim* anim = sequence->Animations[k];
                if (sequence->Weights[k] != 0.0f) {
                    for (int m = 0; m < anim->Frames->ChildCount; m++) {
                        tSequenceAnim* child = anim->Children[m];
                        if (child->Frames->PartId == partId) {
                            skeleton->addAnim(child, sequence->Frames[k], sequence->Weights[k] * sequence->Weight,
                                              sequence->HeadingOffset, sequence->IsFlipped, sequence->GraftingMask);
                        }
                    }
                }
            }
        }
        skeleton->mixAnimations();
    }
}

int cBoarderAnim::play(int id, int offset)
{
    int layer = gRiderSequenceInfo[id].SequencerID;
    tSkelSequenceList* list = &Layers[layer];
    CurrentAnimID[layer] = startSequence(list->newSequence(), list, id, offset);
    return CurrentAnimID[layer];
}

int cBoarderAnim::isCurrentAnimEndFlag(int layer)
{
    cBoarderSequence* sequence = Layers[layer].getSequence(CurrentAnimID[layer]);
    if (sequence) {
        return sequence->hasEnded();
    }
    return 0;
}

int cBoarderAnim::onExpireNOP(cBoarderSequence* sequence, int id)
{
    int next = kAID_Invalid;
    if (id != sequence->Id) {
        next = id;
    }
    Layers[gRiderSequenceInfo[id].SequencerID].expire(sequence);
    return next;
}

void cBoarderAnim::onUpdateHOLD_LAST(cBoarderSequence* sequence, float timeWarp)
{
    sequence->updateFrames(timeWarp);
}

void cBoarderAnim::onUpdateCYCLE(cBoarderSequence* sequence, float timeWarp)
{
    sequence->updateFrames(timeWarp);
}

} // namespace ssx::online::tricky::game
