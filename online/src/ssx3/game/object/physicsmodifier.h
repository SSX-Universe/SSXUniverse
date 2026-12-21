// Copied from SSX 3 (the decomp's src/object/physicsmodifier.h).
#ifndef OBJECT_PHYSICSMODIFIER_H
#define OBJECT_PHYSICSMODIFIER_H

#include "common.h"
#include "vector.h"
#include "wscript/wscriptman.h"
#include "wscript/wscriptnulltype.h"

namespace ssx::online::ssx3::game {

// The base of an object's physics modifiers. Size 0x8. Only what decompiled code uses is declared.
class cPhysicsModifier {
public:
    // Inlined into derived constructors; the out-of-line copy is in inline/physicsmodifier_360C08.
    cPhysicsModifier() { Active = true; }
    virtual ~cPhysicsModifier() {} // out-of-line copy in inline/physicsmodifier_360C08
    // Slots 2-4, in the PSP declaration order.
    virtual void update();
    virtual void signal(int signal, float value);
    virtual bool isActive() const;
    virtual int getPhysicsType() const;

    /* 0x0 */ bool Active;
    // vtable pointer at 0x4
};

struct tInstanceRecord;

// The data of a script's add-boost command (PSP layout; its last member is a null placeholder). Size 0x24.
struct tAddBoostData {
    tAddBoostData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAddBoostData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = 1;
        BoostTime = unknownDefaultFloat(0.0f);
        Drag = 0.1f;
        MaxSpeed = 20.0f;
        BoostX = unknownDefaultFloat(0.0f);
        BoostY = unknownDefaultFloat(0.0f);
        BoostZ = 1.0f;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Type;
    /* 0x08 */ float BoostTime;
    /* 0x0C */ float Drag;
    /* 0x10 */ float MaxSpeed;
    /* 0x14 */ float BoostX;
    /* 0x18 */ float BoostY;
    /* 0x1C */ float BoostZ;
    /* 0x20 */ WScriptNullType Null;
};

// A boost modifier's saved state (PSP layout). Size 0x30.
class cBoostModifierState {
public:
    /* 0x00 */ t4Vector Boost;
    /* 0x10 */ float MaxSpeed;
    /* 0x14 */ float Drag;
    /* 0x18 */ int BoostTime; // in ticks
    /* 0x1C */ int Time;
    /* 0x20 */ int Type;
};

class cBeing;

// A boost pad. Size 0x50.
class cBoostModifier : public cPhysicsModifier, public cBoostModifierState {
public:
    virtual ~cBoostModifier() {}
    cBoostModifier(const tAddBoostData& data, tInstanceRecord* instance);
    virtual void update();
    virtual void signal(int signal, float value);
    int getPhysicsType() const { return 1; }
    // Slots 7-10, in the PSP order.
    virtual void applyBoost(cBeing* being);
    virtual void applyDrag(cBeing* being);
    virtual void boostStart() {}
    virtual void boostEnd() {}

    /* 0x40 */ tInstanceRecord* Instance;
};

// Inline bodies; their out-of-line copies are in inline/physicsmodifier_360C08.cpp.

inline void cPhysicsModifier::update() {}

inline void cPhysicsModifier::signal(int signal, float value) {}

inline bool cPhysicsModifier::isActive() const
{
    return Active;
}

inline int cPhysicsModifier::getPhysicsType() const
{
    return 0;
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_PHYSICSMODIFIER_H */
