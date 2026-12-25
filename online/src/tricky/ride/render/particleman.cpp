// Copied from SSX Tricky's decomp (render/particleman.cpp): changed only to run in SSX Online (// ONLINE:).
#include "render/particleman.h"
#include "math/vector2.h"
#include "outside.h"
#include "render/graphicsman.h"

namespace ssx::online::tricky::ride {
cParticleMan::cParticleMan()
{
    ActiveSlots = 0;
    int i;
    for (i = MAX_PARTICLE_SLOTS - 1; i >= 0; i--) {
        Slots[i].Active = 0;
    }
    tDynamicParticle* pool = new tDynamicParticle[MAX_DYNAMIC_PARTICLES];
    Pool = pool;
    FreeCount = MAX_DYNAMIC_PARTICLES;
    FreeList = pool;
    UsedCount = 0;
    pool[0].Prev = 0;
    for (i = 0; i < MAX_DYNAMIC_PARTICLES - 1; i++) {
        pool[i].Next = &pool[i + 1];
        pool[i + 1].Prev = &pool[i];
    }
    pool[MAX_DYNAMIC_PARTICLES - 1].Next = 0;
}

cParticleMan::~cParticleMan()
{
    tDynamicParticle* pool = Pool;
    ActiveSlots = 0;
    int i;
    for (i = MAX_PARTICLE_SLOTS - 1; i >= 0; i--) {
        Slots[i].Active = 0;
    }
    if (pool) {
        delete[] pool;
    }
    Pool = 0;
}


tDynamicParticle* cParticleMan::allocParticle()
{
    int count = FreeCount;
    if (!count) {
        return 0;
    }
    tDynamicParticle* particle = FreeList;
    FreeList = FreeList->Next;
    if (FreeList != 0) {
        FreeList->Prev = 0;
    }
    FreeCount = count - 1;
    UsedCount++;
    return particle;
}

int cParticleMan::freeParticle(tDynamicParticle* particle)
{
    if (FreeList) {
        particle->Next = FreeList;
        FreeList->Prev = particle;
    } else {
        particle->Next = 0;
    }
    particle->Prev = 0;
    FreeList = particle;
    FreeCount++;
    UsedCount--;
    return 1;
}

// Returns -1 if all slots are taken. The rider's hands (ai/boarderrender.cpp) don't check for that and use it as an index.
int cParticleMan::addSlot(const tParticleSettings* settings)
{
    if (ActiveSlots >= MAX_PARTICLE_SLOTS) {
        return -1;
    }
    ActiveSlots++;
    int index = -1;
    int i;
    for (i = 0; i < MAX_PARTICLE_SLOTS; i++) {
        if (!Slots[i].Active) {
            index = i;
            break;
        }
    }
    if (index < 0) { // PORT: the count says there is room but every slot is in use: retail wrote past the last one
        ActiveSlots--;
        return -1;
    }
    tParticleSlot* slot = &Slots[i];
    slot->Active = 1;
    slot->Count = 0;
    slot->Head = 0;
    MEM_copy(&slot->Settings, settings, sizeof(tParticleSettings));
    slot->PortGlow = slot->Settings.Position;
    return index;
}

tParticleSettings* cParticleMan::getSettings(int index)
{
    // It should be >=: there is no slot with this index.
    if (index < 0 || index >= MAX_PARTICLE_SLOTS || !Slots[index].Active) { // PORT: as it should be
        return 0;
    }
    return &Slots[index].Settings;
}

int cParticleMan::removeSlot(int index)
{
    if (index < 0 || index >= MAX_PARTICLE_SLOTS) {
        return 0;
    }
    if (!ActiveSlots) {
        return 0;
    }
    if (!Slots[index].Active) {
        return 1;
    }
    if (Slots[index].Count) {
        tDynamicParticle* particle = Slots[index].Head;
        while (particle) {
            tDynamicParticle* next = particle->Next;
            freeParticle(particle);
            Slots[index].Count--;
            particle = next;
        }
        Slots[index].Head = 0;
        Slots[index].Count = 0;
    }
    ActiveSlots--;
    Slots[index].Active = 0;
    return 1;
}

// Moves an emitter to position, moves its particles on a tick, removes those whose time is up and makes new ones.
int cParticleMan::updateSlot(int index, const t4Vector& position, const t4Vector& velocity)
{
    if (index < 0 || index >= MAX_PARTICLE_SLOTS) {
        return 0;
    }
    if (!ActiveSlots || !Slots[index].Active) {
        return 0;
    }
    tParticleSlot* slot = &Slots[index];
    tParticleSettings* settings = &slot->Settings;
    slot->PortGlow = position;
    slot->PortGlow.Vector.W = 1.0f;
    if (!tickFrame60()) {
        return 1;
    }
    slot->Settings.LastPosition = slot->Settings.Position;
    slot->Settings.Position = position;
    slot->Settings.Position.Vector.W = 1.0f;
    // The given velocity, drawn a little towards how far the emitter has really moved.
    slot->Settings.Velocity = velocity + 0.14930607f * (position - slot->Settings.LastPosition - velocity);
    slot->Settings.Velocity.Vector.W = 1.0f;
    tDynamicParticle* particle = slot->Head;
    while (particle) {
        if (particle->Life == 0) {
            if (!particle->Prev) {
                if (particle->Next) {
                    particle->Next->Prev = 0;
                }
                slot->Head = particle->Next;
            } else if (!particle->Next) {
                particle->Prev->Next = 0;
            } else {
                particle->Prev->Next = particle->Next;
                particle->Next->Prev = particle->Prev;
            }
            tDynamicParticle* next = particle->Next;
            freeParticle(particle);
            particle = next;
            slot->Count--;
        } else {
            particle->Colour += particle->ColourStep;
            particle->Size += particle->SizeStep;
            particle->LastPosition = particle->Position;
            particle->Velocity = particle->Velocity * slot->Settings.Damp;
            particle->Position += particle->Velocity + slot->Settings.Force;
            particle->Position.Vector.W = 1.0f;
            particle->Life--;
            particle = particle->Next;
        }
    }
    float amount = settings->Count + settings->CountR * FXfrand(-1.0f, 1.0f) + settings->CountRest;
    int count = static_cast<int>(amount);
    settings->CountRest = amount - static_cast<float>(count);
    for (int i = 0; i < count; i++) {
        int life = settings->Life + static_cast<int>(settings->LifeR * FXfrand(-1.0f, 1.0f));
        float startSize = settings->StartSize + settings->StartSizeR * FXfrand(-1.0f, 1.0f);
        // Taken here to keep the order of the random numbers.
        float endSize = settings->EndSize + settings->EndSizeR * FXfrand(-1.0f, 1.0f);
        t4Vector startColour;
        t4Vector endColour;
        startColour = settings->StartColour + settings->StartColourR * FXfrand(-1.0f, 1.0f);
        endColour = settings->EndColour + settings->EndColourR * FXfrand(-1.0f, 1.0f);
        particle = allocParticle();
        if (!particle) {
            return 1;
        }
        particle->Life = life;
        float step = 1.0f / static_cast<float>(life);
        particle->Colour = startColour;
        particle->StartColour = startColour;
        particle->ColourStep = (endColour - startColour) * step;
        particle->Velocity = settings->Velocity;
        particle->Position = settings->Position;
        particle->LastPosition = settings->Position;
        particle->Prev = 0;
        particle->SizeStep = (endSize - startSize) * step;
        particle->Size = startSize;
        particle->Next = slot->Head;
        if (slot->Head) {
            slot->Head->Prev = particle;
        }
        slot->Head = particle;
        slot->Count++;
    }
    return 1;
}

// Draws an emitter: a glow at its position, then its particles.
int cParticleMan::renderSlot(int index, const t4Vector& moved)
{
    if (index < 0 || index >= MAX_PARTICLE_SLOTS) {
        return 0;
    }
    if (!ActiveSlots || !Slots[index].Active) {
        return 0;
    }
    tParticleSlot* slot = &Slots[index];
    tDynamicParticle* particle = slot->Head;
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    graphics->SetTexture(cAppMan::TheAppMan->EffectsLoader->Textures[FXTEX_LENS], 0);
    const t4Vector& glow = slot->PortGlow;
    graphics->setMoved(moved); // ONLINE
    graphics->DrawSprite(glow, t2Vector(18.871937f, 18.871937f), t2Vector(0.0f, 0.0f), t2Vector(0.5f, 0.5f),
                         tARGB(slot->Settings.Alpha * 1.6129689f + 0.37703115f, 0.9979741f, 0.998004f, 0.9905221f));
    graphics->SetTexture(slot->Settings.TextureId, 0);
    while (particle) {
        graphics->setMoved(particle->Position - particle->LastPosition);
        graphics->DrawSprite(particle->Position, t2Vector(particle->Size, particle->Size), t2Vector(0.0f, 0.0f),
                             t2Vector(1.0f, 1.0f),
                             tARGB(particle->Colour.Vector.X, particle->Colour.Vector.Y, particle->Colour.Vector.Z,
                                   particle->Colour.Vector.W));
        particle = particle->Next;
    }
    graphics->clearMoved();
    return 1;
}

} // namespace ssx::online::tricky::ride
