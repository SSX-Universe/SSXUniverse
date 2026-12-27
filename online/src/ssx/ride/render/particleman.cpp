// Copied from SSX (2000)'s decomp (render/particleman.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include <string.h>
#include "math/eamath.h"
#include "render/particleman.h"
#include "math/vector2.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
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
    ASSERT(FreeCount + UsedCount == MAX_DYNAMIC_PARTICLES);
    ActiveSlots = 0;
    tDynamicParticle* pool = Pool;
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
    if (!FreeCount) {
        return 0;
    }
    tDynamicParticle* particle = FreeList;
    FreeList = FreeList->Next;
    if (FreeList != 0) {
        FreeList->Prev = 0;
    }
    FreeCount--;
    UsedCount++;
    return particle;
}

int cParticleMan::freeParticle(tDynamicParticle* particle)
{
    ASSERT(FreeCount < MAX_DYNAMIC_PARTICLES);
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

// Returns -1 if all slots are taken. The rider's hands (ai/boarderrender.cpp) don't check for that and use it as
// an index.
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
    tParticleSlot* slot = &Slots[i];
    slot->Active = 1;
    slot->Count = 0;
    slot->Head = 0;
    MEM_copy(&slot->Settings, settings, sizeof(tParticleSettings));
    return index;
}

tParticleSettings* cParticleMan::getSettings(int index)
{
    if (index < 0 || index >= MAX_PARTICLE_SLOTS) {
        return 0;
    }
    ASSERT(ActiveSlots);
    ASSERT(index >= 0 && index < MAX_PARTICLE_SLOTS);
    ASSERT(Slots[index].Active == 1);
    if (index < 0 || index >= MAX_PARTICLE_SLOTS || !Slots[index].Active) {
        return 0;
    }
    return &Slots[index].Settings;
}

// Takes a slot's particles away and frees the slot.
int cParticleMan::removeSlot(int index)
{
    if (index < 0 || index >= MAX_PARTICLE_SLOTS) {
        return 0;
    }
    ASSERT(ActiveSlots);
    ASSERT(index >= 0 && index < MAX_PARTICLE_SLOTS);
    ASSERT(Slots[index].Active == 1);
    if (!ActiveSlots) {
        return 0;
    }
    if (!Slots[index].Active) {
        return 1;
    }
    if (Slots[index].Count) {
        ASSERT(Slots[index].Head);
        tDynamicParticle* particle = Slots[index].Head;
        while (particle) {
            tDynamicParticle* next = particle->Next;
            freeParticle(particle);
            particle = next;
        }
        Slots[index].Count = 0;
        Slots[index].Head = 0;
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
    ASSERT(ActiveSlots);
    ASSERT(index >= 0 && index < MAX_PARTICLE_SLOTS);
    ASSERT(Slots[index].Active == 1);
    if (!ActiveSlots || !Slots[index].Active) {
        return 0;
    }
    tParticleSlot* slot = &Slots[index];
    tParticleSettings* settings = &slot->Settings;
    slot->PortGlow = position;
    if (!tickFrame60()) { // PORT: the particles go on by 60ths of a second (ps2/tick.h)
        return 1;
    }
    slot->Settings.LastPosition = slot->Settings.Position;
    slot->Settings.Position = position;
    settings->Position.Vector.W = 1.0f;
    slot->Settings.Velocity = velocity + 0.14930607f * (position - slot->Settings.LastPosition - velocity);
    settings->Velocity.Vector.W = 1.0f;
    tDynamicParticle* particle = slot->Head;
    while (particle) {
        if (particle->Life == 0) {
            if (!particle->Prev) {
                ASSERT(slot->Head == particle);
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
            // ONLINE: retail goes on to move the freed particle and to follow its Next, and leaves Count as it was
            tDynamicParticle* next = particle->Next;
            freeParticle(particle);
            slot->Count--;
            particle = next;
            continue;
        }
        particle->Colour += particle->ColourStep;
        particle->Size += particle->SizeStep;
        particle->LastPosition = particle->Position;
        particle->Velocity = particle->Velocity * slot->Settings.Damp;
        particle->Position += particle->Velocity + slot->Settings.Force;
        particle->Position.Vector.W = 1.0f;
        particle->Life--;
        particle = particle->Next;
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
        particle->SizeStep = (endSize - startSize) * step;
        particle->Size = startSize;
        particle->Prev = 0;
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
    ASSERT(ActiveSlots);
    ASSERT(index >= 0 && index < MAX_PARTICLE_SLOTS);
    ASSERT(Slots[index].Active == 1);
    if (!ActiveSlots || !Slots[index].Active) {
        return 0;
    }
    tParticleSlot* slot = &Slots[index];
    tDynamicParticle* particle = slot->Head;
    gGraphicsMan.BoarderRenderSetTexture(gApplication.getGame()->EffectsLoader->Textures[28], 1);
    gGraphicsMan.setMoved(moved); // ONLINE
    gGraphicsMan.DrawSprite(slot->PortGlow, t2Vector(18.871937f, 18.871937f), t2Vector(0.0f, 0.0f),
                  t2Vector(0.5f, 0.5f),
                  tARGB(slot->Settings.Brightness * 1.6129689f + 0.37703115f, 0.9979741f, 0.998004f, 0.9905221f));
    gGraphicsMan.BoarderRenderSetTexture(slot->Settings.TextureId, 1);
    while (particle) {
        gGraphicsMan.setMoved(particle->Position - particle->LastPosition);
        gGraphicsMan.DrawSprite(particle->Position, t2Vector(particle->Size, particle->Size), t2Vector(0.0f, 0.0f),
                      t2Vector(1.0f, 1.0f),
                      tARGB(particle->Colour.Vector.X, particle->Colour.Vector.Y, particle->Colour.Vector.Z,
                            particle->Colour.Vector.W));
        particle = particle->Next;
    }
    gGraphicsMan.clearMoved();
    return 1;
}

} // namespace ssx::online::ssx1::ride
