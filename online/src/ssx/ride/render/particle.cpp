// Copied from SSX (2000)'s decomp (render/particle.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "math/eamath.h"
#include "math/matrix.h"
#include "render/particle.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// Descriptive file name (the real one isn't known; SSX Tricky's decomp has the same code as _Unknown/tu_001D50B0).

void tParticleEmitter::init(int numParticles, int numBlur, float endTime, float blurStep, const t4Vector& force,
                            float damp)
{
    NumParticles = numParticles;
    TimeStep = endTime * damp / static_cast<float>(numParticles);
    Force = force / damp / damp;
    Damp = damp;
    NumBlur = numBlur;
    BlurAlpha = 1.0f / static_cast<float>(numBlur);
    BlurStep = blurStep * damp;
    UpperUV = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    LowerUV = t4Vector(1.0f, 1.0f, 0.0f, 0.0f);
}

// Picks new random seeds, each in [1, 2).
void tParticleEmitter::randomize()
{
    SeedX0 = FXfrand(1.0f) + 1.0f;
    SeedX1 = FXfrand(1.0f) + 1.0f;
    SeedV0 = FXfrand(1.0f) + 1.0f;
    SeedV1 = FXfrand(1.0f) + 1.0f;
    SeedV2 = FXfrand(1.0f) + 1.0f;
    SeedC0 = FXfrand(1.0f) + 1.0f;
    SeedC1 = FXfrand(1.0f) + 1.0f;
    SeedSize = FXfrand(1.0f) + 1.0f;
    SeedLife = FXfrand(1.0f) + 1.0f;
}

void tParticleEmitter::setSize(float minSize, float maxSize)
{
    SizeR = maxSize - minSize;
    Size0 = minSize - SizeR;
}

void tParticleEmitter::setLife(float minLife, float maxLife)
{
    LifeR = (maxLife - minLife) * Damp;
    Life0 = minLife * Damp - LifeR;
}

void tParticleEmitter::setEternal()
{
    LifeR = 0.0f;
    Life0 = 1.0e20f;
}

void tParticleEmitter::setPoint(const t4Vector& point)
{
    Position = point;
    Xr0 = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    Xr1 = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
}

void tParticleEmitter::setLine(const t4Vector& start, const t4Vector& end)
{
    Position = 2.0f * start - end;
    Xr0 = end - start;
    Xr1 = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
}

// Particles start on the plane around center spanned by the two axes.
void tParticleEmitter::setPlane(const t4Vector& center, const t4Vector& axis0, const t4Vector& axis1)
{
    Position = center - 3.0f * (axis0 + axis1);
    Xr0 = 2.0f * axis0;
    Xr1 = 2.0f * axis1;
}

void tParticleEmitter::setMotion(const t4Vector& motion, float duration)
{
    Xi = TimeStep * motion / (duration * Damp);
}

void tParticleEmitter::stopMotion()
{
    Xi = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
}

// A random cone around velocity: spread is the half-width as a fraction of the speed.
void tParticleEmitter::setVelocity(const t4Vector& velocity, float spread)
{
    V0 = velocity / Damp;
    float speed = ~V0; // named for the match
    t4Vector side = !(velocity.x() != 0.0f ? velocity % t4Vector(0.0f, 1.0f, 0.0f, 0.0f)
                                           : velocity % t4Vector(1.0f, 0.0f, 0.0f, 0.0f));
    Vr0 = side * spread * speed;
    Vr1 = V0 % side * spread;
    Vr2 = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    V0 -= 1.5f * (Vr0 + Vr1 + Vr2);
}

// The random numbers are from 1 to 2, so 1.5 times the ranges is taken off: the velocities lie around velocity.
void tParticleEmitter::setVelocity(const t4Vector& velocity, const t4Vector& range0, const t4Vector& range1,
                                   const t4Vector& range2)
{
    V0 = velocity / Damp;
    Vr0 = range0 / Damp;
    Vr1 = range1 / Damp;
    Vr2 = range2 / Damp;
    V0 = velocity / Damp - 1.5f * (Vr0 + Vr1 + Vr2);
}

void tParticleEmitter::setColour(const t4Vector& start, const t4Vector& end, const t4Vector& range0,
                                 const t4Vector& range1, float duration)
{
    C0 = start - 1.5f * (range0 + range1);
    Ct = (end - start) / (duration * Damp);
    Cr0 = range0;
    Cr1 = range1;
}

void tParticleEmitter::setTime(float time)
{
    EndTime = time * Damp;
}

void tParticleEmitter::step(float time)
{
    EndTime += time * Damp;
}

float tParticleEmitter::nextRand(float& seed)
{
    seed = EA::Math::fVURandom(seed);
    return seed;
}

// Steps time, then replaces each particle that ran out: moves the emitter on and seeds it again.
void tParticleEmitter::stepContinous(float time)
{
    step(time);
    while (static_cast<float>(NumParticles) * TimeStep < EndTime) {
        EndTime -= TimeStep;
        Position += Xi;
        nextRand(SeedX0);
        nextRand(SeedX1);
        nextRand(SeedV0);
        nextRand(SeedV1);
        nextRand(SeedV2);
        nextRand(SeedC0);
        nextRand(SeedC1);
        nextRand(SeedSize);
        nextRand(SeedLife);
    }
}

} // namespace ssx::online::ssx1::ride
