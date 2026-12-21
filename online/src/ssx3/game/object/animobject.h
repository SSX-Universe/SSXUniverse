// Copied from SSX 3 (the decomp's src/object/animobject.h).
#ifndef OBJECT_ANIMOBJECT_H
#define OBJECT_ANIMOBJECT_H

#include "common.h"
#include "wscript/wscriptnulltype.h"
#include "object/animnode.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// A per-second rate as a per-timer-tick one (a global inline in the PSP build).
inline float ticks2secs(float ticks)
{
    return ticks / cAppMan::getAppMan()->getTimerHz();
}

// The saved state of an animated object node (PSP base class and names; the PS2 bools are 4 bytes).
class cAnimObjectNodeState {
public:
    /* 0x00 */ short AnimType;
    /* 0x04 */ bool AnimActive;
    /* 0x08 */ bool AnimComplete;
    /* 0x0C */ int Delay;
    /* 0x10 */ float AnimSpeed;
    /* 0x14 */ float FromTime;
    /* 0x18 */ float ToTime;
};

// What a script asks for to animate an object (PSP layout). Times are in frames at 30 a second.
struct tMakeAnimObjectData {
    tMakeAnimObjectData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeAnimObjectData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = 1;
        Dir = 0;
        FromTime = -1.0f;
        ToTime = -1.0f;
        Speed = 30.0f;
        SpeedRange = 0.0f;
        StartTime = -1.0f;
        RandomStart = 0;
        ForceVisible = 0;
        Null = null;
    }
    // Every field given (PSP signature).
    tMakeAnimObjectData(tResourceID instId, int type, int dir, float fromTime, float toTime, float speed,
                        float speedRange, float startTime, int randomStart, int forceVisible,
                        const WScriptNullType& null)
    {
        InstId = instId;
        Type = type;
        Dir = dir;
        FromTime = fromTime;
        ToTime = toTime;
        Speed = speed;
        SpeedRange = speedRange;
        StartTime = startTime;
        RandomStart = randomStart;
        ForceVisible = forceVisible;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Type;
    /* 0x08 */ int Dir;
    /* 0x0C */ float FromTime;
    /* 0x10 */ float ToTime;
    /* 0x14 */ float Speed;
    /* 0x18 */ float SpeedRange;
    /* 0x1C */ float StartTime;
    /* 0x20 */ int RandomStart;
    /* 0x24 */ int ForceVisible;
    /* 0x28 */ WScriptNullType Null;
};

// An animated node driven by an object animation. Only what decompiled code uses is declared.
class cAnimObjectNode : public cAnimObjectNodeState, public cAnimNode {
public:
    cAnimObjectNode(int id, tObjNodeType type, tInstanceRecord* instance, const tMakeAnimObjectData* data);
    virtual ~cAnimObjectNode();
    virtual void* getNodeState();
    virtual int getAnimDir() const;
    // 0 once the animation is complete. A virtual in retail (slot 53); the slots before it aren't declared yet.
    float getAnimSpeed();
    virtual void expire(const bool runScript);
    virtual bool isComplete();
    virtual bool updateNode();
    virtual void signal(int signal, float value);
    void updateCycle();
    void updateOscillate();
    void updateOnce();
};

// Inline bodies (their out-of-line copies are in inline/animobject_361150).
// The saved state is the cAnimObjectNodeState base at the start of the object.
inline void* cAnimObjectNode::getNodeState()
{
    return static_cast<cAnimObjectNodeState*>(this);
}

inline float cAnimObjectNode::getAnimSpeed()
{
    if (AnimComplete) {
        return 0.0f;
    }
    return AnimSpeed;
}

inline int cAnimObjectNode::getAnimDir() const
{
    int dir = -1;
    if (AnimSpeed >= 0.0f) {
        dir = 1;
    }
    return dir;
}

inline bool cAnimObjectNode::isComplete()
{
    return AnimComplete;
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_ANIMOBJECT_H */
