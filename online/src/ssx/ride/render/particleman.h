// Copied from SSX (2000)'s decomp (render/particleman.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_RENDER_PARTICLEMAN_H
#define RIDE1_RENDER_PARTICLEMAN_H

#include "riding.h"
#include "math/vector.h"

namespace ssx::online::ssx1::ride {
// From the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829), reworked for this game.

// Descriptive names.
// ONLINE: both hands of everybody in a race (12 in the game), and as many particles as one lives and is made for a hand
#define MAX_PARTICLE_SLOTS (kMaxRiders * 2)
#define MAX_DYNAMIC_PARTICLES (MAX_PARTICLE_SLOTS * 32)

// The allocation labelled "dynamic particles" holds 500 linked records of 0x80 bytes.
// Descriptive names, the members' too, from what updateSlot does with them.
struct tDynamicParticle {
    /* 0x00 */ tDynamicParticle* Prev;
    /* 0x04 */ tDynamicParticle* Next;
    /* 0x10 */ t4Vector Position;
    /* 0x20 */ t4Vector LastPosition;
    /* 0x30 */ t4Vector Velocity;
    /* 0x40 */ int Life; // the ticks it has left
    /* 0x44 */ float Size;
    /* 0x48 */ float SizeStep;
    /* 0x50 */ t4Vector Colour;
    /* 0x60 */ t4Vector StartColour;
    /* 0x70 */ t4Vector ColourStep;
};

// Descriptive names, as above. Size 0xE0.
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
    /* 0xD0 */ float Brightness;
};

// descriptive name
struct tParticleSlot {
    /* 0x00 */ int Active;
    /* 0x04 */ tDynamicParticle* Head;
    /* 0x08 */ int Count;
    /* 0x10 */ tParticleSettings Settings;
    t4Vector PortGlow; // PORT (SSX Tricky's): where the glow is: the emitter moves 60 times a second, this at every update
};

class cParticleMan { // ONLINE: no node
public:
    cParticleMan();
    virtual ~cParticleMan();
    tDynamicParticle* allocParticle();
    int freeParticle(tDynamicParticle* particle);
    int addSlot(const tParticleSettings* settings);
    tParticleSettings* getSettings(int index);
    int removeSlot(int index);
    int updateSlot(int index, const t4Vector& position, const t4Vector& velocity);
    int renderSlot(int index, const t4Vector& moved); // ONLINE: how far the emitter came in the last step

    /* 0x00C */ int ActiveSlots;
    /* 0x010 */ tParticleSlot Slots[MAX_PARTICLE_SLOTS];
    /* 0xB50 */ tDynamicParticle* Pool;
    /* 0xB54 */ int FreeCount;
    /* 0xB58 */ tDynamicParticle* FreeList;
    /* 0xB5C */ int UsedCount;
};
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_RENDER_PARTICLEMAN_H */
