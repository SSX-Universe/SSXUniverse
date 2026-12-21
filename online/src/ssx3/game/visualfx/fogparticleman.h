// Copied from SSX 3 (the decomp's src/visualfx/fogparticleman.h).
#ifndef VISUALFX_FOGPARTICLEMAN_H
#define VISUALFX_FOGPARTICLEMAN_H

#include "common.h"
#include "visualfx/lensfx.h"

namespace ssx::online::ssx3::game {

struct tParticleInstanceRecord;

// One fog sphere to draw, sorted by depth (PSP names). Size 0x8.
struct tFogSortKey {
    /* 0x0 */ int mIdx;
    /* 0x4 */ int miZ;
};

// The fog particle manager's platform-independent base (PSP name; July 17 has _$_15cFogParticleMan). Its vtable
// pointer follows miNumSphere at 0x4.
class cFogParticleMan {
public:
    cFogParticleMan();
    virtual ~cFogParticleMan() {} // out-of-line copy in inline/fogparticleman_2F7F30
    // Slot 2 (PSP name, from cPSPFogParticleMan's override).
    virtual void addFogInstance(const tParticleInstanceRecord** volumes, int count, GMClipCodes clipCodes) = 0;
    virtual void platformrender() = 0; // slot 3 (PSP name)
    void render(); // PSP name
    // Orders two sort keys by depth, farthest first (PSP name; qsort's compare function).
    static int _FogSortFuc(const void* a, const void* b);

    // PORT: the PS2 had 128 keys for 256 sprites and checked neither, so a foggy view wrote over what follows them.
    enum { kMaxSprites = 1024 };
    static tFogSortKey mSortKey[kMaxSprites];

    /* 0x0 */ int miNumSphere;
};

// One entry of the PS2 fog particle manager's 256-entry table; it has an empty constructor (cGame::loadTrack's
// inlined cPS2FogParticleMan constructor keeps the remains of the array loop). No source name.
struct tFogParticle {
    tFogParticle() {}
    /* 0x00 */ t4Vector TopLeft;     // screen corners: the projected centre minus and plus the scaled radius
    /* 0x10 */ t4Vector BottomRight;
    /* 0x20 */ float Colour[4];      // alpha, red, green, blue (0-128)
};

// The PS2 fog particle manager (cPSPFogParticleMan on the PSP; July 17 has _$_18cPS2FogParticleMan). 0x3010
// bytes (cGame::loadTrack's allocation).
class cPS2FogParticleMan : public cFogParticleMan {
public:
    virtual ~cPS2FogParticleMan() {} // out-of-line copy in inline/fogparticleman_2F7F30
    // Slot 2 (PSP name, from cPSPFogParticleMan's override): adds a sprite for each fog sphere of the volumes.
    virtual void addFogInstance(const tParticleInstanceRecord** volumes, int count, GMClipCodes clipCodes);
    virtual void platformrender(); // slot 3 (PSP name): draws the sorted sprites
    /* 0x008 */ char Unknown008[0x8];
    tFogParticle Unknown010[kMaxSprites];
};

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_FOGPARTICLEMAN_H */
