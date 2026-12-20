// Copied from SSX 3 (the decomp's src/animation/animsequencer.h).
#ifndef ANIMATION_ANIMSEQUENCER_H
#define ANIMATION_ANIMSEQUENCER_H

#include "common.h"
#include "outside.h"
#include "animation/animmodel.h"

namespace ssx::online::ssx3::game {

class cBxReplayFrame;

// A callback point in an animation. Size 0x10.
struct tTrigger {
    /* 0x0 */ int ID;
    /* 0x4 */ bool IsEndTrigger;
    /* 0x8 */ float TriggerTime;
    /* 0xC */ tTrigger* Next;
};

// An animation in one of the animation banks (PSP layout). Size 0x4.
struct tAnimID {
    tAnimID() {} // empty: retail keeps the array constructor loop's counter (cGameAnimMap's constructor)
    tAnimID(int sourceID, int animID) // the PSP build has a third constructor; its arguments aren't known
    {
        SourceID = sourceID;
        AnimID = animID;
    }

    /* 0x0 */ unsigned int SourceID : 8;
    /* 0x0 */ unsigned int AnimID : 24;

    // PSP tAnimID::operator==/!=: the two fields compared as one word.
    bool operator==(const tAnimID& id) const
    {
        return *reinterpret_cast<const unsigned int*>(this) == *reinterpret_cast<const unsigned int*>(&id);
    }
    bool operator!=(const tAnimID& id) const { return !(*this == id); }
};

// A frame of one animation (PSP layout). Size 0x8.
struct tAnimSourceFrame {
    /* 0x0 */ tAnimID AnimID;
    /* 0x4 */ float Time;
};

// One animation frame to blend into a model's pose (PSP layout, size 0x50).
struct tAnimBlendFrame {
    tAnimBlendFrame() {} // empty: retail keeps the array constructor loop's counter

    /* 0x00 */ tAnimSourceFrame SourceFrame;
    /* 0x08 */ int Priority;
    /* 0x0C */ float Weight;
    /* 0x10 */ uint64_t Mask; // 64-bit on the EE
    /* 0x20 */ tPose OrientationOffset;
    /* 0x40 */ bool IsFlipped;
};

// One playing animation (up to three blended sub-animations). Size 0xD0 on PSP.
// Only the members used by decompiled code are declared so far; offsets are confirmed on PS2.
class cAnimSequence : public cZeroed {
public:
    enum eSequenceType {
        kSequenceHold,
        kSequenceLoop
    };

    // One of the sequence's blended animations. Size 0x1C.
    struct tSubAnim {
        tSubAnim() {} // empty: retail keeps the array constructor loop setup

        /* 0x00 */ tAnimID AnimID;
        /* 0x04 */ float Time;
        /* 0x08 */ float TimeScale;
        /* 0x0C */ float TotalTime;
        /* 0x10 */ float Weight;
        /* 0x14 */ bool IsActive;
        /* 0x18 */ eSequenceType Type;
    };

    // Which events (bit N is event N) the sequence has reached, and which of those are new. Size 0x10.
    class tEventFlags {
    public:
        void clear(int event);
        void clearJustChanged() { IsJustChanged = 0; }
        bool isSet(int event);
        bool isJustChanged(int event);

        /* 0x0 */ uint64_t IsSet; // 64-bit on the EE
        /* 0x8 */ uint64_t IsJustChanged; // 64-bit on the EE
    };

    // Used when reading a replay: the saved state fills the cleared sequence.
    cAnimSequence() { MEM_fill(this, 0, sizeof(cAnimSequence)); }
    cAnimSequence(int sequenceID);
    ~cAnimSequence() { removeAllTriggers(); }
    void clearEvent(int event) { EventFlags.clear(event); }
    bool isEventJustSet(int event)
    {
        bool result = false;
        if (EventFlags.isSet(event) && EventFlags.isJustChanged(event)) {
            result = true;
        }
        return result;
    }
    tAnimID getAnimID(int index) { return SubAnims[index].AnimID; }
    bool isEventSet(int event) { return EventFlags.isSet(event); }
    void removeAllTriggers();
    void fadeWeight(float target, float time);
    void fadeOutAndExpire(float time);
    void setEndTriggers();
    void checkTriggers(float from, float to);
    void checkTriggersAtTime(float time);
    void addTrigger(float time, int trigger);
    void addEndTrigger(int trigger);
    void removeEndTrigger(int trigger);
    void removeTrigger(float time, int trigger);
    bool updateWeight(float timeStep);
    bool updateSubAnim(int index, float timeStep);
    // True when the sequence has finished and should expire.
    bool update(float timeStep)
    {
        if (updateSubAnim(0, timeStep)) {
            return true;
        }
        return updateWeight(timeStep);
    }
    float getNetWeight(int index);
    void setSubAnim(int index, tAnimID anim);
    void setSubAnimWeight(int index, float weight);
    void setSubAnimTime(int index, float time);
    void setSubAnimType(int index, eSequenceType type);
    void setSubAnimTimeScale(int index, float scale);
    void resetSubAnim(int index);
    bool isEndEventSet() { return EndEvent; }
    void setWeight(float weight) { CurrentWeight = TargetWeight = weight; }
    void setTimeScale(float scale) { TimeScale = scale; }
    float getTime(int index) { return SubAnims[index].Time; }
    float getTotalTime(int index) { return SubAnims[index].TotalTime; }

    /* 0x00 */ int SequenceID;
    /* 0x04 */ tSubAnim SubAnims[3];
    /* 0x60 */ tPose OrientationOffset;
    /* 0x80 */ bool IsFlipped;
    /* 0x84 */ int Priority;
    /* 0x88 */ uint64_t Mask; // 64-bit on the EE
    /* 0x90 */ float TimeScale;
    /* 0x94 */ float CurrentWeight;
    /* 0x98 */ float TargetWeight;
    /* 0x9C */ float WeightTimer;
    /* 0xA0 */ bool IsFadeOutExpire;
    /* 0xA4 */ float EndFadeTime;   // fade-out length at the end of a sub-animation
    /* 0xA8 */ float StartFadeTime; // fade-in length at its start
    /* 0xAC */ tTrigger* Triggers;
    /* 0xB0 */ tEventFlags EventFlags;
    /* 0xC0 */ bool EndEvent;
    /* 0xC4 */ bool CheckTriggersAtCurrentFrame;
    /* 0xC8 */ cAnimSequence* Next; // PSP 0xC4
};

// The list of animations playing on a model. Size 0x8.
class cAnimSequencer : public cZeroed {
public:
    void init();
    // Writes up to maxFrames blend frames for the sequences; returns how many.
    int getAnimBlendFrames(tAnimBlendFrame* frames, int maxFrames);
    cAnimSequence* playAndHold(int priority, tAnimID anim, float time);
    cAnimSequence* playAndLoop(int priority, tAnimID anim, float time);
    void expire(cAnimSequence* sequence);
    // Advances one sequence, expiring it when it finishes.
    bool update(float timeStep, cAnimSequence* sequence)
    {
        if (sequence->update(timeStep)) {
            expire(sequence);
            return true;
        }
        return false;
    }
    void expireAll();
    cAnimSequence* newSequence(int sequenceID);
    void appendSequence(cAnimSequence* sequence);
    void removeSequence(cAnimSequence* sequence);
    bool isPlaying(int sequenceID);
    int getPosition(int sequenceID);
    cAnimSequence* getSequence(int index);
    void fadeOutAndExpireAll(float time);
    void removeAllEndTriggers(int trigger);

    /* 0x0 */ int NumPlaying;
    /* 0x4 */ cAnimSequence* PlayList;
};

// Out-of-line copies in inline/animsequencer_144670 (#pragma implementation).

// Clears the event, noting in IsJustChanged that it was set.
inline void cAnimSequence::tEventFlags::clear(int event)
{
    uint64_t mask = 1ULL << event;
    IsJustChanged |= mask & IsSet;
    IsSet &= ~mask;
}

inline bool cAnimSequence::tEventFlags::isSet(int event)
{
    uint64_t mask = 1ULL << event;
    return (IsSet & mask) != 0;
}

inline bool cAnimSequence::tEventFlags::isJustChanged(int event)
{
    uint64_t mask = 1ULL << event;
    return (IsJustChanged & mask) != 0;
}

} // namespace ssx::online::ssx3::game

#endif /* ANIMATION_ANIMSEQUENCER_H */
