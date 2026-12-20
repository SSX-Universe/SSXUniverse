// Copied from SSX 3 (the decomp's src/object/effectmodifier.cpp).
#include "common.h"
#include <algorithm>
#include "object/worldrecords.h"
#include "ai/rider.h"
#include "object/particlenode.h"
#include "object/effectmodifier.h"
#include "outside.h"
#include "object/instancenode.h"
#include "util/objectinterface.h"

namespace ssx::online::ssx3::game {

int cEffectModifier::EffectCount = 0;
int cParticleModifier::ParticleCount = 0;
int cDynamicParticleModifier::DynamicParticleCount = 0;
int cHaloModifier::HaloCount = 0;

// Inserts link right after this one.
void cEffectLink::add(cEffectLink* link)
{
    if (Next) {
        Next->Prev = link;
    }
    link->Prev = this;
    link->Next = Next;
    Next = link;
}

// Adds the link at the end of the list.
void cEffectLink::append(cEffectLink* link)
{
    cEffectLink* last = this;
    while (last->Next) {
        last = last->Next;
    }
    link->Next = 0;
    link->Prev = last;
    last->Next = link;
}

void cEffectLink::unlink()
{
    if (Next) {
        Next->Prev = Prev;
    }
    if (Prev) {
        Prev->Next = Next;
    }
    Next = 0;
    Prev = 0;
}

cEffectModifier::cEffectModifier(tInstanceRecord* instance)
{
    Next = 0;
    Prev = 0;
    Instance = instance;
    EffectCount++;
}

cEffectModifier::~cEffectModifier()
{
    EffectCount--;
}

cParticleModifier::cParticleModifier(const tParticleData& data, tInstanceRecord* instance) : cEffectModifier(instance)
{
    ParticleData = data;
    if (Instance->m_pActiveNode) {
        Transform = *Instance->m_pActiveNode->getRootTransform();
    } else {
        Transform = Instance->m_fmTransform;
    }
    Emitter.start(ParticleData);
    Complete = false;
    ParticleCount++;
}

cParticleModifier::~cParticleModifier()
{
    ParticleCount--;
}

// A negative duration plays forever; otherwise the effect is complete when its time runs out.
void cParticleModifier::update()
{
    if (!Complete && !Emitter.update(true)) {
        Complete = true;
    }
}

cDynamicParticleModifier::cDynamicParticleModifier(const tParticleData& data, tInstanceRecord* instance, int mesh,
                                                   const t4Vector& offset)
    : cEffectModifier(instance)
{
    ParticleData = data;
    Mesh = mesh;
    Offset = offset;
    Fade = 0;
    InitVel = t4Vector(data.VelX, data.VelY, data.VelZ, 0.0f);
    ParticleData.VelX = 0.0f;
    ParticleData.VelY = 0.0f;
    ParticleData.VelZ = 0.0f;
    Emitter.start(ParticleData);
    updatePosition();
    DynamicParticleCount++;
    Complete = 0;
}

cDynamicParticleModifier::~cDynamicParticleModifier()
{
    DynamicParticleCount--;
}

// Moves the emitter with its mesh.
void cDynamicParticleModifier::updatePosition()
{
    t4Matrix mat;
    cInstanceNode::buildMeshMat(Instance, Mesh, mat);
    Pos = mat * Offset;
    Vel = mat * InitVel;
    Past.push_back({ Pos, Vel });
    size_t most = static_cast<size_t>(std::clamp(Emitter.Life * 60.0f + 2.0f, 1.0f, 600.0f));
    if (Past.size() > most * 2) {
        Past.erase(Past.begin(), Past.end() - most);
    }
}

// A fading effect lives until its last particle is gone; otherwise a negative duration plays forever.
void cDynamicParticleModifier::update()
{
    if (!Complete) {
        updatePosition();
        if (!Emitter.update(Fade == 0)) {
            Complete = 1;
        }
    }
}

void cDynamicParticleModifier::fadeEffect()
{
    Fade = 1;
}

// A finished effect saves only its state.
cHaloModifier::cHaloModifier(const tAddHaloData& data, tInstanceRecord* instance) : cEffectModifier(instance)
{
    Type = data.Type;
    Mesh = data.Mesh;
    Color = t4Vector(data.ColourR, data.ColourG, data.ColourB, data.ColourA);
    Radius = data.Radius;
    Speed = data.Speed;
    Angle = 0.0f;
    HaloCount++;
}

cHaloModifier::~cHaloModifier()
{
    HaloCount--;
}

// Turns the halo by Speed each update, starting again from 0 after a full turn either way.
void cHaloModifier::update()
{
    Angle += tickStep(Speed);
    if (Angle >= 360.0f || Angle <= -360.0f) {
        Angle = 0.0f;
    }
}

} // namespace ssx::online::ssx3::game
