// Copied from SSX 3 (the decomp's src/object/animcombo.h).
#ifndef OBJECT_ANIMCOMBO_H
#define OBJECT_ANIMCOMBO_H

#include "common.h"
#include "wscript/wscriptnulltype.h"
#include "object/animobject.h"

namespace ssx::online::ssx3::game {

// The saved state of a blend of two object animations (PSP layout). Size 0x18.
// The saved state of a combo-animated node (PSP names). Size 0x18.
class cAnimComboNodeState {
public:
    /* 0x00 */ float AnimSpeed2;
    /* 0x04 */ float CurrTime2;
    /* 0x08 */ float FromTime2;
    /* 0x0C */ float ToTime2;
    /* 0x10 */ float ComboTime;
    /* 0x14 */ char AnimActive2;
    /* 0x15 */ char AnimComplete2;
    /* 0x16 */ char Stop;
    /* 0x17 */ char StopInPlace;
};

// What a script asks for to blend two object animations (PSP layout): the first animation, then the second.
struct tMakeAnimComboData {
    tMakeAnimComboData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeAnimComboData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = 1;
        Dir = 0;
        FromTime = -1.0f;
        ToTime = 30.0f;
        Speed = 30.0f;
        SpeedRange = 0.0f;
        StartTime = -1.0f;
        RandomStart = 0;
        ForceVisible = 0;
        FromTime2 = 31.0f;
        ToTime2 = -1.0f;
        Speed2 = 30.0f;
        Stop = 0;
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
    /* 0x28 */ float FromTime2;
    /* 0x2C */ float ToTime2;
    /* 0x30 */ float Speed2;
    /* 0x34 */ int Stop;
    /* 0x38 */ WScriptNullType Null;
};

// A node blending two object animations. Only what decompiled code uses is declared.
class cAnimComboNode : public cAnimComboNodeState, public cAnimObjectNode {
public:
    cAnimComboNode(int id, tInstanceRecord* instance, const tMakeAnimComboData* data);
    virtual void* getNodeState();
// An animated object node that combines two animations. Only what decompiled code uses is declared.
    virtual ~cAnimComboNode();
    virtual void loseFocus();
    virtual int getAnimDir() const;
    virtual bool updateNode();
    virtual void signal(int signal, float value);
    virtual void cacheFrame();
    // Copies every animated mesh's frame matrix into ComboXform.
    void setComboXform();

    /* 0x84 */ t4Matrix* ComboXform; // PSP 0x80; one per mesh
    void updateIntersectInfo(tIntersectInfo& info);
};

// Inline bodies (their out-of-line copies are in inline/animcombo_361D88).
inline void* cAnimComboNode::getNodeState()
{
    return static_cast<cAnimComboNodeState*>(this);
}

// Inline bodies; their out-of-line copies are in inline/animcombo_361D88.cpp.

// The direction of whichever animation is playing.
inline int cAnimComboNode::getAnimDir() const
{
    if (AnimActive2) {
        return AnimSpeed2 >= 0.0f ? 1 : -1;
    }
    return AnimSpeed >= 0.0f ? 1 : -1;
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_ANIMCOMBO_H */
