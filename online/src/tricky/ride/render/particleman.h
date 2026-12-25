// Copied from SSX Tricky's decomp (render/particleman.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_RENDER_PARTICLEMAN_H
#define RIDE_RENDER_PARTICLEMAN_H

#include "riding.h"
#include "ai/riderstats.h"
#include "main/gamedata.h"

namespace ssx::online::tricky::ride {
// Descriptive names, the members' too: one particle of an emitter that moves.
struct tDynamicParticle {
    /* 0x00 */ tDynamicParticle* Prev;
    /* 0x04 */ tDynamicParticle* Next;
    /* 0x10 */ t4Vector Position;
    /* 0x20 */ t4Vector LastPosition;
    /* 0x30 */ t4Vector Velocity;
    /* 0x40 */ int Life; // the ticks it has left
    /* 0x44 */ float Size;
    /* 0x48 */ float SizeStep;
    /* 0x50 */ t4Vector Colour; // the alpha first
    /* 0x60 */ t4Vector StartColour;
    /* 0x70 */ t4Vector ColourStep;
};

// Descriptive names: how an emitter makes its particles. A member with an R at its end is how much the one before varies.
struct tParticleSettings {
    /* 0x00 */ float Count; // the particles made in a tick, and how much that varies
    /* 0x04 */ float CountR;
    /* 0x08 */ float CountRest; // the fraction left for the next tick
    /* 0x0C */ int Life;
    /* 0x10 */ int LifeR;
    /* 0x20 */ t4Vector StartColour;
    /* 0x30 */ t4Vector StartColourR;
    /* 0x40 */ t4Vector EndColour;
    /* 0x50 */ t4Vector EndColourR;
    /* 0x60 */ float StartSize;
    /* 0x64 */ float StartSizeR;
    /* 0x68 */ float EndSize;
    /* 0x6C */ float EndSizeR;
    /* 0x70 */ float Damp; // what a particle keeps of its velocity in a tick
    /* 0x80 */ t4Vector Force;
    /* 0x90 */ int TextureId;
    /* 0xA0 */ t4Vector Position;
    /* 0xB0 */ t4Vector LastPosition;
    /* 0xC0 */ t4Vector Velocity;
    /* 0xD0 */ float Alpha;
};

// Descriptive name: an emitter and its particles.
struct tParticleSlot {
    /* 0x00 */ int Active;
    /* 0x04 */ tDynamicParticle* Head;
    /* 0x08 */ int Count;
    /* 0x10 */ tParticleSettings Settings;
    t4Vector PortGlow; // PORT: where the glow is: the emitter moves 60 times a second, this at every update
};

// Descriptive names.
// ONLINE: both hands of everybody in a race, and as many particles as one lives and is made for a hand
#define MAX_PARTICLE_SLOTS (kMaxRiders * 2)
#define MAX_DYNAMIC_PARTICLES (MAX_PARTICLE_SLOTS * 32)

// The emitters that move, and their particles.
class cParticleMan { // ONLINE: no node
public:
    cParticleMan();
    virtual ~cParticleMan();
    // Descriptive name: Takes a particle from the free list, or returns 0 if it's empty.
    tDynamicParticle* allocParticle();
    // Descriptive name: Puts a particle back in the free list.
    int freeParticle(tDynamicParticle* particle);
    // Descriptive name: Copies the settings into a free emitter slot and returns its index, or -1.
    int addSlot(const tParticleSettings* settings);
    // Descriptive name: Returns the settings of an active emitter slot.
    tParticleSettings* getSettings(int index);
    // Descriptive name: Frees the particles of an emitter slot and the slot.
    int removeSlot(int index);
    // Descriptive name: Moves an emitter slot to a position and updates its particles.
    int updateSlot(int index, const t4Vector& position, const t4Vector& velocity);
    // Descriptive name: Draws the particles of an emitter slot.
    int renderSlot(int index, const t4Vector& moved); // ONLINE: how far the emitter came in the last step

    /* 0x00C */ int ActiveSlots;
    /* 0x010 */ tParticleSlot Slots[MAX_PARTICLE_SLOTS];
    /* 0xB50 */ tDynamicParticle* Pool;
    /* 0xB54 */ int FreeCount;
    /* 0xB58 */ tDynamicParticle* FreeList;
    /* 0xB5C */ int UsedCount;
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_RENDER_PARTICLEMAN_H */
