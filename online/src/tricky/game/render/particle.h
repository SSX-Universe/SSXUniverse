// Copied from SSX Tricky's decomp (render/particle.h): changed only to run in SSX Online (// ONLINE:); without the emitter itself, which the engine draws (online/src/sprites.cpp).
#ifndef RENDER_PARTICLE_H
#define RENDER_PARTICLE_H

#include "math/matrix.h"
#include "math/vector.h"

namespace ssx::online::tricky::game {
// A particle effect's parameters. R, R0, R1 and R2 are the ranges in which a value varies, as in tParticleEmitter.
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

// Descriptive name: the particles that an emitter node of the course plays.
// ONLINE: only how long they play: what they are is Data, at Transform, and TICK_DT is a 60th of a second.
class tNodeEffect {
public:
    void init(const t4Matrix& transform, const tParticleData* data)
    {
        Transform = transform;
        Data = *data;
        // The effect lasts until its last particle dies.
        Duration = data->Duration < 0.0f ? data->Duration : data->Duration + data->Life + data->LifeR * 0.5f;
        Age = 0.0f;
        Stopped = -1.0f;
        static unsigned int next = 0;
        Number = next++;
    }
    // How long it plays on; 0 stops it without changing its duration.
    void setTime(float duration)
    {
        if (duration == 0.0f) {
            Stopped = 0.0f;
        } else {
            Duration = duration;
            Stopped = -1.0f;
        }
    }
    void update()
    {
        if (Duration == 0.0f) {
            return;
        }
        Age += 1.0f / 60.0f;
        if (Stopped >= 0.0f) {
            Stopped += 1.0f / 60.0f;
        }
        if (Duration > 0.0f) {
            Duration -= 1.0f / 60.0f;
            if (Duration < 0.0f) {
                Duration = 0.0f;
            }
        }
    }

    float Duration; // the seconds left, negative plays forever
    float Age; // ONLINE: seconds
    float Stopped; // ONLINE: seconds since it was told to stop, below 0 if it wasn't
    unsigned int Number; // ONLINE: tells it from the others
    t4Matrix Transform;
    tParticleData Data;
};

} // namespace ssx::online::tricky::game

#endif /* RENDER_PARTICLE_H */
