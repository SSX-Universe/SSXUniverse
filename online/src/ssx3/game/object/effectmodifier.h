// Copied from SSX 3 (the decomp's src/object/effectmodifier.h).
#ifndef OBJECT_EFFECTMODIFIER_H
#define OBJECT_EFFECTMODIFIER_H

#include "common.h"
#include "object/particledata.h"
#include "object/worldrecords.h"

#include <vector>
#include "wscript/wscriptnulltype.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

struct tInstanceRecord;

// A link in an instance's effect list. Size 0xC, vtable pointer at 0x8.
class cEffectLink : public cZeroed {
public:
    cEffectLink() {}
    virtual ~cEffectLink() { unlink(); }
    virtual int getType() { return 1; } // PSP: cEffectLink::getType; cEffectModifier inherits it
    virtual void fadeEffect() {}
    cEffectLink* getNext() const { return Next; }
    void clear()
    {
        Next = 0;
        Prev = 0;
    }
    void add(cEffectLink* link);
    void append(cEffectLink* link);
    void unlink();

    /* 0x0 */ cEffectLink* Next;
    /* 0x4 */ cEffectLink* Prev;
};

// An effect attached to an instance. Size 0x10.
class cEffectModifier : public cEffectLink {
public:
    cEffectModifier(tInstanceRecord* instance);
    ~cEffectModifier();
    virtual void update() {}
    virtual void signal(int signal, float value) {}

    static int EffectCount;
    static int getEffectCount() { return EffectCount; } 

    /* 0xC */ tInstanceRecord* Instance;
};

// ONLINE: in place of the emitters of render/particle.h: how far one is, for the engine to draw it by (../../things.cpp).
struct tNotedEmitter {
    void start(const tParticleData& data)
    {
        Number = ++cWorld::getTheWorld()->Emitters;
        Life = data.Life + data.LifeR * 0.5f;
        Duration = data.Duration < 0.0f ? data.Duration : data.Duration + Life; // until the last particle dies
        Age = 0.0f;
        Stopped = -1.0f;
    }
    // False once there is nothing left of it.
    bool update(bool on)
    {
        Age += TICK_DT;
        if (!on) {
            Stopped = Stopped < 0.0f ? 0.0f : Stopped + TICK_DT;
            return Stopped < Life;
        }
        return Duration < 0.0f || Age < Duration;
    }
    int Number;
    float Life, Duration, Age, Stopped;
};

class cParticleModifier : public cEffectModifier {
public:
    cParticleModifier(const tParticleData& data, tInstanceRecord* instance);
    ~cParticleModifier();
    int getType() { return 1; }
    void update();

    static int ParticleCount;

    /* 0x010 */ t4Matrix Transform;
    /* 0x050 */ tNotedEmitter Emitter;
    /* 0x1E0 */ tParticleData ParticleData;
    /* 0x1E4 */ bool Complete;
};

struct cDynamicParticleModifierState {
    /* 0x00 */ int Mesh;
    /* 0x04 */ int Fade;
    /* 0x08 */ int Complete;
    /* 0x10 */ t4Vector Offset;
    /* 0x20 */ t4Vector Pos;
    /* 0x30 */ t4Vector Vel;
    /* 0x40 */ t4Vector InitVel;
};

class cDynamicParticleModifier : public cEffectModifier, public cDynamicParticleModifierState {
public:
    cDynamicParticleModifier(const tParticleData& data, tInstanceRecord* instance, int mesh, const t4Vector& offset);
    ~cDynamicParticleModifier();
    int getType() { return 2; }
    void fadeEffect();
    void update();
    void updatePosition();

    static int DynamicParticleCount;

    struct tThen {
        t4Vector Pos, Vel;
    };
    /* 0x060 */ tNotedEmitter Emitter;
    /* 0x260 */ tParticleData ParticleData;
    std::vector<tThen> Past; // the last is now; as far back as its particles live
};

struct tAddHaloData {
    tAddHaloData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAddHaloData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = 0;
        Mesh = -1;
        ColourA = 1.0f;
        ColourR = 1.0f;
        ColourG = 1.0f;
        ColourB = 1.0f;
        Radius = 100.0f;
        Speed = 0;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Type;
    /* 0x08 */ int Mesh;
    /* 0x0C */ float ColourA;
    /* 0x10 */ float ColourR;
    /* 0x14 */ float ColourG;
    /* 0x18 */ float ColourB;
    /* 0x1C */ float Radius;
    /* 0x20 */ int Speed;
    /* 0x24 */ WScriptNullType Null;
};

// The part of a halo effect that describes how it looks (PSP layout). Size 0x30.
struct cHaloModifierState {
    /* 0x00 */ t4Vector Color;
    /* 0x10 */ float Radius;
    /* 0x14 */ int Type;
    /* 0x18 */ int Mesh;
    /* 0x1C */ int Speed;
    /* 0x20 */ float Angle;
};

// A halo effect. Size 0x40.
class cHaloModifier : public cEffectModifier, public cHaloModifierState {
public:
    cHaloModifier(const tAddHaloData& data, tInstanceRecord* instance);
    ~cHaloModifier();
    virtual int getType() { return 3; }
    virtual void update();

    static int HaloCount;
};

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_EFFECTMODIFIER_H */
