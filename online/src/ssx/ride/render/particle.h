// Copied from SSX (2000)'s decomp (render/particle.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_RENDER_PARTICLE_H
#define RIDE1_RENDER_PARTICLE_H

#include "riding.h"
#include "math/vector.h"

namespace ssx::online::ssx1::ride {
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.

// A particle effect's parameters (SSX 3's tParticleData, which adds three members at the end; PSP names). Size 0xCC.
struct tParticleData {
    /* 0x00 */ int NumParticles;
    /* 0x04 */ int NumBlur;
    /* 0x08 */ float Duration; // negative plays forever
    /* 0x0C */ float Damp;
    /* 0x10 */ float Size;
    /* 0x14 */ float Life;
    /* 0x18 */ float SizeR;
    /* 0x1C */ float LifeR;
    /* 0x20 */ float BlurStep;
    /* 0x24 */ float OffX;
    /* 0x28 */ float OffY;
    /* 0x2C */ float OffZ;
    /* 0x30 */ float R0X;
    /* 0x34 */ float R0Y;
    /* 0x38 */ float R0Z;
    /* 0x3C */ float R1X;
    /* 0x40 */ float R1Y;
    /* 0x44 */ float R1Z;
    /* 0x48 */ float VelX;
    /* 0x4C */ float VelY;
    /* 0x50 */ float VelZ;
    /* 0x54 */ float R0VX;
    /* 0x58 */ float R0VY;
    /* 0x5C */ float R0VZ;
    /* 0x60 */ float R1VX;
    /* 0x64 */ float R1VY;
    /* 0x68 */ float R1VZ;
    /* 0x6C */ float R2VX;
    /* 0x70 */ float R2VY;
    /* 0x74 */ float R2VZ;
    /* 0x78 */ float ForceX;
    /* 0x7C */ float ForceY;
    /* 0x80 */ float ForceZ;
    /* 0x84 */ float StartColA;
    /* 0x88 */ float StartColR;
    /* 0x8C */ float StartColG;
    /* 0x90 */ float StartColB;
    /* 0x94 */ float EndColA;
    /* 0x98 */ float EndColR;
    /* 0x9C */ float EndColG;
    /* 0xA0 */ float EndColB;
    /* 0xA4 */ float R0A;
    /* 0xA8 */ float R0R;
    /* 0xAC */ float R0G;
    /* 0xB0 */ float R0B;
    /* 0xB4 */ float R1A;
    /* 0xB8 */ float R1R;
    /* 0xBC */ float R1G;
    /* 0xC0 */ float R1B;
    /* 0xC4 */ int TextureId;
    /* 0xC8 */ int BlendMode;
};

// The parameters and seeds of one static particle emitter, as the graphics manager draws it: slot 74 copies its 20
// quadwords into the packet. The layout and the names are SSX 3's (render/particle.h), whose version has one more
// quadword (SizeFinalDelta and three unused floats). Size 0x140.
struct tParticleEmitter {
    void init(int numParticles, int numBlur, float endTime, float blurStep, const t4Vector& force, float damp);
    void randomize();
    void setSize(float minSize, float maxSize);
    void setLife(float minLife, float maxLife);
    void setEternal();
    void setPoint(const t4Vector& point);
    void setLine(const t4Vector& start, const t4Vector& end);
    void setPlane(const t4Vector& center, const t4Vector& axis0, const t4Vector& axis1);
    void setMotion(const t4Vector& motion, float duration);
    void stopMotion();
    void setVelocity(const t4Vector& velocity, float spread);
    void setVelocity(const t4Vector& velocity, const t4Vector& range0, const t4Vector& range1, const t4Vector& range2);
    void setColour(const t4Vector& start, const t4Vector& end, const t4Vector& range0, const t4Vector& range1,
                   float duration);
    void setTime(float time);
    void step(float time);
    static float nextRand(float& seed); // returns the new seed (left in $f0)
    void stepContinous(float time);

    /* 0x00 */ int NumParticles;
    /* 0x04 */ int NumBlur;
    /* 0x08 */ float EndTime;
    /* 0x0C */ float TimeStep;
    /* 0x10 */ float SizeR;
    /* 0x14 */ float LifeR;
    /* 0x18 */ float Size0;
    /* 0x1C */ float Life0;
    /* 0x20 */ float BlurAlpha;
    /* 0x24 */ float BlurStep;
    /* 0x28 */ float SeedX0;
    /* 0x2C */ float SeedX1;
    /* 0x30 */ float SeedV0;
    /* 0x34 */ float SeedV1;
    /* 0x38 */ float SeedV2;
    /* 0x3C */ float Damp;
    /* 0x40 */ float SeedC0;
    /* 0x44 */ float SeedC1;
    /* 0x48 */ float SeedSize;
    /* 0x4C */ float SeedLife;
    /* 0x50 */ t4Vector Force;
    /* 0x60 */ t4Vector V0;
    /* 0x70 */ t4Vector Vr0;
    /* 0x80 */ t4Vector Vr1;
    /* 0x90 */ t4Vector Vr2;
    /* 0xA0 */ t4Vector Position;
    /* 0xB0 */ t4Vector Xr0;
    /* 0xC0 */ t4Vector Xr1;
    /* 0xD0 */ t4Vector Xi;
    /* 0xE0 */ t4Vector C0;
    /* 0xF0 */ t4Vector Cr0;
    /* 0x100 */ t4Vector Cr1;
    /* 0x110 */ t4Vector Ct;
    /* 0x120 */ t4Vector UpperUV;
    /* 0x130 */ t4Vector LowerUV;
};

} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_RENDER_PARTICLE_H */
