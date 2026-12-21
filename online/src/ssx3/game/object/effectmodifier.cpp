// Copied from SSX 3 (the decomp's src/object/effectmodifier.cpp).
#include "common.h"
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

cParticleModifier::cParticleModifier(tParticleData* data, tInstanceRecord* instance) : cEffectModifier(instance)
{
    ParticleData = data;
    if (Instance->m_pActiveNode) {
        Transform = *Instance->m_pActiveNode->getRootTransform();
    } else {
        Transform = Instance->m_fmTransform;
    }
    Emitter.setupEmitter(Transform, ParticleData);
    Complete = false;
    ParticleCount++;
}

// Restores a particle effect. A finished one saved only that it is complete.
cParticleModifier::~cParticleModifier()
{
    if (ParticleData) {
        delete ParticleData;
    }
    ParticleCount--;
}

// A negative duration plays forever; otherwise the effect is complete when its time runs out.
void cParticleModifier::update()
{
    if (!Complete) {
        cStaticEmitter* emitter = &Emitter;
        if (Emitter.Duration < 0.0f) {
            emitter->update(TICK_DT);
        } else {
            emitter->update(TICK_DT);
            if (Emitter.Duration <= 0.0f) {
                Complete = true;
            }
        }
    }
}

void cParticleModifier::render()
{
    if (!Complete) {
        // ONLINE: drawn with the course (TODO)
    }
}

// A finished effect saves only that it is complete.
cDynamicParticleModifier::cDynamicParticleModifier(tParticleData* data, tInstanceRecord* instance, int mesh,
                                                   const t4Vector& offset)
    : cEffectModifier(instance)
{
    ParticleData = data;
    Mesh = mesh;
    Offset = offset;
    t4Vector velocity(data->VelX, data->VelY, data->VelZ, 0.0f);
    Fade = 0;
    InitVel = velocity;
    data->VelX = 0.0f;
    data->VelY = 0.0f;
    data->VelZ = 0.0f;
    Emitter.setupEmitter(ParticleData, -1.0f);
    updatePosition();
    DynamicParticleCount++;
    Complete = 0;
}

// A finished effect saved only its state.
cDynamicParticleModifier::~cDynamicParticleModifier()
{
    if (ParticleData) {
        delete ParticleData;
    }
    DynamicParticleCount--;
}

// Moves the emitter with its mesh.
void cDynamicParticleModifier::updatePosition()
{
    t4Matrix mat;
    cInstanceNode::buildMeshMat(Instance, Mesh, mat);
    Pos = mat * Offset;
    Vel = mat * InitVel;
}

// A fading effect lives until its last particle is gone; otherwise a negative duration plays forever.
void cDynamicParticleModifier::update()
{
    if (!Complete) {
        updatePosition();
        if (Fade > 0) {
            if (Emitter.getEnabledCount() > 0) {
                Emitter.update(&Pos, &Vel, false, TICK_DT);
            } else {
                Complete = 1;
            }
        } else if (Emitter.Duration < 0.0f) {
            Emitter.update(&Pos, &Vel, true, TICK_DT);
        } else {
            Emitter.update(&Pos, &Vel, true, TICK_DT);
            if (Emitter.Duration <= 0.0f) {
                Complete = 1;
            }
        }
    }
}

void cDynamicParticleModifier::fadeEffect()
{
    Fade = 1;
}

void cDynamicParticleModifier::render()
{
    if (!Complete) {
        // ONLINE: drawn with the course (TODO)
    }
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

void cHaloModifier::render()
{
    t4Matrix transform;
    cInstanceNode::buildMeshMat(Instance, Mesh, transform);
    cObjectInterface::renderSimpleLightHalo(transform.getOffset(), Color, Type, Radius, Angle);
}

} // namespace ssx::online::ssx3::game
