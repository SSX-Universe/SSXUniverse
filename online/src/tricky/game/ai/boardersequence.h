// Copied from SSX Tricky's decomp (ai/boardersequence.h): changed only to run in SSX Online (// ONLINE:).
#ifndef AI_BOARDERSEQUENCE_H
#define AI_BOARDERSEQUENCE_H

#include "ai/skelsequence.h"
#include "ai/animbank.h"

namespace ssx::online::tricky::game {
// Replay state occupies 0x40 bytes. Offsets below are relative to cBoarderSequence.
class cBoarderSequenceState {
public:
    /* 0x40 */ int Id;
    /* 0x44 */ int Count;
    /* 0x48 */ float Frames[3];
    /* 0x54 */ float Weights[3];
    /* 0x60 */ int HoldFrame;
    /* 0x64 */ bool IsFlipped;
    /* 0x68 */ int HasExpireRule;
    /* 0x6C */ int FadeOutFrame;
    /* 0x70 */ float FadeOutSpeed;
    /* 0x74 */ unsigned char MarksPassed;
    /* 0x75 */ unsigned char MarksJustPassed;
    /* 0x76 */ unsigned char SoundsPassed;
    /* 0x77 */ unsigned char SoundsJustPassed;
};

class cBoarderSequence : public cSkelSequence, public cBoarderSequenceState {
public:
    cBoarderSequence();
    virtual void destroy();
    virtual void clear();
    virtual void update();
    // Descriptive name: forgets the sequence's animations.
    void reset();
    // Descriptive name: puts an animation in a slot.
    void setAnim(int index, tSequenceAnim* anim);
    // Descriptive name: puts an animation in a slot, unless it is there already.
    void setAnimID(int index, tAnimKey key, cAnimBankMan& banks); // ONLINE: by its key
    // Descriptive name: makes the sequence fade out in a number of frames, or in those it has left.
    void fadeOut(int frames);
    // Descriptive name: makes the sequence fade in in a number of frames.
    void fadeIn(int frames);
    // Descriptive name: how much of the sequence has played, from 0 to 1.
    float getProgress();
    // Descriptive name: moves the sequence on and notes the marks and sounds it passes.
    void updateFrames(float delta);
    // Descriptive name: sets where before its end the sequence starts to fade out.
    void setFadeOutFrame(int frames);
    // Descriptive name: returns the animation in a slot.
    tSequenceAnim* getAnim(int index) const { return Animations[index]; }
    // Descriptive name: returns the animation in a slot.
    tSequenceAnim* getAnim(int index) { return Animations[index]; }
    // Descriptive name: returns how many animations are mixed.
    int getCount() const { return Count; }
    // Descriptive name: returns the frame an animation is at.
    float getFrame(int index) const { return Frames[index]; }
    // Descriptive name: returns the weight of an animation.
    float getWeight(int index) const { return Weights[index]; }
    // Descriptive name: returns the sequence's id.
    int getId() const { return Id; }
    // Descriptive name: returns the frame of one of the first animation's marks.
    unsigned short getMark(int index) const { return Animations[0]->Frames->Marks[index]; }
    int getSound(int index) const { return Animations[0]->Frames->Sounds[index]; }
    // Descriptive name: returns the number of frames of the first animation.
    int getNumFrames() const { return Animations[0]->Frames->Count; }
    int getHasExpireRule() const { return HasExpireRule; }
    int getIsFlipped() const { return IsFlipped; }
    // Descriptive name: inlined by updateFrames and in the rider's sequences (ai/boarderanim).
    bool hasEnded() const { return Frames[0] >= Animations[0]->Frames->Count - 1; }
    // Descriptive name: whether the sequence has passed a mark.
    int isEventSet(int index) const { return (MarksPassed >> index) & 1; }
    // Descriptive name: whether the sequence passed a mark in this frame.
    int isEventJustSet(int index) const { return (MarksJustPassed >> index) & 1; }
    int isSoundPassed(int index) const { return (SoundsPassed >> index) & 1; }
    int isSoundJustPassed(int index) const { return (SoundsJustPassed >> index) & 1; }
    // Descriptive name: sets how many animations are mixed.
    void setCount(int count) { Count = count; }
    // Descriptive name: moves an animation to a frame, not before the first.
    void setFrame(int index, float frame) { Frames[index] = frame < 0.0f ? 0.0f : frame; }
    // Descriptive name: moves an animation to a part of its length, from 0 to 1.
    void setProgress(int index, float progress) { Frames[index] = progress * (Animations[index]->Frames->Count - 1); }
    // Descriptive name: sets the weight of an animation.
    void setWeight(int index, float weight) { Weights[index] = weight; }
    // Descriptive name: sets the sequence's id.
    void setId(int id) { Id = id; }
    void setHasExpireRule(int value) { HasExpireRule = value; }
    void setIsFlipped(bool isFlipped) { IsFlipped = isFlipped; }
    void setHoldFrame(int frame) { HoldFrame = frame; }
    void clearHoldFrame() { HoldFrame = -1; }

    /* 0x78 */ tSequenceAnim* Animations[3];
    /* 0x84 */ tAnimKey Keys[3];
};

} // namespace ssx::online::tricky::game

#endif
