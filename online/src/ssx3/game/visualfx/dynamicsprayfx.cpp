// Copied from SSX 3 (the decomp's src/visualfx/dynamicsprayfx.cpp).
#include "common.h"
#include "visualfx/fxworld.h"
#include "eamath.h"
#include "path/pathsys.h"
#include "ai/rideranim.h"
#include "ai/riderhandler.h"
#include "animation/animmodel.h"
#include "outside.h"
#include "util/surfprop.h"
#include "visualfx/attachedemitterfx.h"
#include "visualfx/dynamicsprayfx.h"
#include "visualfx/renderstateman.h"
#include "confman/cmrender.h"

namespace ssx::online::ssx3::game {

// x clamped to [lo, hi]. The limits are arguments: retail loads hi before the test, which an inline <? alone
// doesn't give.
static inline float clampf(float x, float lo, float hi)
{
    float r;
    if (x >= lo) {
        r = ps2_min(x, hi);
    } else {
        r = lo;
    }
    return r;
}

// The smaller of a and b, as a compare and branch (fMin would give min.s).
static inline float minf(float a, float b)
{
    return a <= b ? a : b;
}

void cDynamicSprayFX::jitterPosition(t4Vector& pos)
{
    float spread = (1.0f - EA::Math::fAbs(PressSide)) * 55.0f;
    pos += BoardXAxis * (PressSide * 55.0f + FXRand(-spread, spread));
    pos += BoardZAxis * FXRand(-10.0f, 10.0f);
}

// Fills in the ten emitters' particle profiles.
cDynamicSprayFX::cDynamicSprayFX()
{
    SnowBuildup = 0;
    BreathCount = 0;
    BreathOn = 0;
    BreathTimer = 0;
    BreathPeriod = 0;
    LandingStrength = 0;
    LandingSurface = 0;
    Unknown08 = 50.0f;
    Unknown0C = 1;
    NeedSetup = 1;
    Emitters = new cDynamicColourEmitter[10];
    Profiles = new tSprayProfile[10];
    Profiles[0].Data.NumParticles = 2;
    Profiles[0].Data.NumBlur = 0;
    Profiles[0].Data.Duration = -1.0f;
    Profiles[0].Data.Damp = 2.5f;
    Profiles[0].Data.Size = 10.0f;
    Profiles[0].Data.Life = 0.6f;
    Profiles[0].Data.SizeR = 10.0f;
    Profiles[0].Data.LifeR = 0.0f;
    Profiles[0].Data.BlurStep = 0.0f;
    Profiles[0].Data.OffX = 0.0f;
    Profiles[0].Data.OffY = 0.0f;
    Profiles[0].Data.OffZ = 0.0f;
    Profiles[0].Data.R0X = 5.0f;
    Profiles[0].Data.R0Y = 5.0f;
    Profiles[0].Data.R0Z = 5.0f;
    Profiles[0].Data.R1X = 0.0f;
    Profiles[0].Data.R1Y = 0.0f;
    Profiles[0].Data.R1Z = 0.0f;
    Profiles[0].Data.VelX = 0.0f;
    Profiles[0].Data.VelY = 0.0f;
    Profiles[0].Data.VelZ = 0.0f;
    Profiles[0].Data.R0VX = 50.0f;
    Profiles[0].Data.R0VY = 0.0f;
    Profiles[0].Data.R0VZ = 0.0f;
    Profiles[0].Data.R1VX = 0.0f;
    Profiles[0].Data.R1VY = 50.0f;
    Profiles[0].Data.R1VZ = 0.0f;
    Profiles[0].Data.R2VX = 0.0f;
    Profiles[0].Data.R2VY = 0.0f;
    Profiles[0].Data.R2VZ = 50.0f;
    Profiles[0].Data.ForceX = 0.0f;
    Profiles[0].Data.ForceY = 0.0f;
    Profiles[0].Data.ForceZ = -150.0f;
    Profiles[0].Data.StartColA = 0.4f;
    Profiles[0].Data.StartColR = 1.0f;
    Profiles[0].Data.StartColG = 1.0f;
    Profiles[0].Data.StartColB = 1.0f;
    Profiles[0].Data.EndColA = 0.0f;
    Profiles[0].Data.EndColR = 1.0f;
    Profiles[0].Data.EndColG = 1.0f;
    Profiles[0].Data.EndColB = 1.0f;
    Profiles[0].Data.R0A = 0.0f;
    Profiles[0].Data.R0R = 0.0f;
    Profiles[0].Data.R0G = 0.0f;
    Profiles[0].Data.R0B = 0.0f;
    Profiles[0].Data.R1A = 0.0f;
    Profiles[0].Data.R1R = 0.0f;
    Profiles[0].Data.R1G = 0.0f;
    Profiles[0].Data.R1B = 0.0f;
    Profiles[0].Data.BlendMode = 1;
    Profiles[0].Data.SizeFinal = 35.0f;
    Profiles[0].Data.TextureId = 5;
    Profiles[0].Data.NumFlipTextures = 1;
    Profiles[0].Data.FlipTextureRate = 20.0f;
    Profiles[0].Unknown[0] = 0.4f;
    Profiles[0].Unknown[1] = 0.0f;
    Profiles[0].Unknown[2] = 0.0f;
    Profiles[0].Unknown[3] = 0.0f;
    Profiles[1].Data.NumParticles = 5;
    Profiles[1].Data.NumBlur = 0;
    Profiles[1].Data.Duration = -1.0f;
    Profiles[1].Data.Damp = 1.0f;
    Profiles[1].Data.Size = 8.0f;
    Profiles[1].Data.Life = 1.0f;
    Profiles[1].Data.SizeR = 6.0f;
    Profiles[1].Data.LifeR = 0.0f;
    Profiles[1].Data.BlurStep = 0.0f;
    Profiles[1].Data.OffX = 0.0f;
    Profiles[1].Data.OffY = 0.0f;
    Profiles[1].Data.OffZ = 0.0f;
    Profiles[1].Data.R0X = 0.0f;
    Profiles[1].Data.R0Y = 0.0f;
    Profiles[1].Data.R0Z = 0.0f;
    Profiles[1].Data.R1X = 0.0f;
    Profiles[1].Data.R1Y = 0.0f;
    Profiles[1].Data.R1Z = 0.0f;
    Profiles[1].Data.VelX = 0.0f;
    Profiles[1].Data.VelY = 0.0f;
    Profiles[1].Data.VelZ = 0.0f;
    Profiles[1].Data.R0VX = 200.0f;
    Profiles[1].Data.R0VY = 0.0f;
    Profiles[1].Data.R0VZ = 0.0f;
    Profiles[1].Data.R1VX = 0.0f;
    Profiles[1].Data.R1VY = 200.0f;
    Profiles[1].Data.R1VZ = 0.0f;
    Profiles[1].Data.R2VX = 0.0f;
    Profiles[1].Data.R2VY = 0.0f;
    Profiles[1].Data.R2VZ = 200.0f;
    Profiles[1].Data.ForceX = 0.0f;
    Profiles[1].Data.ForceY = 0.0f;
    Profiles[1].Data.ForceZ = -3000.0f;
    Profiles[1].Data.StartColA = 1.0f;
    Profiles[1].Data.StartColR = 1.0f;
    Profiles[1].Data.StartColG = 1.0f;
    Profiles[1].Data.StartColB = 1.0f;
    Profiles[1].Data.EndColA = 1.0f;
    Profiles[1].Data.EndColR = 1.0f;
    Profiles[1].Data.EndColG = 1.0f;
    Profiles[1].Data.EndColB = 1.0f;
    Profiles[1].Data.R0A = 0.0f;
    Profiles[1].Data.R0R = 0.0f;
    Profiles[1].Data.R0G = 0.0f;
    Profiles[1].Data.R0B = 0.0f;
    Profiles[1].Data.R1A = 0.0f;
    Profiles[1].Data.R1R = 0.0f;
    Profiles[1].Data.R1G = 0.0f;
    Profiles[1].Data.R1B = 0.0f;
    Profiles[1].Data.BlendMode = 1;
    Profiles[1].Data.SizeFinal = 0.0f;
    Profiles[1].Data.TextureId = 14;
    Profiles[1].Data.NumFlipTextures = 8;
    Profiles[1].Data.FlipTextureRate = 30.0f;
    Profiles[1].Unknown[0] = 0.4f;
    Profiles[1].Unknown[1] = 1000.0f;
    Profiles[1].Unknown[2] = 0.02f;
    Profiles[1].Unknown[3] = 0.15f;
    Profiles[2].Data.NumParticles = 6;
    Profiles[2].Data.NumBlur = 0;
    Profiles[2].Data.Duration = -1.0f;
    Profiles[2].Data.Damp = 1.0f;
    Profiles[2].Data.Size = 2.5f;
    Profiles[2].Data.Life = 1.0f;
    Profiles[2].Data.SizeR = 1.2f;
    Profiles[2].Data.LifeR = 0.0f;
    Profiles[2].Data.BlurStep = 0.0f;
    Profiles[2].Data.OffX = 0.0f;
    Profiles[2].Data.OffY = 0.0f;
    Profiles[2].Data.OffZ = 0.0f;
    Profiles[2].Data.R0X = 0.0f;
    Profiles[2].Data.R0Y = 0.0f;
    Profiles[2].Data.R0Z = 0.0f;
    Profiles[2].Data.R1X = 0.0f;
    Profiles[2].Data.R1Y = 0.0f;
    Profiles[2].Data.R1Z = 0.0f;
    Profiles[2].Data.VelX = 0.0f;
    Profiles[2].Data.VelY = 0.0f;
    Profiles[2].Data.VelZ = 0.0f;
    Profiles[2].Data.R0VX = 200.0f;
    Profiles[2].Data.R0VY = 0.0f;
    Profiles[2].Data.R0VZ = 0.0f;
    Profiles[2].Data.R1VX = 0.0f;
    Profiles[2].Data.R1VY = 200.0f;
    Profiles[2].Data.R1VZ = 0.0f;
    Profiles[2].Data.R2VX = 0.0f;
    Profiles[2].Data.R2VY = 0.0f;
    Profiles[2].Data.R2VZ = 200.0f;
    Profiles[2].Data.ForceX = 0.0f;
    Profiles[2].Data.ForceY = 0.0f;
    Profiles[2].Data.ForceZ = -3000.0f;
    Profiles[2].Data.StartColA = 1.0f;
    Profiles[2].Data.StartColR = 1.0f;
    Profiles[2].Data.StartColG = 1.0f;
    Profiles[2].Data.StartColB = 1.0f;
    Profiles[2].Data.EndColA = 1.0f;
    Profiles[2].Data.EndColR = 1.0f;
    Profiles[2].Data.EndColG = 1.0f;
    Profiles[2].Data.EndColB = 1.0f;
    Profiles[2].Data.R0A = 0.0f;
    Profiles[2].Data.R0R = 0.0f;
    Profiles[2].Data.R0G = 0.0f;
    Profiles[2].Data.R0B = 0.0f;
    Profiles[2].Data.R1A = 0.0f;
    Profiles[2].Data.R1R = 0.0f;
    Profiles[2].Data.R1G = 0.0f;
    Profiles[2].Data.R1B = 0.0f;
    Profiles[2].Data.BlendMode = 1;
    Profiles[2].Data.SizeFinal = 2.5f;
    Profiles[2].Data.TextureId = 14;
    Profiles[2].Data.NumFlipTextures = 8;
    Profiles[2].Data.FlipTextureRate = 45.0f;
    Profiles[2].Unknown[0] = 0.4f;
    Profiles[2].Unknown[1] = 1000.0f;
    Profiles[2].Unknown[2] = 0.02f;
    Profiles[2].Unknown[3] = 0.3f;
    Profiles[3].Data.NumParticles = 3;
    Profiles[3].Data.NumBlur = 0;
    Profiles[3].Data.Duration = -1.0f;
    Profiles[3].Data.Damp = 1.0f;
    Profiles[3].Data.Size = 3.5f;
    Profiles[3].Data.Life = 1.0f;
    Profiles[3].Data.SizeR = 1.2f;
    Profiles[3].Data.LifeR = 0.0f;
    Profiles[3].Data.BlurStep = 0.0f;
    Profiles[3].Data.OffX = 0.0f;
    Profiles[3].Data.OffY = 0.0f;
    Profiles[3].Data.OffZ = 0.0f;
    Profiles[3].Data.R0X = 0.0f;
    Profiles[3].Data.R0Y = 0.0f;
    Profiles[3].Data.R0Z = 0.0f;
    Profiles[3].Data.R1X = 0.0f;
    Profiles[3].Data.R1Y = 0.0f;
    Profiles[3].Data.R1Z = 0.0f;
    Profiles[3].Data.VelX = 0.0f;
    Profiles[3].Data.VelY = 0.0f;
    Profiles[3].Data.VelZ = 0.0f;
    Profiles[3].Data.R0VX = 100.0f;
    Profiles[3].Data.R0VY = 0.0f;
    Profiles[3].Data.R0VZ = 0.0f;
    Profiles[3].Data.R1VX = 0.0f;
    Profiles[3].Data.R1VY = 100.0f;
    Profiles[3].Data.R1VZ = 0.0f;
    Profiles[3].Data.R2VX = 0.0f;
    Profiles[3].Data.R2VY = 0.0f;
    Profiles[3].Data.R2VZ = 100.0f;
    Profiles[3].Data.ForceX = 0.0f;
    Profiles[3].Data.ForceY = 0.0f;
    Profiles[3].Data.ForceZ = -2500.0f;
    Profiles[3].Data.StartColA = 1.0f;
    Profiles[3].Data.StartColR = 0.2f;
    Profiles[3].Data.StartColG = 0.2f;
    Profiles[3].Data.StartColB = 0.2f;
    Profiles[3].Data.EndColA = 1.0f;
    Profiles[3].Data.EndColR = 0.2f;
    Profiles[3].Data.EndColG = 0.2f;
    Profiles[3].Data.EndColB = 0.2f;
    Profiles[3].Data.R0A = 0.0f;
    Profiles[3].Data.R0R = 0.0f;
    Profiles[3].Data.R0G = 0.0f;
    Profiles[3].Data.R0B = 0.0f;
    Profiles[3].Data.R1A = 0.0f;
    Profiles[3].Data.R1R = 0.0f;
    Profiles[3].Data.R1G = 0.0f;
    Profiles[3].Data.R1B = 0.0f;
    Profiles[3].Data.BlendMode = 1;
    Profiles[3].Data.SizeFinal = 0.0f;
    Profiles[3].Data.TextureId = 14;
    Profiles[3].Data.NumFlipTextures = 8;
    Profiles[3].Data.FlipTextureRate = 45.0f;
    Profiles[3].Unknown[0] = 1.0f;
    Profiles[3].Unknown[1] = 900.0f;
    Profiles[3].Unknown[2] = 0.12f;
    Profiles[3].Unknown[3] = 0.25f;
    Profiles[4].Data.NumParticles = 1;
    Profiles[4].Data.NumBlur = 0;
    Profiles[4].Data.Duration = -1.0f;
    Profiles[4].Data.Damp = 1.1f;
    Profiles[4].Data.Size = 5.0f;
    Profiles[4].Data.Life = 0.45f;
    Profiles[4].Data.SizeR = 0.0f;
    Profiles[4].Data.LifeR = 0.0f;
    Profiles[4].Data.BlurStep = 0.0f;
    Profiles[4].Data.OffX = 0.0f;
    Profiles[4].Data.OffY = 0.0f;
    Profiles[4].Data.OffZ = 0.0f;
    Profiles[4].Data.R0X = 0.0f;
    Profiles[4].Data.R0Y = 0.0f;
    Profiles[4].Data.R0Z = 0.0f;
    Profiles[4].Data.R1X = 0.0f;
    Profiles[4].Data.R1Y = 0.0f;
    Profiles[4].Data.R1Z = 0.0f;
    Profiles[4].Data.VelX = 0.0f;
    Profiles[4].Data.VelY = 0.0f;
    Profiles[4].Data.VelZ = 0.0f;
    Profiles[4].Data.R0VX = 40.0f;
    Profiles[4].Data.R0VY = 0.0f;
    Profiles[4].Data.R0VZ = 0.0f;
    Profiles[4].Data.R1VX = 40.0f;
    Profiles[4].Data.R1VY = 0.0f;
    Profiles[4].Data.R1VZ = 0.0f;
    Profiles[4].Data.R2VX = 0.0f;
    Profiles[4].Data.R2VY = 0.0f;
    Profiles[4].Data.R2VZ = 40.0f;
    Profiles[4].Data.ForceX = 0.0f;
    Profiles[4].Data.ForceY = 0.0f;
    Profiles[4].Data.ForceZ = 300.0f;
    Profiles[4].Data.StartColA = 0.08f;
    Profiles[4].Data.StartColR = 1.0f;
    Profiles[4].Data.StartColG = 1.0f;
    Profiles[4].Data.StartColB = 1.0f;
    Profiles[4].Data.EndColA = 0.0f;
    Profiles[4].Data.EndColR = 1.0f;
    Profiles[4].Data.EndColG = 1.0f;
    Profiles[4].Data.EndColB = 1.0f;
    Profiles[4].Data.R0A = 0.0f;
    Profiles[4].Data.R0R = 0.0f;
    Profiles[4].Data.R0G = 0.0f;
    Profiles[4].Data.R0B = 0.0f;
    Profiles[4].Data.R1A = 0.0f;
    Profiles[4].Data.R1R = 0.0f;
    Profiles[4].Data.R1G = 0.0f;
    Profiles[4].Data.R1B = 0.0f;
    Profiles[4].Data.BlendMode = 1;
    Profiles[4].Data.SizeFinal = 32.0f;
    Profiles[4].Data.TextureId = 25;
    Profiles[4].Data.NumFlipTextures = 1;
    Profiles[4].Data.FlipTextureRate = 20.0f;
    Profiles[4].Unknown[0] = 1.0f;
    Profiles[4].Unknown[1] = 0.0f;
    Profiles[4].Unknown[2] = 0.0f;
    Profiles[4].Unknown[3] = 0.0f;
    Profiles[5].Data.NumParticles = 2;
    Profiles[5].Data.NumBlur = 0;
    Profiles[5].Data.Duration = -1.0f;
    Profiles[5].Data.Damp = 4.0f;
    Profiles[5].Data.Size = 55.0f;
    Profiles[5].Data.Life = 1.0f;
    Profiles[5].Data.SizeR = 25.0f;
    Profiles[5].Data.LifeR = 0.0f;
    Profiles[5].Data.BlurStep = 0.0f;
    Profiles[5].Data.OffX = 0.0f;
    Profiles[5].Data.OffY = 0.0f;
    Profiles[5].Data.OffZ = 0.0f;
    Profiles[5].Data.R0X = 60.0f;
    Profiles[5].Data.R0Y = 60.0f;
    Profiles[5].Data.R0Z = 10.0f;
    Profiles[5].Data.R1X = 0.0f;
    Profiles[5].Data.R1Y = 0.0f;
    Profiles[5].Data.R1Z = 0.0f;
    Profiles[5].Data.VelX = 0.0f;
    Profiles[5].Data.VelY = 0.0f;
    Profiles[5].Data.VelZ = 400.0f;
    Profiles[5].Data.R0VX = 500.0f;
    Profiles[5].Data.R0VY = 0.0f;
    Profiles[5].Data.R0VZ = 0.0f;
    Profiles[5].Data.R1VX = 0.0f;
    Profiles[5].Data.R1VY = 500.0f;
    Profiles[5].Data.R1VZ = 0.0f;
    Profiles[5].Data.R2VX = 0.0f;
    Profiles[5].Data.R2VY = 0.0f;
    Profiles[5].Data.R2VZ = 200.0f;
    Profiles[5].Data.ForceX = 0.0f;
    Profiles[5].Data.ForceY = 0.0f;
    Profiles[5].Data.ForceZ = -1800.0f;
    Profiles[5].Data.StartColA = 0.6f;
    Profiles[5].Data.StartColR = 1.0f;
    Profiles[5].Data.StartColG = 1.0f;
    Profiles[5].Data.StartColB = 1.0f;
    Profiles[5].Data.EndColA = 0.0f;
    Profiles[5].Data.EndColR = 1.0f;
    Profiles[5].Data.EndColG = 1.0f;
    Profiles[5].Data.EndColB = 1.0f;
    Profiles[5].Data.R0A = 0.0f;
    Profiles[5].Data.R0R = 0.0f;
    Profiles[5].Data.R0G = 0.0f;
    Profiles[5].Data.R0B = 0.0f;
    Profiles[5].Data.R1A = 0.0f;
    Profiles[5].Data.R1R = 0.0f;
    Profiles[5].Data.R1G = 0.0f;
    Profiles[5].Data.R1B = 0.0f;
    Profiles[5].Data.BlendMode = 1;
    Profiles[5].Data.SizeFinal = 170.0f;
    Profiles[5].Data.TextureId = 6;
    Profiles[5].Data.NumFlipTextures = 1;
    Profiles[5].Data.FlipTextureRate = 20.0f;
    Profiles[5].Unknown[0] = 0.0f;
    Profiles[5].Unknown[1] = 0.0f;
    Profiles[5].Unknown[2] = 0.0f;
    Profiles[5].Unknown[3] = 0.0f;
    Profiles[6].Data.NumParticles = 1;
    Profiles[6].Data.NumBlur = 0;
    Profiles[6].Data.Duration = -1.0f;
    Profiles[6].Data.Damp = 4.0f;
    Profiles[6].Data.Size = 30.0f;
    Profiles[6].Data.Life = 1.0f;
    Profiles[6].Data.SizeR = 20.0f;
    Profiles[6].Data.LifeR = 0.0f;
    Profiles[6].Data.BlurStep = 0.0f;
    Profiles[6].Data.OffX = 0.0f;
    Profiles[6].Data.OffY = 0.0f;
    Profiles[6].Data.OffZ = 0.0f;
    Profiles[6].Data.R0X = 10.0f;
    Profiles[6].Data.R0Y = 10.0f;
    Profiles[6].Data.R0Z = 0.0f;
    Profiles[6].Data.R1X = 0.0f;
    Profiles[6].Data.R1Y = 0.0f;
    Profiles[6].Data.R1Z = 0.0f;
    Profiles[6].Data.VelX = 0.0f;
    Profiles[6].Data.VelY = 0.0f;
    Profiles[6].Data.VelZ = 200.0f;
    Profiles[6].Data.R0VX = 60.0f;
    Profiles[6].Data.R0VY = 0.0f;
    Profiles[6].Data.R0VZ = 0.0f;
    Profiles[6].Data.R1VX = 0.0f;
    Profiles[6].Data.R1VY = 60.0f;
    Profiles[6].Data.R1VZ = 0.0f;
    Profiles[6].Data.R2VX = 0.0f;
    Profiles[6].Data.R2VY = 0.0f;
    Profiles[6].Data.R2VZ = 0.0f;
    Profiles[6].Data.ForceX = 0.0f;
    Profiles[6].Data.ForceY = 0.0f;
    Profiles[6].Data.ForceZ = -1250.0f;
    Profiles[6].Data.StartColA = 0.5f;
    Profiles[6].Data.StartColR = 1.0f;
    Profiles[6].Data.StartColG = 1.0f;
    Profiles[6].Data.StartColB = 1.0f;
    Profiles[6].Data.EndColA = 0.0f;
    Profiles[6].Data.EndColR = 1.0f;
    Profiles[6].Data.EndColG = 1.0f;
    Profiles[6].Data.EndColB = 1.0f;
    Profiles[6].Data.R0A = 0.0f;
    Profiles[6].Data.R0R = 0.0f;
    Profiles[6].Data.R0G = 0.0f;
    Profiles[6].Data.R0B = 0.0f;
    Profiles[6].Data.R1A = 0.0f;
    Profiles[6].Data.R1R = 0.0f;
    Profiles[6].Data.R1G = 0.0f;
    Profiles[6].Data.R1B = 0.0f;
    Profiles[6].Data.BlendMode = 1;
    Profiles[6].Data.SizeFinal = 60.0f;
    Profiles[6].Data.TextureId = 6;
    Profiles[6].Data.NumFlipTextures = 1;
    Profiles[6].Data.FlipTextureRate = 20.0f;
    Profiles[6].Unknown[0] = 0.0f;
    Profiles[6].Unknown[1] = 0.0f;
    Profiles[6].Unknown[2] = 0.0f;
    Profiles[6].Unknown[3] = 0.0f;
    Profiles[7].Data.NumParticles = 2;
    Profiles[7].Data.NumBlur = 0;
    Profiles[7].Data.Duration = -1.0f;
    Profiles[7].Data.Damp = 1.5f;
    Profiles[7].Data.Size = 30.0f;
    Profiles[7].Data.Life = 0.6f;
    Profiles[7].Data.SizeR = 15.0f;
    Profiles[7].Data.LifeR = 0.0f;
    Profiles[7].Data.BlurStep = 0.0f;
    Profiles[7].Data.OffX = 0.0f;
    Profiles[7].Data.OffY = 0.0f;
    Profiles[7].Data.OffZ = 0.0f;
    Profiles[7].Data.R0X = 0.0f;
    Profiles[7].Data.R0Y = 0.0f;
    Profiles[7].Data.R0Z = 0.0f;
    Profiles[7].Data.R1X = 0.0f;
    Profiles[7].Data.R1Y = 0.0f;
    Profiles[7].Data.R1Z = 0.0f;
    Profiles[7].Data.VelX = 0.0f;
    Profiles[7].Data.VelY = 0.0f;
    Profiles[7].Data.VelZ = 0.0f;
    Profiles[7].Data.R0VX = 40.0f;
    Profiles[7].Data.R0VY = 0.0f;
    Profiles[7].Data.R0VZ = 0.0f;
    Profiles[7].Data.R1VX = 0.0f;
    Profiles[7].Data.R1VY = 40.0f;
    Profiles[7].Data.R1VZ = 0.0f;
    Profiles[7].Data.R2VX = 0.0f;
    Profiles[7].Data.R2VY = 0.0f;
    Profiles[7].Data.R2VZ = 40.0f;
    Profiles[7].Data.ForceX = 0.0f;
    Profiles[7].Data.ForceY = 0.0f;
    Profiles[7].Data.ForceZ = -20.0f;
    Profiles[7].Data.StartColA = 0.3f;
    Profiles[7].Data.StartColR = 1.0f;
    Profiles[7].Data.StartColG = 1.0f;
    Profiles[7].Data.StartColB = 1.0f;
    Profiles[7].Data.EndColA = 0.0f;
    Profiles[7].Data.EndColR = 1.0f;
    Profiles[7].Data.EndColG = 1.0f;
    Profiles[7].Data.EndColB = 1.0f;
    Profiles[7].Data.R0A = 0.0f;
    Profiles[7].Data.R0R = 0.0f;
    Profiles[7].Data.R0G = 0.0f;
    Profiles[7].Data.R0B = 0.0f;
    Profiles[7].Data.R1A = 0.0f;
    Profiles[7].Data.R1R = 0.0f;
    Profiles[7].Data.R1G = 0.0f;
    Profiles[7].Data.R1B = 0.0f;
    Profiles[7].Data.BlendMode = 1;
    Profiles[7].Data.SizeFinal = 65.0f;
    Profiles[7].Data.TextureId = 5;
    Profiles[7].Data.NumFlipTextures = 1;
    Profiles[7].Data.FlipTextureRate = 20.0f;
    Profiles[7].Unknown[0] = 0.65f;
    Profiles[7].Unknown[1] = 20.0f;
    Profiles[7].Unknown[2] = 0.0f;
    Profiles[7].Unknown[3] = 0.0f;
    Profiles[8].Data.NumParticles = 1;
    Profiles[8].Data.NumBlur = 0;
    Profiles[8].Data.Duration = -1.0f;
    Profiles[8].Data.Damp = 1.75001f;
    Profiles[8].Data.Size = 40.0f;
    Profiles[8].Data.Life = 0.80000001f;
    Profiles[8].Data.SizeR = 10.0f;
    Profiles[8].Data.LifeR = 0.0f;
    Profiles[8].Data.BlurStep = 0.0f;
    Profiles[8].Data.OffX = 0.0f;
    Profiles[8].Data.OffY = 0.0f;
    Profiles[8].Data.OffZ = 0.0f;
    Profiles[8].Data.R0X = 0.0f;
    Profiles[8].Data.R0Y = 0.0f;
    Profiles[8].Data.R0Z = 0.0f;
    Profiles[8].Data.R1X = 0.0f;
    Profiles[8].Data.R1Y = 0.0f;
    Profiles[8].Data.R1Z = 0.0f;
    Profiles[8].Data.VelX = 0.0f;
    Profiles[8].Data.VelY = 0.0f;
    Profiles[8].Data.VelZ = 0.0f;
    Profiles[8].Data.R0VX = 0.0f;
    Profiles[8].Data.R0VY = 0.0f;
    Profiles[8].Data.R0VZ = 0.0f;
    Profiles[8].Data.R1VX = 0.0f;
    Profiles[8].Data.R1VY = 0.0f;
    Profiles[8].Data.R1VZ = 0.0f;
    Profiles[8].Data.R2VX = 0.0f;
    Profiles[8].Data.R2VY = 0.0f;
    Profiles[8].Data.R2VZ = 0.0f;
    Profiles[8].Data.ForceX = 0.0f;
    Profiles[8].Data.ForceY = 0.0f;
    Profiles[8].Data.ForceZ = 0.0f;
    Profiles[8].Data.StartColA = 0.35f;
    Profiles[8].Data.StartColR = 1.0f;
    Profiles[8].Data.StartColG = 1.0f;
    Profiles[8].Data.StartColB = 1.0f;
    Profiles[8].Data.EndColA = 0.0f;
    Profiles[8].Data.EndColR = 1.0f;
    Profiles[8].Data.EndColG = 1.0f;
    Profiles[8].Data.EndColB = 1.0f;
    Profiles[8].Data.R0A = 0.0f;
    Profiles[8].Data.R0R = 0.0f;
    Profiles[8].Data.R0G = 0.0f;
    Profiles[8].Data.R0B = 0.0f;
    Profiles[8].Data.R1A = 0.0f;
    Profiles[8].Data.R1R = 0.0f;
    Profiles[8].Data.R1G = 0.0f;
    Profiles[8].Data.R1B = 0.0f;
    Profiles[8].Data.BlendMode = 1;
    Profiles[8].Data.SizeFinal = 65.0f;
    Profiles[8].Data.TextureId = 5;
    Profiles[8].Data.NumFlipTextures = 1;
    Profiles[8].Data.FlipTextureRate = 20.0f;
    Profiles[8].Unknown[0] = 0.3f;
    Profiles[8].Unknown[1] = 0.0f;
    Profiles[8].Unknown[2] = 0.0f;
    Profiles[8].Unknown[3] = 0.0f;
    Profiles[9].Data.NumParticles = 2;
    Profiles[9].Data.NumBlur = 0;
    Profiles[9].Data.Duration = -1.0f;
    Profiles[9].Data.Damp = 1.5f;
    Profiles[9].Data.Size = 0.00001f;
    Profiles[9].Data.Life = 0.4f;
    Profiles[9].Data.SizeR = 0.0f;
    Profiles[9].Data.LifeR = 0.0f;
    Profiles[9].Data.BlurStep = 0.0f;
    Profiles[9].Data.OffX = 0.0f;
    Profiles[9].Data.OffY = 0.0f;
    Profiles[9].Data.OffZ = 0.0f;
    Profiles[9].Data.R0X = 0.0f;
    Profiles[9].Data.R0Y = 0.0f;
    Profiles[9].Data.R0Z = 0.0f;
    Profiles[9].Data.R1X = 0.0f;
    Profiles[9].Data.R1Y = 0.0f;
    Profiles[9].Data.R1Z = 0.0f;
    Profiles[9].Data.VelX = 0.0f;
    Profiles[9].Data.VelY = 0.0f;
    Profiles[9].Data.VelZ = 0.0f;
    Profiles[9].Data.R0VX = 200.0f;
    Profiles[9].Data.R0VY = 0.0f;
    Profiles[9].Data.R0VZ = 0.0f;
    Profiles[9].Data.R1VX = 0.0f;
    Profiles[9].Data.R1VY = 200.0f;
    Profiles[9].Data.R1VZ = 0.0f;
    Profiles[9].Data.R2VX = 0.0f;
    Profiles[9].Data.R2VY = 0.0f;
    Profiles[9].Data.R2VZ = 200.0f;
    Profiles[9].Data.ForceX = 0.0f;
    Profiles[9].Data.ForceY = 0.0f;
    Profiles[9].Data.ForceZ = 0.0f;
    Profiles[9].Data.StartColA = 0.25f;
    Profiles[9].Data.StartColR = 1.0f;
    Profiles[9].Data.StartColG = 1.0f;
    Profiles[9].Data.StartColB = 1.0f;
    Profiles[9].Data.EndColA = 0.0f;
    Profiles[9].Data.EndColR = 1.0f;
    Profiles[9].Data.EndColG = 1.0f;
    Profiles[9].Data.EndColB = 1.0f;
    Profiles[9].Data.R0A = 0.0f;
    Profiles[9].Data.R0R = 0.0f;
    Profiles[9].Data.R0G = 0.0f;
    Profiles[9].Data.R0B = 0.0f;
    Profiles[9].Data.R1A = 0.0f;
    Profiles[9].Data.R1R = 0.0f;
    Profiles[9].Data.R1G = 0.0f;
    Profiles[9].Data.R1B = 0.0f;
    Profiles[9].Data.BlendMode = 1;
    Profiles[9].Data.SizeFinal = 51.220001f;
    Profiles[9].Data.TextureId = 5;
    Profiles[9].Data.NumFlipTextures = 1;
    Profiles[9].Data.FlipTextureRate = 20.0f;
    Profiles[9].Unknown[0] = 0.8f;
    Profiles[9].Unknown[1] = 0.0f;
    Profiles[9].Unknown[2] = 0.0f;
    Profiles[9].Unknown[3] = 0.0f;
    BoneIndices = new int[30];
    resizeForView();
    setupEmitters();
    reset();
}

cDynamicSprayFX::~cDynamicSprayFX()
{
    delete[] Emitters;
    delete[] Profiles;
    delete[] BoneIndices;
}

void cDynamicSprayFX::reset()
{
    SprayColour = t4Vector(1.0f, 1.0f, 1.0f, 1.0f);
    ImpactAlpha = 0.5f;
    SnowBuildup = 0;
    LastSpeed = 0;
    BodySnow = 0;
    BreathStrength = 0;
    BonesFound = 0;
    CurrentBone = 0;
    LandingStrength = 0;
    PressSide = 0;
    if (HasView != (ViewIndex >= 0)) {
        resizeForView();
    }
    updateLOD();
}

// The float is read from the emitter at 0x58, which is tParticleEmitter::SeedX0 in the current layout;
// what it is for this class is not known.
void cDynamicSprayFX::setupEmitters()
{
    int i = 0;
    do {
        cDynamicColourEmitter* emitter = &Emitters[i];
        emitter->setupEmitter(&Profiles[i].Data, emitter->m_emitter.SeedX0);
        i++;
    } while (i < 10);
    NeedSetup = 0;
}

// Looks up the 30 bones emitter 9 cycles through (updateHipEmitter) and marks them found (0x80).
void cDynamicSprayFX::findBones()
{
    BoneIndices[0] = AnimModel->getBoneSkelIndex(0, "shinleft");
    BoneIndices[1] = AnimModel->getBoneSkelIndex(0, "footleft");
    BoneIndices[2] = AnimModel->getBoneSkelIndex(0, "shinright");
    BoneIndices[3] = AnimModel->getBoneSkelIndex(0, "footright");
    BoneIndices[4] = AnimModel->getBoneSkelIndex(0, "thighleft");
    BoneIndices[5] = AnimModel->getBoneSkelIndex(0, "thighright");
    BoneIndices[6] = AnimModel->getBoneSkelIndex(0, "hips");
    BoneIndices[7] = AnimModel->getBoneSkelIndex(0, "lowerspine");
    BoneIndices[8] = AnimModel->getBoneSkelIndex(0, "middlespine");
    BoneIndices[9] = AnimModel->getBoneSkelIndex(0, "upperspine");
    BoneIndices[10] = AnimModel->getBoneSkelIndex(0, "neck");
    BoneIndices[11] = AnimModel->getBoneSkelIndex(0, "clavicleleft");
    BoneIndices[12] = AnimModel->getBoneSkelIndex(0, "handright");
    BoneIndices[13] = AnimModel->getBoneSkelIndex(0, "bicepleft");
    BoneIndices[14] = AnimModel->getBoneSkelIndex(0, "biceptwistleft");
    BoneIndices[15] = AnimModel->getBoneSkelIndex(0, "shinleft");
    BoneIndices[16] = AnimModel->getBoneSkelIndex(0, "footleft");
    BoneIndices[17] = AnimModel->getBoneSkelIndex(0, "shinright");
    BoneIndices[18] = AnimModel->getBoneSkelIndex(0, "footright");
    BoneIndices[19] = AnimModel->getBoneSkelIndex(0, "thighleft");
    BoneIndices[20] = AnimModel->getBoneSkelIndex(0, "thighright");
    BoneIndices[21] = AnimModel->getBoneSkelIndex(0, "hips");
    BoneIndices[22] = AnimModel->getBoneSkelIndex(0, "lowerspine");
    BoneIndices[23] = AnimModel->getBoneSkelIndex(0, "middlespine");
    BoneIndices[24] = AnimModel->getBoneSkelIndex(0, "forearmleft");
    BoneIndices[25] = AnimModel->getBoneSkelIndex(0, "handleft");
    BoneIndices[26] = AnimModel->getBoneSkelIndex(0, "clavicleright");
    BoneIndices[27] = AnimModel->getBoneSkelIndex(0, "bicepright");
    BoneIndices[28] = AnimModel->getBoneSkelIndex(0, "biceptwistright");
    BoneIndices[29] = AnimModel->getBoneSkelIndex(0, "forearmright");
    // An empty loop over the 30 indices in retail (its body was compiled out, likely an assert).
    // ONLINE: a rider who isn't one of the game's may lack some of them, and -1 is no bone to read.
    for (int i = 0; i < 30; i++) {
        if (BoneIndices[i] < 0) {
            BoneIndices[i] = HipSkelIndex;
        }
    }
    BonesFound = 1;
}

// Reads the rider's state for this frame (lean side, speed, direction, board axes, surface, landings) and runs the
// update of every enabled emitter.
void cDynamicSprayFX::update()
{
    if (NeedSetup) {
        setupEmitters();
    }
    if (!BonesFound) {
        findBones();
    }
    PressSide = 0;
    if (PressMode) {
        int anim = RiderAnim->getCurrentAnimID(kSEQR_Body);
        if ((anim >= 23 && anim <= 28) || anim == kAID_TailPivotL || anim == kAID_TailPivotR) {
            PressSide = IsRidingFakie ? -1.0f : 1.0f;
        } else {
            PressSide = IsRidingFakie ? 1.0f : -1.0f;
        }
    }
    Carve = -Lean.Value * (1.0f - EA::Math::fAbs(Brake.Value));
    if (IsRidingFakie) {
        Carve = -Carve;
    }
    float speed = ~getVelocity();
    Speed = speed;
    AbsSpeed = EA::Math::fAbs(speed);
    VelocityDir = Velocity;
    if (speed > 0.0f) {
        VelocityDir /= ~VelocityDir;
    }
    CanSpray = 1;
    RiderMotionState = getMotionState();
    if (RiderMotionState == 1 || RiderMotionState == 2 || RiderMotionState == 4 || getControlState() == 9) {
        CanSpray = 0;
    } else if (mPlayingNIS && !(DoForceBoardVisualFXForNIS() && IsOnGroundInNIS())) {
        CanSpray = 0;
    }
    // The board bone's axes and position. Each row goes through its own reference: retail recomputes the matrix
    // address per row, and the plain SkelMatrices[i].getXAxis() form swaps the addu operands.
    {
        const t4Matrix& board = AnimModel->SkelMatrices[BoardChildSkelIndex];
        BoardXAxis = board.getXAxis();
    }
    float slowing = (LastSpeed - Speed) * (1.0f / TICK_DT);
    {
        const t4Matrix& board = AnimModel->SkelMatrices[BoardChildSkelIndex];
        BoardYAxis = board.getYAxis();
    }
    {
        const t4Matrix& board = AnimModel->SkelMatrices[BoardChildSkelIndex];
        BoardZAxis = board.getZAxis();
    }
    {
        const t4Matrix& board = AnimModel->SkelMatrices[BoardChildSkelIndex];
        BoardPos = board.getOffset();
    }
    Surface = SSXApp->getGame()->getSurfPropCache()->getSurfData(SurfaceType);
    bool landing = false;
    if (slowing > kph2cps(20.0f) && Speed > kph2cps(20.0f)) {
        landing = getControlState() != 9;
    }
    float strength = slowing * 0.5f;
    if (DoForceBoardVisualFXForNIS()) {
        landing = slowing >= kph2cps(1.0f);
        strength = slowing;
    }
    if (CanSpray && landing) {
        addLanding(BoardPos + GroundNormal * 10.0f, GroundNormal, SurfaceType, strength, 1);
    }
    LastSpeed = Speed;
    if (LOD != mRiderLOD) {
        updateLOD();
    }
    const tARGB colour = thrownColour(cRenderStateMan::m_state[getAIIndex()].m_colour, SurfaceType); // ONLINE
    SprayColour = t4Vector(colour.R, colour.G, colour.B, colour.A);
    SprayColour *= 2.0f;
    SprayColour.w = 1.0f;
    if (Emitters[1].m_enabled) {
        updateChunkySpray();
    }
    if (Emitters[3].m_enabled) {
        updateRockSpray();
    }
    if (Emitters[0].m_enabled) {
        updateSnowTrail();
    }
    if (Emitters[4].m_enabled) {
        updateBreathPuffs();
    }
    if (Emitters[5].m_enabled) {
        updateImpact();
    }
    if (Emitters[7].m_enabled) {
        updateCloudySpray();
    }
    if (Emitters[9].m_enabled) {
        updateHipEmitter();
    }
    if (Emitters[8].m_enabled) {
        updateSnowBuildup();
    }
}

// Updates emitter 3: rock spray off the board's edge on surfaces that have it, more likely the harder the rider
// brakes or carves and the faster they go.
void cDynamicSprayFX::updateRockSpray()
{
    cDynamicColourEmitter* emitter = &Emitters[3];
    if (CanSpray && FXRand(1.0f) < Surface->RockSprayChance) {
        t4Vector position = BoardPos + BoardYAxis * 15.0f;
        jitterPosition(position);
        float facing = EA::Math::fAbs(DigDir * VelocityDir) * 1.5f;
        float across = facing < 1.0f ? facing : 1.0f;
        float brake = (EA::Math::fAbs(Brake.Value) - 0.2f) * 3.0f;
        float carve = (EA::Math::fAbs(Carve) - -0.2f) * 0.8f + across;
        float braking = clampf(brake, 0.0f, 1.0f) * 0.3f;
        float chance = braking < clampf(carve, 0.0f, 1.0f) ? clampf(carve, 0.0f, 1.0f) : braking;
        chance *= clampf((cps2kph(Speed) - 20.0f) * (1.0f / 60.0f), 0.0f, 1.0f);
        bool emit = FXRand(1.0f) < chance;
        t4Vector side = BoardXAxis % GroundNormal;
        if (Carve < 0.0f) {
            side = -side;
        }
        t4Vector velocity = getVelocity() * Profiles[3].Unknown[0] + GroundNormal * Profiles[3].Unknown[1] +
                            GroundNormal * Profiles[3].Unknown[2] * AbsSpeed + side * Profiles[3].Unknown[3] * AbsSpeed;
        emitter->update(&position, &velocity, &SprayColour, emit, TICK_DT);
        return;
    }
    emitter->update(&BoardPos, 0, 0, false, TICK_DT);
}

// Updates emitters 2 and 1: chunky spray. Just after a landing (0xE0 strength, while 0x114 is clear) both
// burst from the landing position along its normal; otherwise, on surfaces with chunky spray, they throw chunks off
// the board edge, more likely the harder the rider carves or brakes and the faster they go. Carving chunks follow
// the board wake's velocity on surfaces that ask for it.
// 98.81%: the landing loop counts down where retail counts up, and 2.52 isn't hoisted (docs/problematic_functions.md).
void cDynamicSprayFX::updateChunkySpray()
{
    int ids[2] = { 2, 1 };
    float chances[2] = { Surface->SmallChunkySprayChanceScale, Surface->LargeChunkySprayChanceScale };
    if (LandingStrength > kph2cps(2.0f) && !Unknown114) {
        for (int i = 0; i < 2; i++) {
            float maxScale = 1.0f; // the limit of both clamps below
            int id = ids[i];
            t4Vector position = LandingPos;
            if (RiderMotionState == 2) {
                t4Vector jitter;
                jitter.z = 0.0f;
                jitter.w = 0.0f;
                jitter.x = FXRand(-55.0f, 55.0f);
                jitter.y = FXRand(-55.0f, 55.0f);
                position += jitter;
            }
            float ratio = Speed / 2.52f;
            float scale = ratio <= maxScale ? ratio : maxScale;
            scale *= scale;
            if (!Surface->ImpactLarge) {
                scale *= 0.4f;
            }
            float strength = LandingStrength / kph2cps(30.0f);
            float push = strength <= maxScale ? strength : maxScale;
            scale *= push;
            t4Vector velocity = LandingNormal * 1200.0f +
                                t4Vector(FXRand(-500.0f, 500.0f), FXRand(-500.0f, 500.0f), FXRand(500.0f), 1.0f);
            velocity *= scale;
            velocity += Velocity * 0.75f;
            Emitters[id].update(&position, &velocity, &SprayColour, true, TICK_DT);
        }
        return;
    }
    bool chunky = Surface->SmallChunkySprayChanceScale > 0.01f || Surface->LargeChunkySprayChanceScale > 0.01f;
    if (CanSpray && chunky) {
        float facing = EA::Math::fAbs(DigDir * VelocityDir) * 1.5f;
        float across = facing < 1.0f ? facing : 1.0f;
        float carve = clampf((EA::Math::fAbs(Carve) - -0.2f) * 0.8f + across, 0.0f, 1.0f);
        float brake = (EA::Math::fAbs(Brake.Value) - 0.2f) * 3.0f;
        float press = EA::Math::fAbs(BoardPressBal.Value) - 0.4f;
        brake = brake <= press ? press : brake;
        float amount;
        if (brake < carve) {
            amount = carve * clampf((Speed - kph2cps(20.0f)) / kph2cps(70.0f), 0.0f, 1.2f);
        } else {
            amount = brake * clampf((Speed - kph2cps(15.0f)) / kph2cps(30.0f), 0.0f, 1.2f);
        }
        t4Vector velocity = t4Vector::Zero;
        t4Vector side = BoardXAxis % GroundNormal;
        if (Carve < 0.0f) {
            side = -side;
        }
        for (int i = 0; i < 2; i++) {
            t4Vector position = BoardPos;
            bool emit = false;
            jitterPosition(position);
            int id = ids[i];
            if (FXRand(1.0f) < amount * chances[i]) {
                emit = true;
            }
            if (brake < carve) {
                // cBoardWakeFX::IsWakeActive and GetChunkySprayVelocity, expanded inline as retail does.
                if (Surface->ChunksUseWakeVelocity && RiderHandler->mNumWakeLines > 0) {
                    cBoardWakeFX& wake = *RiderHandler;
                    t4Vector dir = wake.mWakeLines[wake.mCurrentWakeLine].mVel[wake.mWakeLineSegs - 1];
                    float len = ~dir;
                    float mult = FXRand(Surface->MinChunkWakeVelocityMult, Surface->MaxChunkWakeVelocityMult);
                    float spread = FXRand(-0.3f, 0.5f);
                    velocity = dir * mult + side * len * mult * spread;
                    velocity += BoardXAxis * (FXRand(0.05f, -0.05f) * len) + GroundNormal * (~dir * 0.84f);
                } else {
                    velocity = getVelocity() * Profiles[ids[i]].Unknown[0] + GroundNormal * Profiles[ids[i]].Unknown[1] +
                               GroundNormal * Profiles[ids[i]].Unknown[2] * AbsSpeed +
                               side * EA::Math::fAbs(Carve) * Profiles[ids[i]].Unknown[3] * AbsSpeed;
                }
            } else {
                float ratio = Speed / 1250.0f;
                t4Vector jitter(FXRand(-200.0f, 200.0f), FXRand(-200.0f, 200.0f), FXRand(1.0f) * 200.0f, 1.0f);
                float scale = ratio <= 1.0f ? ratio : 1.0f;
                velocity = getVelocity() * 0.8f + GroundNormal * 1100.0f * scale + jitter * scale;
            }
            Emitters[id].update(&position, &velocity, &SprayColour, emit, TICK_DT);
        }
    } else {
        for (int i = 0; i < 2; i++) {
            Emitters[ids[i]].update(&BoardPos, &t4Vector::Zero, 0, false, TICK_DT);
        }
    }
}

void cDynamicSprayFX::updateSnowTrail()
{
    cDynamicColourEmitter* emitter = Emitters;
    int attached = Unknown88C->UnknownA0;
    if (CanSpray && AbsSpeed > kph2cps(8.0f) && Surface->ParticleSnowTrailActive && !attached) {
        t4Vector position = BoardPos + BoardYAxis * 15.0f;
        jitterPosition(position);
        t4Vector velocity = getVelocity() * Profiles[0].Unknown[0] + GroundNormal * Profiles[0].Unknown[1] +
                            GroundNormal * Profiles[0].Unknown[2] * AbsSpeed;
        emitter->update(&position, &velocity, &SprayColour, true, TICK_DT);
    } else {
        emitter->update(&BoardPos, 0, 0, false, TICK_DT);
    }
}

void cDynamicSprayFX::resetBlink()
{
    BreathOn = 1;
    BreathTimer = 0;
    BreathPeriod = FXRand(0.4f, 0.5f);
}

// Updates emitter 4: puffs from in front of the rider's head that blink on and off, brighter in animation category
// 30 and fainter the higher the temperature at the rider.
void cDynamicSprayFX::updateBreathPuffs()
{
    cDynamicColourEmitter* emitter = &Emitters[4];
    t4Matrix head = AnimModel->SkelMatrices[HeadSkelIndex];
    t4Vector position = head * t4Vector(-3.0f, 0.0f, 4.0f, 1.0f);
    if (AbsSpeed > kph2cps(40.0f)) {
        BreathCount = 0;
        emitter->update(&position, 0, 0, false, TICK_DT);
        return;
    }
    float target = 0.0f;
    if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WRecover) {
        target = 1.0f;
    }
    if (BreathStrength <= target) {
        BreathStrength = target;
    } else {
        BreathStrength -= 0.1f * TICK_DT;
    }
    BreathTimer += TICK_DT;
    if (BreathTimer >= BreathPeriod) {
        BreathTimer = 0;
        BreathOn ^= 1;
        if (BreathOn) {
            BreathPeriod = 0.4f;
        } else {
            BreathPeriod = (1.0f - BreathStrength) * 0.6f + 0.4f;
        }
    }
    float temperature = cRenderStateMan::Temperature(static_cast<eRenderStateQueryId>(getAIIndex()));
    float strength = (BreathStrength + 0.5f) * (1.0f - (temperature + 5.0f) * 0.04f);
    float alpha = clampf(strength, 0.0f, 2.0f);
    t4Vector colour(1.0f, 1.0f, 1.0f, alpha);
    if (BreathOn && alpha > 0.02f) {
        BreathCount += FXRand(18.0f, 24.0f) * TICK_DT;
        if (BreathCount > 1.0f) {
            BreathCount -= 1.0f;
            head.setOffset(t4Vector::Origin);
            t4Vector velocity = getVelocity() * Profiles[4].Unknown[0] + GroundNormal * Profiles[4].Unknown[1] +
                                GroundNormal * Profiles[4].Unknown[2] * AbsSpeed;
            velocity += head * t4Vector(0.0f, 0.0f, 150.0f, 1.0f);
            emitter->update(&position, &velocity, &colour, true, TICK_DT);
        } else {
            emitter->update(&position, 0, 0, false, TICK_DT);
        }
    } else {
        BreathCount = 0;
        emitter->update(&position, 0, 0, false, TICK_DT);
    }
}

// Updates emitters 5 and 6: the impact burst after a landing (0xF0 position, 0x100 normal, 0xE0 strength) on a
// surface with impacts. Emitter 5 takes the big ones on surfaces with large impacts and reports them to the
// splash managers; emitter 6 the rest.
void cDynamicSprayFX::updateImpact()
{
    const tSurfData* surf = Surface;
    if (LandingStrength > kph2cps(1.0f) && surf->ImpactActive) {
        int active = 6;
        int other = 5;
        if (surf->ImpactLarge && LandingStrength > kph2cps(10.0f)) {
            active = 5;
            other = 6;
        }
        if (active == 5 && !mPlayingNIS) {
            SSXApp->Splashes.push_back({LandingPos, LandingStrength}); // ONLINE: for the HUD's drops (visualfx/splashfx.h)
        }
        t4Vector position = LandingPos;
        float rate = 1.0f;
        if (active == 6) {
            position += LandingNormal * 20.0f;
            rate = 0.5f;
        } else {
            position += LandingNormal * 45.0f;
        }
        float strength = clampf(LandingStrength / kph2cps(120.0f), 0.0f, 1.0f);
        float level = BodySnow;
        if (level < 1.0f || active == 5) {
            if (RiderMotionState == 2) {
                if (level < 2.0f) {
                    float next = level + (strength + strength) * rate;
                    BodySnow = minf(next, 2.0f);
                }
            } else if (!Unknown114) {
                if (level < 1.5f) {
                    BodySnow = ps2_min((level + strength * (rate * 1.5f)), 2.0f);
                }
            } else if (level < 1.0f) {
                BodySnow = ps2_min((level + strength * rate), 2.0f);
            }
        }
        float spread = 25.0f;
        if (surf->ImpactLarge && HasView) {
            spread = 60.0f;
        }
        {
            t4Vector jitter;
            jitter.z = 0.0f;
            jitter.w = 0.0f;
            jitter.x = FXRand(-spread, spread);
            jitter.y = FXRand(-spread, spread);
            position += jitter;
        }
        t4Vector slide = getVelocity() - GroundNormal * ((getVelocity() * GroundNormal) * 0.75f);
        float drag = 0.3f;
        if (!Unknown114) {
            drag = 0.4f;
        }
        t4Vector velocity = slide * drag;
        float alpha = 0.5f;
        if (!Unknown114) {
            alpha = 1.0f;
        }
        if (ImpactAlpha < alpha) {
            ImpactAlpha = alpha;
        } else {
            ImpactAlpha = ImpactAlpha * 0.8f + alpha * (1.0f - 0.8f);
        }
        t4Vector colour = SprayColour;
        colour.w = ImpactAlpha;
        Emitters[active].update(&position, &velocity, &colour, true, TICK_DT);
        Emitters[other].update(&LandingPos, 0, 0, false, TICK_DT);
        if (LandingStrength < kph2cps(3.0f)) {
            LandingStrength = 0;
        } else {
            float decay = surf->ImpactMultiplier;
            if (!HasView) {
                decay *= 0.4f;
            }
            LandingStrength = LandingStrength * decay;
        }
    } else {
        Emitters[6].update(&BoardPos, 0, 0, false, TICK_DT);
        Emitters[5].update(&BoardPos, 0, 0, false, TICK_DT);
        LandingStrength = 0;
    }
}

// Updates emitter 7: cloudy spray off the board on surfaces that have it, more likely the more the rider leans,
// digs across 0xC0 and the faster they go.
void cDynamicSprayFX::updateCloudySpray()
{
    float facing = EA::Math::fAbs(DigDir * VelocityDir);
    facing = facing + facing;
    cDynamicColourEmitter* emitter = &Emitters[7];
    float across = EA::Math::fAbs(minf(facing, 1.0f));
    float speed = (Speed - kph2cps(15.0f)) / kph2cps(45.0f);
    float lean = EA::Math::fAbs(Lean.Value) + across - 0.1f;
    float ramp = 1.0f;
    if (speed < 1.0f) {
        ramp = speed;
    }
    ramp *= ramp;
    float chance = lean * ramp;
    float roll = FXRand(0.4f);
    if (CanSpray && roll <= chance && Surface->CloudySprayActive && EA::Math::fAbs(PressSide) < 0.2f) {
        t4Vector position = BoardPos;
        float lift = FXRand(0.5f, 1.5f);
        position += GroundNormal * (lift * Surface->CloudySprayMaxHeight) - Velocity * 3.0f * TICK_DT * lift;
        t4Vector side = BoardXAxis % GroundNormal;
        if (Carve < 0.0f) {
            side = -side;
        }
        t4Vector forward = IsRidingFakie ? -BoardXAxis : BoardXAxis;
        t4Vector board = -forward * Speed;
        t4Vector rider = -Velocity;
        t4Vector push = (board - rider) * 0.3f;
        // The sideways part is scaled by 0 in retail.
        t4Vector velocity = getVelocity() * Profiles[7].Unknown[0] + side * Speed * 0.0f +
                            GroundNormal * Profiles[7].Unknown[1] + GroundNormal * Profiles[7].Unknown[2] * AbsSpeed +
                            push;
        emitter->update(&position, &velocity, &SprayColour, true, TICK_DT);
    } else {
        emitter->update(&BoardPos, 0, 0, false, TICK_DT);
    }
}

void cDynamicSprayFX::updateSnowBuildup()
{
    bool growing = false;
    cDynamicColourEmitter* emitter = &Emitters[8];
    if (!CanSpray || Surface->SnowBuildupAmount < 0.01f) {
        SnowBuildup = ps2_max((SnowBuildup - TICK_DT), 0.0f);
    } else {
        growing = true;
        SnowBuildup = ps2_min((SnowBuildup + tickStep(0.6f / 60.0f)), Surface->SnowBuildupAmount);
    }
    if (!CanSpray && getVelocity().z < -kph2cps(120.0f)) {
        SnowBuildup = 0;
    } else if (AbsSpeed < kph2cps(10.0f)) {
        SnowBuildup = 0;
    }
    t4Vector position = BoardPos;
    if (!growing && SnowBuildup > 0.0f) {
        float strength = SnowBuildup * 1.25f;
        float alpha = clampf(strength, 0.0f, 1.0f);
        if (getVelocity().z < 0.0f) {
            float fade = (getVelocity().z + kph2cps(120.0f)) / kph2cps(120.0f);
            alpha *= clampf(fade, 0.0f, 1.0f);
        }
        t4Vector colour = SprayColour;
        colour.w = alpha;
        t4Vector velocity = getVelocity() * Profiles[8].Unknown[0] + BoardYAxis * Profiles[8].Unknown[1] +
                            BoardYAxis * Profiles[8].Unknown[2] * AbsSpeed;
        jitterPosition(position);
        emitter->update(&position, &velocity, &colour, true, TICK_DT);
    } else {
        emitter->update(&BoardPos, 0, 0, false, TICK_DT);
    }
}

void cDynamicSprayFX::updateHipEmitter()
{
    cDynamicColourEmitter* emitter = &Emitters[9];
    if (BodySnow > 0.0f && Speed > kph2cps(3.0f)) {
        float strength = BodySnow * 1.5f;
        float alpha = clampf(strength, 0.0f, 1.0f);
        t4Vector colour = SprayColour;
        colour.w = alpha;
        t4Matrix& bone = AnimModel->SkelMatrices[BoneIndices[CurrentBone]];
        t4Vector position = bone.getOffset();
        t4Vector velocity = Velocity * Profiles[9].Unknown[0];
        emitter->update(&position, &velocity, &colour, true, TICK_DT);
        CurrentBone++;
        if (CurrentBone >= 30) {
            CurrentBone = 0;
        }
        if (RiderMotionState != 2) {
            BodySnow = ps2_max((BodySnow - TICK_DT), 0.0f);
        }
    } else {
        t4Matrix& hip = AnimModel->SkelMatrices[HipSkelIndex];
        t4Vector position = hip.getOffset();
        emitter->update(&position, 0, 0, false, TICK_DT);
    }
}

void cDynamicSprayFX::addLanding(const t4Vector& pos, const t4Vector& normal, int surface, float speed, int unknown)
{
    t4Vector delta = LandingPos - pos;
    float speedAbs = EA::Math::fAbs(speed);
    float distance = EA::Math::fAbs(~delta);
    float limit = 180.0f;
    if (HasView) {
        limit = 100.0f;
    }
    if (LandingStrength < speedAbs) {
        if (limit < distance || (DoForceBoardVisualFXForNIS() && IsOnGroundInNIS())) {
            if (!unknown) {
                LandingStrength = speedAbs + speedAbs;
            } else {
                LandingStrength = speedAbs;
            }
            LandingPos = pos;
            LandingNormal = normal;
            LandingSurface = surface;
            Unknown114 = unknown;
        }
    }
}

void cDynamicSprayFX::render()
{
    { // ONLINE: whether they are in view isn't known here
        for (int i = 0; i < 10; i++) {
            cDynamicColourEmitter* emitter = &Emitters[i];
            if (emitter->m_enabled && emitter->getEnabledCount() > 0) {
                drawParticles(*emitter, SSXApp->Effects[getAIIndex()]);
            }
        }
    }
}

// Picks which of the ten emitters run for the rider's level of detail (cRider::mRiderLOD, copied to 0x128).
void cDynamicSprayFX::updateLOD()
{
    int lod = mRiderLOD;
    bool nearOrNIS;
    LOD = lod;
    switch (lod) {
    case 0:
        Emitters[5].m_enabled = true;
        Emitters[6].m_enabled = true;
        Emitters[0].m_enabled = true;
        nearOrNIS = HasView || mPlayingNIS;
        Emitters[4].m_enabled = nearOrNIS;
        Emitters[1].m_enabled = HasView;
        Emitters[2].m_enabled = HasView;
        Emitters[3].m_enabled = HasView;
        Emitters[7].m_enabled = HasView;
        Emitters[8].m_enabled = HasView;
        Emitters[9].m_enabled = HasView;
        break;
    case 1:
        Emitters[5].m_enabled = lod;
        Emitters[6].m_enabled = lod;
        Emitters[0].m_enabled = lod;
        Emitters[1].m_enabled = HasView;
        Emitters[2].m_enabled = HasView;
        Emitters[3].m_enabled = HasView;
        Emitters[7].m_enabled = HasView;
        Emitters[8].m_enabled = HasView;
        Emitters[4].m_enabled = false;
        Emitters[9].m_enabled = false;
        break;
    default:
        Emitters[5].m_enabled = true;
        Emitters[6].m_enabled = HasView;
        Emitters[1].m_enabled = false;
        Emitters[0].m_enabled = false;
        Emitters[2].m_enabled = false;
        Emitters[3].m_enabled = false;
        Emitters[7].m_enabled = false;
        Emitters[4].m_enabled = false;
        Emitters[8].m_enabled = false;
        Emitters[9].m_enabled = false;
    }
}

// Resizes the particle profiles of emitters 5 and 6 for the rider's view (set at 0x124), then restarts them.
void cDynamicSprayFX::resizeForView()
{
    HasView = ViewIndex >= 0;
    if (HasView) {
        Profiles[5].Data.Size = 55.0f;
        Profiles[5].Data.SizeR = 25.0f;
        Profiles[5].Data.SizeFinal = 170.0f;
        Profiles[6].Data.Size = 30.0f;
        Profiles[6].Data.SizeR = 20.0f;
        Profiles[6].Data.SizeFinal = 60.0f;
    } else {
        Profiles[5].Data.Size = 24.75f;
        Profiles[5].Data.SizeR = 5.0f;
        Profiles[5].Data.SizeFinal = 76.5f;
        Profiles[6].Data.Size = 19.5f;
        Profiles[6].Data.SizeR = 8.0f;
        Profiles[6].Data.SizeFinal = 39.0f;
    }
    Emitters[5].setupEmitter(&Profiles[5].Data, Emitters[5].m_emitter.SeedX0);
    Emitters[6].setupEmitter(&Profiles[6].Data, Emitters[6].m_emitter.SeedX0);
}

} // namespace ssx::online::ssx3::game
