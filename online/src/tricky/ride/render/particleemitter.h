// Copied from SSX Tricky's decomp (render/particle.h): changed only to run in SSX Online (// ONLINE:); the emitter alone.
#ifndef RIDE_RENDER_PARTICLEEMITTER_H
#define RIDE_RENDER_PARTICLEEMITTER_H

#include "riding.h"

namespace ssx::online::tricky::ride {
// The parameters and seeds of one static particle emitter, as VU1 draws it: RenderParticleEmitter copies it
// into the packet whole. X is the place, V the velocity and C the colour: 0 is the value a particle starts from, r0 to r2 are
// ranges that are scaled by its seeds, Xi is the step from particle to particle and Ct the change over time.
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
    static float nextRand(float& seed);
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

} // namespace ssx::online::tricky::ride

#endif /* RIDE_RENDER_PARTICLEEMITTER_H */
