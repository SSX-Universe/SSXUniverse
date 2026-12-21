// Copied from SSX 3 (the decomp's src/render/particle.h).
#ifndef RENDER_PARTICLE_H
#define RENDER_PARTICLE_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

struct tParticleData;
class cBxReplayFrame;

// The parameters and seeds of one emitter. Size 0x150; only the constructor is used so far.
struct tParticleEmitter {
    tParticleEmitter() { randomize(); } // ONLINE: every emitter has seeds of its own
    void randomize();
    void init(int numParticles, int numBlur, float endTime, float blurStep, const t4Vector& force, float damp);
    void setupEmitter(const t4Matrix& transform, const tParticleData* data, tBoundBox& box, float unknown);
    void calcBoundBox(tBoundBox& box);
    void setTime(float time);
    void stopMotion();
    void step(float time);
    void stepContinous(float time);
    void setLife(float minLife, float maxLife);
    void setSize(float size, float finalSize, float sizeRandom);
    void setPlane(const t4Vector& center, const t4Vector& axis0, const t4Vector& axis1);
    void setColour(const t4Vector& start, const t4Vector& end, const t4Vector& range0, const t4Vector& range1,
                   float duration);
    void setEternal();
    void setPoint(const t4Vector& point);
    void setLine(const t4Vector& start, const t4Vector& end);
    void setMotion(const t4Vector& motion, float duration);
    void setVelocity(const t4Vector& velocity, float spread);
    void setVelocity(const t4Vector& velocity, const t4Vector& range0, const t4Vector& range1,
                     const t4Vector& range2);
    void setForce(const t4Vector& force) { Force = force / Damp / Damp; }
    // Advances a random seed with the VU0 R register.
    static float nextRand(float& seed); // returns the new seed (left in $f0)

    /* 0x00 */ int NumParticles;
    /* 0x04 */ int NumBlur;
    /* 0x08 */ float EndTime;
    /* 0x0C */ float TimeStep;
    /* 0x10 */ float SizeR;
    /* 0x14 */ float LifeR;
    /* 0x18 */ float Size0;
    /* 0x1C */ float Life0;
    /* 0x20 */ float SizeFinalDelta;
    /* 0x24 */ float Dummy1;
    /* 0x28 */ float Dummy2;
    /* 0x2C */ float Dummy3;
    /* 0x30 */ float BlurAlpha;
    /* 0x34 */ float BlurStep;
    /* 0x38 */ float SeedX0;
    /* 0x3C */ float SeedX1;
    /* 0x40 */ float SeedV0;
    /* 0x44 */ float SeedV1;
    /* 0x48 */ float SeedV2;
    /* 0x4C */ float Damp;
    /* 0x50 */ float SeedC0;
    /* 0x54 */ float SeedC1;
    /* 0x58 */ float SeedSize;
    /* 0x5C */ float SeedLife;
    /* 0x60 */ t4Vector Force;
    /* 0x70 */ t4Vector V0;
    /* 0x80 */ t4Vector Vr0;
    /* 0x90 */ t4Vector Vr1;
    /* 0xA0 */ t4Vector Vr2;
    /* 0xB0 */ t4Vector Position; // the emitter's position (cStaticEmitter::getPosition in the PSP build)
    /* 0xC0 */ t4Vector Xr0;
    /* 0xD0 */ t4Vector Xr1;
    /* 0xE0 */ t4Vector Xi;
    /* 0xF0 */ t4Vector C0;
    /* 0x100 */ t4Vector Cr0; // w: the alpha an avalanche node's emitter is faded by
    /* 0x110 */ t4Vector Cr1;
    /* 0x120 */ t4Vector Ct;
    /* 0x130 */ t4Vector UpperUV;
    /* 0x140 */ t4Vector LowerUV;
};

// An emitter whose particles are computed in one go. The PS2 bools are 4 bytes, so m_initialized takes up
// 0xC..0x10 and the vtable pointer follows the members at 0x18C. Size 0x190.
class cStaticEmitter {
public:
    cStaticEmitter();
    void update(float elapsed);
    virtual ~cStaticEmitter();
    void setupEmitter(const t4Matrix& transform, const tParticleData* data);
    // 0 stops the emitter without changing its duration.
    void setTime(float duration);
    void render();
    // Draws with the bounding box and position replaced.
    void render(const tBoundBox& box, const t4Vector& position);
    const tBoundBox& getBoundBox() const { return BoundBox; }
    const t4Vector& getPosition() const { return Emitter.Position; }
    void setPosition(const t4Vector& position) { Emitter.Position = position; }

    /* 0x000 */ float Duration;
    /* 0x004 */ int TextureId;
    /* 0x008 */ int BlendMode;
    /* 0x00C */ bool m_initialized;
    /* 0x010 */ tParticleEmitter Emitter;
    /* 0x160 */ tBoundBox BoundBox;
    /* 0x180 */ int mNumFlipTextures;
    /* 0x184 */ float mCurrentFlipTexture;
    /* 0x188 */ float mFlipTextureRate;
    // vtable pointer at 0x18C
};

// Base of the particle emitters whose particles are simulated each frame. Same offsets as the PSP build up
// to m_initialized; the PS2 bools are 4 bytes, so m_numSubEmitters is at 0x178 (PSP 0x174), and the vtable
// pointer lands at 0x1F8. Only the members used by decompiled code are declared.
class cBaseClass_DynamicEmitter {
public:
    cBaseClass_DynamicEmitter();
    void updateBASE(const t4Vector* position, const t4Vector* velocity, bool enabled, float time);
    const tParticleEmitter& getBaseEmitter() const { return m_emitter; }
    void setSeed(float seed) { m_emitter.SeedX0 = seed; }
    // Sub-emitter i counted from the newest; updateBASE fills the ring backwards from m_subEmitterId.
    t4Vector getSubEmitterPosition(int i) const
    {
        return m_positions[(i + m_subEmitterId + 1) % m_numSubEmitters];
    }
    t4Vector getSubEmitterVelocity(int i) const
    {
        return m_velocities[(i + m_subEmitterId + 1) % m_numSubEmitters];
    }
    void getSubEmitterPositionVelocity(int i, const t4Vector*& position, const t4Vector*& velocity) const
    {
        int index = (i + m_subEmitterId + 1) % m_numSubEmitters;
        position = &m_positions[index];
        velocity = &m_velocities[index];
    }
    void getSubEmitterPositionVelocity(int i, t4Vector& position, t4Vector& velocity) const
    {
        int index = (i + m_subEmitterId + 1) % m_numSubEmitters;
        position = m_positions[index];
        velocity = m_velocities[index];
    }
    int numSubEmitters() const { return m_numSubEmitters; }
    int subEmitterId() const { return m_subEmitterId; }
    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled) { m_enabled = enabled; }
    int getEnabledCount() const { return m_enabledCount; }
    virtual void purge(bool full);
    virtual void reset();
    virtual void setupEmitter(const tParticleData* data, float time);
    virtual ~cBaseClass_DynamicEmitter();
    virtual void Allocate();
    // 0 stops the emitter without changing its duration.
    void setTime(float duration);

    /* 0x000 */ float Duration;
    /* 0x004 */ int TextureId;
    /* 0x008 */ int BlendMode;
    /* 0x00C */ int mNumFlipTextures;
    /* 0x010 */ float mCurrentFlipTexture;
    /* 0x014 */ float mFlipTextureRate;
    /* 0x020 */ tParticleEmitter m_emitter;
    /* 0x170 */ bool m_initialized;
    /* 0x174 */ bool m_enabled;
    /* 0x178 */ int m_numSubEmitters;
    /* 0x17C */ int m_subEmitterId;
    /* 0x180 */ tBoundBox m_boundBox;
    /* 0x1A0 */ t4Vector* m_positions;
    /* 0x1A4 */ t4Vector* m_velocities;
    /* 0x1B0 */ t4Vector m_currPosition;
    /* 0x1C0 */ t4Vector m_currVelocity;
    /* 0x1D0 */ t4Vector m_currColour;
    /* 0x1E0 */ int m_enabledCount;
    /* 0x1F8 */ // vtable pointer
    // Size 0x200: tParticleEmitter holds a t4Vector, so the class is 16-byte aligned and padded to 0x200.
};

// A dynamic emitter. Only what decompiled code uses is declared.
class cDynamicEmitter : public cBaseClass_DynamicEmitter {
public:
    void update(const t4Vector* position, const t4Vector* velocity, bool enabled, float time)
    {
        updateBASE(position, velocity, enabled, time);
    }
    // ONLINE: drawn by drawParticles (visualfx/fxworld.h).
};

// A dynamic emitter whose particles each have a colour.
// A particle colour as bytes (the real name isn't known; the PSP build keeps t4Vector colours). The empty constructor is
// retail's: Allocate runs an empty constructor loop over the array.
struct tByteColour {
    tByteColour() {}
    tByteColour(unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha)
        : r(red), g(green), b(blue), a(alpha)
    {
    }

    /* 0x0 */ unsigned char r;
    /* 0x1 */ unsigned char g;
    /* 0x2 */ unsigned char b;
    /* 0x3 */ unsigned char a;
};

class cDynamicColourEmitter : public cBaseClass_DynamicEmitter {
public:
    cDynamicColourEmitter();
    virtual ~cDynamicColourEmitter();
    virtual void purge(bool full);
    virtual void reset();
    virtual void Allocate();
    void render(int layer); // ONLINE: in visualfx/avalanche.cpp, which has the game's graphics

    // colour defaults to m_currColour; a colour passed in replaces it.
    void update(const t4Vector* position, const t4Vector* velocity, const t4Vector* colour, bool enabled,
                float time);
    // PSP names (the PSP returns t4Vector colours): the colour-ring versions of the base class's sub-emitter
    // accessors. Retail's out-of-line copies are in inline/particle_3965C0, in this order.
    void getSubEmitterPositionVelocityColour(int i, const t4Vector*& position, const t4Vector*& velocity,
                                             const tByteColour*& colour) const
    {
        int index = (i + m_subEmitterId + 1) % m_numSubEmitters;
        position = &m_positions[index];
        velocity = &m_velocities[index];
        colour = &m_colours[index];
    }
    void getSubEmitterPositionVelocityColour(int i, t4Vector& position, t4Vector& velocity, tByteColour& colour) const
    {
        int index = (i + m_subEmitterId + 1) % m_numSubEmitters;
        position = m_positions[index];
        velocity = m_velocities[index];
        colour = m_colours[index];
    }
    tByteColour getSubEmitterColour(int i) const
    {
        return m_colours[(i + m_subEmitterId + 1) % m_numSubEmitters];
    }

    /* 0x200 */ bool m_IsAvalanche;
    /* 0x204 */ tByteColour* m_colours; // t4Vector* in the PSP build
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_PARTICLE_H */
