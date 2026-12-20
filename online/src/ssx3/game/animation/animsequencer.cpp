// Copied from SSX 3 (the decomp's src/animation/animsequencer.cpp).
#include "common.h"
#include "outside.h"
#include "animation/animsequencer.h"
#include "animation/animdatabase.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

cAnimSequence::cAnimSequence(int sequenceID)
{
    SequenceID = sequenceID;
    for (int i = 0; i < 3; i++) {
        SubAnims[i].IsActive = false;
    }
    OrientationOffset = tPose::Identity;
    IsFlipped = false;
    Priority = 0;
    Mask = static_cast<uint64_t>(-1);
    TimeScale = 1.0f;
    WeightTimer = 0.0f;
    CurrentWeight = 1.0f;
    TargetWeight = 1.0f;
    IsFadeOutExpire = false;
    EndFadeTime = 0.0f;
    StartFadeTime = 0.0f;
    EventFlags.IsJustChanged = 0;
    EventFlags.IsSet = 0;
    Triggers = 0;
    EndEvent = false;
    CheckTriggersAtCurrentFrame = false;
}

// Advances one sub-animation, holding at its ends or wrapping round them. The first one drives the sequence's
// triggers. Always returns false.
bool cAnimSequence::updateSubAnim(int index, float timeStep)
{
    float oldTime = SubAnims[index].Time;
    float totalTime = SubAnims[index].TotalTime;
    float time = oldTime + SubAnims[index].TimeScale * TimeScale * timeStep;
    if (index == 0) {
        EventFlags.clearJustChanged();
        EndEvent = false;
        if (CheckTriggersAtCurrentFrame) {
            checkTriggersAtTime(oldTime);
            CheckTriggersAtCurrentFrame = false;
        }
    }
    if (SubAnims[index].Type == kSequenceHold) {
        if (time <= 0.0f) {
            time = 0.0f;
            if (index == 0) {
                setEndTriggers();
            }
        } else if (totalTime <= time) {
            time = totalTime;
            if (index == 0) {
                setEndTriggers();
            }
        }
        if (index == 0) {
            checkTriggers(oldTime, time);
        }
    } else if (time < 0.0f || totalTime <= time) {
        int loops = static_cast<int>(EA::Math::fFloor(time / totalTime));
        time -= totalTime * loops;
        if (index == 0) {
            setEndTriggers();
            if (loops > 1) {
                checkTriggers(0.0f, totalTime);
            } else if (loops < -1) {
                checkTriggers(totalTime, 0.0f);
            } else if (loops == 1) {
                if (oldTime <= time) {
                    checkTriggers(0.0f, totalTime);
                } else {
                    checkTriggers(oldTime, totalTime);
                    checkTriggers(0.0f, time);
                }
            } else if (loops == -1) {
                if (time <= oldTime) {
                    checkTriggers(totalTime, 0.0f);
                } else {
                    checkTriggers(oldTime, 0.0f);
                    checkTriggers(totalTime, time);
                }
            }
        }
    } else {
        if (index == 0) {
            checkTriggers(oldTime, time);
        }
    }
    SubAnims[index].Time = time;
    return false;
}

// Moves the sequence's weight towards its target. True once a fade-out that expires the sequence ends.
bool cAnimSequence::updateWeight(float timeStep)
{
    if (WeightTimer != 0.0f) {
        if (WeightTimer <= timeStep) {
            CurrentWeight = TargetWeight;
            WeightTimer = 0.0f;
            if (IsFadeOutExpire) {
                return true;
            }
        } else {
            CurrentWeight += timeStep / WeightTimer * (TargetWeight - CurrentWeight);
            WeightTimer -= timeStep;
        }
    }
    return false;
}

// Fires the non-end triggers passed going from one time to the other: (from, to], or [to, from) when playing
// backwards.
void cAnimSequence::checkTriggers(float from, float to)
{
    if (from == to) {
        return;
    }
    bool forward = from <= to;
    for (tTrigger* t = Triggers; t != 0; t = t->Next) {
        if (!t->IsEndTrigger) {
            float time = t->TriggerTime;
            if (forward ? (from < time && time <= to) : (to <= time && time < from)) {
                uint64_t bit = static_cast<uint64_t>(1) << t->ID;
                EventFlags.IsJustChanged |= bit & ~EventFlags.IsSet;
                EventFlags.IsSet |= bit;
            }
        }
    }
}

// Fires the non-end triggers set at exactly this time.
void cAnimSequence::checkTriggersAtTime(float time)
{
    for (tTrigger* t = Triggers; t != 0; t = t->Next) {
        if (!t->IsEndTrigger && t->TriggerTime == time) {
            uint64_t bit = static_cast<uint64_t>(1) << t->ID;
            EventFlags.IsJustChanged |= bit & ~EventFlags.IsSet;
            EventFlags.IsSet |= bit;
        }
    }
}

// Marks the sequence as ended and fires its end triggers.
void cAnimSequence::setEndTriggers()
{
    EndEvent = true;
    for (tTrigger* t = Triggers; t != 0; t = t->Next) {
        if (t->IsEndTrigger) {
            uint64_t bit = static_cast<uint64_t>(1) << t->ID;
            EventFlags.IsJustChanged |= bit & ~EventFlags.IsSet;
            EventFlags.IsSet |= bit;
        }
    }
}

void cAnimSequence::fadeWeight(float target, float time)
{
    TargetWeight = target;
    WeightTimer = time;
    IsFadeOutExpire = false;
}

// Starts fading the sequence out and marks it to be removed once the fade ends. An already running, shorter
// fade-out keeps its time.
void cAnimSequence::fadeOutAndExpire(float time)
{
    if (TargetWeight != 0.0f || WeightTimer == 0.0f || time < WeightTimer) {
        WeightTimer = time;
    }
    TargetWeight = 0.0f;
    IsFadeOutExpire = true;
}

void cAnimSequence::addTrigger(float time, int trigger)
{
    tTrigger* t = new tTrigger;
    t->ID = trigger;
    t->IsEndTrigger = false;
    t->TriggerTime = time;
    t->Next = Triggers;
    Triggers = t;
}

void cAnimSequence::addEndTrigger(int trigger)
{
    tTrigger* t = new tTrigger;
    t->ID = trigger;
    t->IsEndTrigger = true;
    t->TriggerTime = 0.0f;
    t->Next = Triggers;
    Triggers = t;
}

// Removes the first ordinary trigger with this ID and time.
void cAnimSequence::removeTrigger(float time, int trigger)
{
    for (tTrigger** link = &Triggers; *link != 0; link = &(*link)->Next) {
        tTrigger* t = *link;
        if (t->ID == trigger && t->TriggerTime == time && !t->IsEndTrigger) {
            *link = t->Next;
            delete t;
            return;
        }
    }
}

// Removes the first end trigger with this ID.
void cAnimSequence::removeEndTrigger(int trigger)
{
    for (tTrigger** link = &Triggers; *link != 0; link = &(*link)->Next) {
        if ((*link)->ID == trigger) {
            tTrigger* t = *link;
            if (t->IsEndTrigger) {
                *link = t->Next;
                delete t;
                return;
            }
        }
    }
}

void cAnimSequence::removeAllTriggers()
{
    while (Triggers) {
        tTrigger* trigger = Triggers;
        Triggers = trigger->Next;
        delete trigger;
    }
}

// Puts an animation in a sub-animation slot; a slot that wasn't playing starts from the beginning.
void cAnimSequence::setSubAnim(int index, tAnimID anim)
{
    SubAnims[index].AnimID = anim;
    SubAnims[index].TotalTime = cAnimDataBase::TheAnimDataBase->getLength(anim);
    if (!SubAnims[index].IsActive) {
        SubAnims[index].Time = 0.0f;
        SubAnims[index].TimeScale = 1.0f;
        SubAnims[index].Weight = 1.0f;
        SubAnims[index].IsActive = true;
        SubAnims[index].Type = kSequenceHold;
        CheckTriggersAtCurrentFrame = true;
    }
}

void cAnimSequence::setSubAnimTime(int index, float time)
{
    SubAnims[index].Time = time;
    CheckTriggersAtCurrentFrame = true;
}

void cAnimSequence::setSubAnimTimeScale(int index, float scale)
{
    SubAnims[index].TimeScale = scale;
}

void cAnimSequence::setSubAnimWeight(int index, float weight)
{
    SubAnims[index].Weight = weight;
}

void cAnimSequence::setSubAnimType(int index, eSequenceType type)
{
    SubAnims[index].Type = type;
}

void cAnimSequence::resetSubAnim(int index)
{
    SubAnims[index].IsActive = false;
}

// A sub-animation's blend weight, faded near its start and end.
float cAnimSequence::getNetWeight(int index)
{
    float weight = CurrentWeight * SubAnims[index].Weight;
    float totalTime = SubAnims[index].TotalTime;
    float time = SubAnims[index].Time;
    if (time < StartFadeTime) {
        weight = EA::Math::fMin(time / StartFadeTime, weight);
    }
    if (totalTime - time < EndFadeTime) {
        weight = EA::Math::fMin((totalTime - time) / EndFadeTime, weight);
    }
    return weight;
}

// The members, then the trigger count and the triggers.
// Reads what writeToReplayFrame saved, rebuilding the trigger list in order.
void cAnimSequencer::init()
{
    NumPlaying = 0;
    PlayList = 0;
}

cAnimSequence* cAnimSequencer::newSequence(int sequenceID)
{
    cAnimSequence* sequence = new cAnimSequence(sequenceID);
    sequence->Next = PlayList;
    PlayList = sequence;
    NumPlaying++;
    return sequence;
}

void cAnimSequencer::appendSequence(cAnimSequence* sequence)
{
    if (PlayList) {
        cAnimSequence* last = PlayList;
        while (last->Next) {
            last = last->Next;
        }
        last->Next = sequence;
    } else {
        PlayList = sequence;
    }
    sequence->Next = 0;
    NumPlaying++;
}

// Takes a sequence off the play list without deleting it.
void cAnimSequencer::removeSequence(cAnimSequence* sequence)
{
    if (PlayList == sequence) {
        PlayList = sequence->Next;
    } else {
        cAnimSequence* previous = PlayList;
        while (previous && previous->Next != sequence) {
            previous = previous->Next;
        }
        previous->Next = sequence->Next;
    }
    sequence->Next = 0;
    NumPlaying--;
}

// maxFrames isn't checked on the PS2.
int cAnimSequencer::getAnimBlendFrames(tAnimBlendFrame* frames, int maxFrames)
{
    int numFrames = 0;
    for (cAnimSequence* sequence = PlayList; sequence != 0; sequence = sequence->Next) {
        for (int i = 0; i < 3; i++) {
            if (sequence->SubAnims[i].IsActive) {
                tAnimBlendFrame& frame = frames[numFrames];
                frame.SourceFrame.AnimID = sequence->SubAnims[i].AnimID;
                frame.SourceFrame.Time = sequence->SubAnims[i].Time;
                frame.OrientationOffset = sequence->OrientationOffset;
                frame.IsFlipped = sequence->IsFlipped;
                frame.Priority = sequence->Priority;
                frame.Weight = sequence->getNetWeight(i);
                frame.Mask = sequence->Mask;
                numFrames++;
            }
        }
    }
    return numFrames;
}

cAnimSequence* cAnimSequencer::playAndHold(int priority, tAnimID anim, float time)
{
    cAnimSequence* sequence = newSequence(priority);
    sequence->setSubAnim(0, anim);
    sequence->setSubAnimTime(0, time);
    sequence->setSubAnimType(0, cAnimSequence::kSequenceHold);
    return sequence;
}

// Starts a new sequence that loops an animation from the given time.
cAnimSequence* cAnimSequencer::playAndLoop(int priority, tAnimID anim, float time)
{
    cAnimSequence* sequence = newSequence(priority);
    sequence->setSubAnim(0, anim);
    sequence->setSubAnimTime(0, time);
    sequence->setSubAnimType(0, cAnimSequence::kSequenceLoop);
    return sequence;
}

void cAnimSequencer::expire(cAnimSequence* sequence)
{
    for (cAnimSequence** link = &PlayList; *link; link = &(*link)->Next)
    {
        cAnimSequence* current = *link;
        if (current == sequence)
        {
            *link = current->Next;
            delete current;
            NumPlaying--;
            return;
        }
    }
}

void cAnimSequencer::expireAll()
{
    while (PlayList)
    {
        cAnimSequence* sequence = PlayList;
        PlayList = sequence->Next;
        delete sequence;
        NumPlaying--;
    }
}

void cAnimSequencer::fadeOutAndExpireAll(float time)
{
    for (cAnimSequence* sequence = PlayList; sequence != 0; sequence = sequence->Next) {
        sequence->fadeOutAndExpire(time);
    }
}

void cAnimSequencer::removeAllEndTriggers(int trigger)
{
    for (cAnimSequence* sequence = PlayList; sequence != 0; sequence = sequence->Next) {
        sequence->removeEndTrigger(trigger);
    }
}

// Returns the sequence at a position in the play list, or 0 if the list is shorter.
cAnimSequence* cAnimSequencer::getSequence(int index)
{
    cAnimSequence* sequence = PlayList;
    while (sequence != 0 && index-- > 0) {
        sequence = sequence->Next;
    }
    return sequence;
}

bool cAnimSequencer::isPlaying(int sequenceID)
{
    for (cAnimSequence* sequence = PlayList; sequence; sequence = sequence->Next) {
        if (sequence->SequenceID == sequenceID) {
            return true;
        }
    }
    return false;
}

// The sequence's place on the play list, or -1 if it isn't playing.
int cAnimSequencer::getPosition(int sequenceID)
{
    int position = 0;
    for (cAnimSequence* sequence = PlayList; sequence; sequence = sequence->Next) {
        if (sequence->SequenceID == sequenceID) {
            return position;
        }
        position++;
    }
    return -1;
}

} // namespace ssx::online::ssx3::game
