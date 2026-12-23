// Copied from SSX 3 (the decomp's src/render/particle.cpp).
#include "common.h"
#include "visualfx/fxworld.h"
#include "bx/bxutil.h"
#include "eamath.h"
#include "outside.h"
#include "render/particle.h"
#include "render/graphicsman.h"
#include "object/particlenode.h"

namespace ssx::online::ssx3::game {

// The draw-state blend mode for each emitter BlendMode.
static const int gBlendTable[4] = {7, 5, 9, 0};

void tParticleEmitter::init(int numParticles, int numBlur, float endTime, float blurStep, const t4Vector& force,
                            float damp)
{
    NumParticles = numParticles;
    NumBlur = numBlur;
    TimeStep = endTime * damp / (float)numParticles;
    Force = force / damp / damp;
    Damp = damp;
    BlurAlpha = 1.0f / (float)NumBlur;
    BlurStep = blurStep * damp;
    UpperUV = t4Vector::Zero;
    LowerUV = t4Vector(1.0f, 1.0f, 0.0f, 0.0f);
}

// Picks new random seeds, each in [1, 2).
void tParticleEmitter::randomize()
{
    SeedX0 = FXRand(1.0f) + 1.0f;
    SeedX1 = FXRand(1.0f) + 1.0f;
    SeedV0 = FXRand(1.0f) + 1.0f;
    SeedV1 = FXRand(1.0f) + 1.0f;
    SeedV2 = FXRand(1.0f) + 1.0f;
    SeedC0 = FXRand(1.0f) + 1.0f;
    SeedC1 = FXRand(1.0f) + 1.0f;
    SeedSize = FXRand(1.0f) + 1.0f;
    SeedLife = FXRand(1.0f) + 1.0f;
}

void tParticleEmitter::setSize(float size, float finalSize, float sizeRandom)
{
    SizeR = sizeRandom;
    Size0 = size - sizeRandom * 1.5f;
    SizeFinalDelta = finalSize - size;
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
    Xr0 = t4Vector::Zero;
    Xr1 = t4Vector::Zero;
}

void tParticleEmitter::setLine(const t4Vector& start, const t4Vector& end)
{
    // Retail takes Zero's address before the vector math.
    const t4Vector& zero = t4Vector::Zero;
    Position = start * 2.0f - end;
    Xr0 = end - start;
    Xr1 = zero;
}

// Particles start on the plane around center spanned by the two axes.
void tParticleEmitter::setPlane(const t4Vector& center, const t4Vector& axis0, const t4Vector& axis1)
{
    float scale = 2.0f;
    Position = center - (axis0 + axis1) * 3.0f;
    Xr0 = axis0 * scale;
    Xr1 = axis1 * scale;
}

void tParticleEmitter::setMotion(const t4Vector& motion, float duration)
{
    Xi = motion * TimeStep / (duration * Damp);
}

void tParticleEmitter::stopMotion()
{
    Xi = t4Vector::Zero;
}

// A random cone around velocity: spread is the half-width as a fraction of the speed. The ?: picks between two
// cross products (not two axes): the join after them is what keeps the Zero and 1.5 set-up below the normalise.
void tParticleEmitter::setVelocity(const t4Vector& velocity, float spread)
{
    V0 = velocity / Damp;
    float speed = ~V0;
    t4Vector side = !(velocity.x != 0.0f ? velocity % t4Vector::YAxis : velocity % t4Vector::XAxis);
    Vr0 = side * spread * speed;
    Vr1 = V0 % side * spread;
    Vr2 = t4Vector::Zero;
    V0 -= (Vr0 + Vr1 + Vr2) * 1.5f;
}

void tParticleEmitter::setVelocity(const t4Vector& velocity, const t4Vector& range0, const t4Vector& range1,
                                   const t4Vector& range2)
{
    Vr0 = range0 / Damp;
    float scale = 1.5f;
    Vr1 = range1 / Damp;
    Vr2 = range2 / Damp;
    V0 = velocity / Damp - (Vr0 + Vr1 + Vr2) * scale;
}

void tParticleEmitter::setColour(const t4Vector& start, const t4Vector& end, const t4Vector& range0,
                                 const t4Vector& range1, float duration)
{
    C0 = start - (range0 + range1) * 1.5f;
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

// Steps time, then replaces each particle that ran out: moves the emitter on and re-seeds. The loop test is
// written out in front of the body (retail copies it); nextRand returns the new seed, which keeps $f0 busy at the exit test.
void tParticleEmitter::stepContinous(float time)
{
    step(time);
    for (;;) {
        float timeStep = TimeStep;
        float endTime = EndTime;
        if (!((float)NumParticles * timeStep < endTime))
            break;
        EndTime = endTime - timeStep;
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

// A box round every particle the emitter can make over its life: the spawn box (the random seeds are in [1, 2)),
// moved along each corner's path to the end of the longest life (the drag time capped at 2.7) and to each axis's
// turning point, where the drag curve stops the motion, when that comes first.
void tParticleEmitter::calcBoundBox(tBoundBox& box)
{
    float lifeA = Life0 + LifeR;
    float lifeB = Life0 + LifeR * 2.0f;
    float life = lifeA > lifeB ? lifeA : lifeB;

    box.MinPoint = box.MaxPoint = Position + Xr0 + Xr1;
    box.add(Position + Xr0 * 2.0f + Xr1);
    box.add(Position + Xr0 + Xr1 * 2.0f);
    box.add(Position + Xr0 * 2.0f + Xr1 * 2.0f);
    box.add(Position + Xr0 * 2.0f + Xr1 + Xi * static_cast<float>(NumParticles));
    box.add(Position + Xr0 + Xr1 * 2.0f + Xi * static_cast<float>(NumParticles));
    box.add(Position + Xr0 * 2.0f + Xr1 * 2.0f + Xi * static_cast<float>(NumParticles));
    tBoundBox start = box;

    tBoundBox velocity;
    velocity.MinPoint = velocity.MaxPoint = V0 + Vr0 + Vr1 + Vr2;
    velocity.add(V0 + Vr0 * 2.0f + Vr1 + Vr2);
    velocity.add(V0 + Vr0 + Vr1 * 2.0f + Vr2);
    velocity.add(V0 + Vr0 + Vr1 + Vr2 * 2.0f);
    velocity.add(V0 + Vr0 * 2.0f + Vr1 * 2.0f + Vr2);
    velocity.add(V0 + Vr0 * 2.0f + Vr1 + Vr2 * 2.0f);
    velocity.add(V0 + Vr0 + Vr1 * 2.0f + Vr2 * 2.0f);
    velocity.add(V0 + Vr0 * 2.0f + Vr1 * 2.0f + Vr2 * 2.0f);

    t4Vector offsetMax = Force - velocity.MaxPoint;
    t4Vector offsetMin = Force - velocity.MinPoint;
    // Where each corner is at the end of the longest life, then at each axis's turning point; the drag curve
    // is t * (0.113 * t - 0.73).
    {
        float drag = (ps2_min(life, 2.7f)) * ((ps2_min(life, 2.7f)) * 0.113f + -0.73f);
        box.add(start.MinPoint + Force * life + offsetMax * drag);
        box.add(start.MinPoint + Force * life + offsetMin * drag);
        box.add(start.MaxPoint + Force * life + offsetMax * drag);
        box.add(start.MaxPoint + Force * life + offsetMin * drag);
    }

    float turnX0 = (Force.x / (velocity.MinPoint.x - Force.x) - -0.73f) * (1.0f / (2.0f * 0.113f));
    float turnX1 = (Force.x / (velocity.MaxPoint.x - Force.x) - -0.73f) * (1.0f / (2.0f * 0.113f));
    float turnY0 = (Force.y / (velocity.MinPoint.y - Force.y) - -0.73f) * (1.0f / (2.0f * 0.113f));
    float turnY1 = (Force.y / (velocity.MaxPoint.y - Force.y) - -0.73f) * (1.0f / (2.0f * 0.113f));
    float turnZ0 = (Force.z / (velocity.MinPoint.z - Force.z) - -0.73f) * (1.0f / (2.0f * 0.113f));
    float turnZ1 = (Force.z / (velocity.MaxPoint.z - Force.z) - -0.73f) * (1.0f / (2.0f * 0.113f));
    if (turnX0 > 0.0f) {
        turnX0 = ps2_min(turnX0, 2.7f);
        {
            float drag = turnX0 * (turnX0 * 0.113f + -0.73f);
            box.add(start.MinPoint + Force * turnX0 + offsetMax * drag);
            box.add(start.MinPoint + Force * turnX0 + offsetMin * drag);
            box.add(start.MaxPoint + Force * turnX0 + offsetMax * drag);
            box.add(start.MaxPoint + Force * turnX0 + offsetMin * drag);
        }
    }
    if (turnX1 > 0.0f) {
        turnX1 = ps2_min(turnX1, 2.7f);
        {
            float drag = turnX1 * (turnX1 * 0.113f + -0.73f);
            box.add(start.MinPoint + Force * turnX1 + offsetMax * drag);
            box.add(start.MinPoint + Force * turnX1 + offsetMin * drag);
            box.add(start.MaxPoint + Force * turnX1 + offsetMax * drag);
            box.add(start.MaxPoint + Force * turnX1 + offsetMin * drag);
        }
    }
    if (turnY0 > 0.0f) {
        turnY0 = ps2_min(turnY0, 2.7f);
        {
            float drag = turnY0 * (turnY0 * 0.113f + -0.73f);
            box.add(start.MinPoint + Force * turnY0 + offsetMax * drag);
            box.add(start.MinPoint + Force * turnY0 + offsetMin * drag);
            box.add(start.MaxPoint + Force * turnY0 + offsetMax * drag);
            box.add(start.MaxPoint + Force * turnY0 + offsetMin * drag);
        }
    }
    if (turnY1 > 0.0f) {
        turnY1 = ps2_min(turnY1, 2.7f);
        {
            float drag = turnY1 * (turnY1 * 0.113f + -0.73f);
            box.add(start.MinPoint + Force * turnY1 + offsetMax * drag);
            box.add(start.MinPoint + Force * turnY1 + offsetMin * drag);
            box.add(start.MaxPoint + Force * turnY1 + offsetMax * drag);
            box.add(start.MaxPoint + Force * turnY1 + offsetMin * drag);
        }
    }
    if (turnZ0 > 0.0f) {
        turnZ0 = ps2_min(turnZ0, 2.7f);
        {
            float drag = turnZ0 * (turnZ0 * 0.113f + -0.73f);
            box.add(start.MinPoint + Force * turnZ0 + offsetMax * drag);
            box.add(start.MinPoint + Force * turnZ0 + offsetMin * drag);
            box.add(start.MaxPoint + Force * turnZ0 + offsetMax * drag);
            box.add(start.MaxPoint + Force * turnZ0 + offsetMin * drag);
        }
    }
    if (turnZ1 > 0.0f) {
        turnZ1 = ps2_min(turnZ1, 2.7f);
        {
            float drag = turnZ1 * (turnZ1 * 0.113f + -0.73f);
            box.add(start.MinPoint + Force * turnZ1 + offsetMax * drag);
            box.add(start.MinPoint + Force * turnZ1 + offsetMin * drag);
            box.add(start.MaxPoint + Force * turnZ1 + offsetMax * drag);
            box.add(start.MaxPoint + Force * turnZ1 + offsetMin * drag);
        }
    }
}

cStaticEmitter::cStaticEmitter()
{
    m_initialized = false;
    mCurrentFlipTexture = 0.0f;
}

// Sets the emitter up from a particle effect's data, in the space of transform. A seed below 0 picks random seeds;
// otherwise it becomes SeedX0. An effect with a negative Duration starts at its average life.
void tParticleEmitter::setupEmitter(const t4Matrix& transform, const tParticleData* data, tBoundBox& box,
                                    float seed)
{
    setSize(data->Size, data->SizeFinal, data->SizeR);
    setLife(data->Life - data->LifeR * 0.5f, data->Life + data->LifeR * 0.5f);
    if (seed < 0.0f) {
        randomize();
    } else {
        SeedX0 = seed;
    }
    stopMotion();
    Position = transform * t4Vector(data->OffX, data->OffY, data->OffZ, 1.0f);
    Xr0 = transform * t4Vector(data->R0X, data->R0Y, data->R0Z, 0.0f);
    Xr1 = transform * t4Vector(data->R1X, data->R1Y, data->R1Z, 0.0f);
    Position -= (Xr0 + Xr1) * 1.5f;
    V0 = transform * t4Vector(data->VelX, data->VelY, data->VelZ, 0.0f) / data->Damp;
    Vr0 = transform * t4Vector(data->R0VX, data->R0VY, data->R0VZ, 0.0f) / data->Damp;
    Vr1 = transform * t4Vector(data->R1VX, data->R1VY, data->R1VZ, 0.0f) / data->Damp;
    Vr2 = transform * t4Vector(data->R2VX, data->R2VY, data->R2VZ, 0.0f) / data->Damp;
    V0 -= (Vr0 + Vr1 + Vr2) * 1.5f;
    setColour(128.0f * t4Vector(data->StartColR, data->StartColG, data->StartColB, data->StartColA),
              128.0f * t4Vector(data->EndColR, data->EndColG, data->EndColB, data->EndColA),
              128.0f * t4Vector(data->R0R, data->R0G, data->R0B, data->R0A),
              128.0f * t4Vector(data->R1R, data->R1G, data->R1B, data->R1A), data->Life + data->LifeR * 0.5f);
    setTime(data->Duration < 0.0f ? data->Life + data->LifeR * 0.5f : 0.0f);
    calcBoundBox(box);
}

void cStaticEmitter::setupEmitter(const t4Matrix& transform, const tParticleData* data)
{
    mNumFlipTextures = data->NumFlipTextures;
    mFlipTextureRate = data->FlipTextureRate;
    TextureId = data->TextureId;
    BlendMode = data->BlendMode;
    // The emitter lasts until its last particle dies.
    Duration = data->Duration < 0.0f ? data->Duration : data->Duration + data->Life + data->LifeR * 0.5f;
    float endTime = data->Duration >= 0.0f ? data->Duration : data->Life + data->LifeR * 0.5f;
    Emitter.init(data->NumParticles, data->NumBlur, endTime, data->BlurStep,
                 t4Vector(data->ForceX, data->ForceY, data->ForceZ, 0.0f), data->Damp);
    Emitter.setupEmitter(transform, data, BoundBox, -1.0f);
}

void cStaticEmitter::setTime(float duration)
{
    if (duration == 0.0f) {
        Emitter.setTime(0.0f);
    } else {
        Duration = duration;
        Emitter.setTime(duration);
    }
}

cStaticEmitter::~cStaticEmitter()
{
}

// Moves the particles on a tick (a negative duration never runs out) and advances the flipbook texture.
void cStaticEmitter::update(float elapsed)
{
    if (Duration == 0.0f) {
        return;
    }
    if (Duration < 0.0f) {
        Emitter.stepContinous(1.0f / cAppMan::getAppMan()->getTimerHz());
    } else {
        Emitter.step(1.0f / cAppMan::getAppMan()->getTimerHz());
        Duration -= 1.0f / cAppMan::getAppMan()->getTimerHz();
        if (Duration < 0.0f) {
            Duration = 0.0f;
        }
    }
    mCurrentFlipTexture += mFlipTextureRate * elapsed;
    if (static_cast<int>(mCurrentFlipTexture) >= mNumFlipTextures) {
        mCurrentFlipTexture = 0.0f;
    }
    m_initialized = true;
}

void cStaticEmitter::render(const tBoundBox& bbox, const t4Vector& pos)
{
    BoundBox = bbox;
    Emitter.Position = pos;
    render();
}

// Draws the emitter with its own draw state unless its bounding box is entirely outside the view.
void cStaticEmitter::render()
{
    cGraphicsMan* graphics = GrMan;
    if (graphics->ClipBoundBox(BoundBox.MinPoint, BoundBox.MaxPoint, graphics->GetNetMatrix()) == 1) {
        return;
    }
    if (!m_initialized) {
        return;
    }
    int blendMode = gBlendTable[BlendMode & 3];
    graphics->PushDrawState();
    graphics->SetDrawLayer(7);
    graphics->SetDepthMask(1);
    graphics->SetPixelTest(0, 0, 0x14);
    graphics->SetBlendMode(blendMode);
    graphics->SetTexture(GrMan->getEffectTexMap(TextureId + static_cast<int>(mCurrentFlipTexture)), 0);
    graphics->RenderParticleEmitter(Emitter);
    graphics->PopDrawState();
}

// A dynamic emitter's draw state. ONLINE: as cBaseClass_DynamicEmitter::setupEmitter makes it, which the game keeps with it.
static sDrawState emitterDrawState(int blendMode, int layer, int textureId)
{
    sDrawState state = sDrawState::s_defaultDrawState;
    state.depthMaskMode(1);
    state.alphaTestMode(0);
    state.alphaSortMode(2);
    state.alphaSortRef(0);
    state.Unknown0[1] = (state.Unknown0[1] & ~0x7C) | ((gBlendTable[blendMode & 3] << 2) & 0x7C);
    state.Unknown8 = (state.Unknown8 & ~0x3E0) | ((layer << 5) & 0x3E0);
    state.m_textureState.m_texid[0] = textureId;
    return state;
}

cBaseClass_DynamicEmitter::cBaseClass_DynamicEmitter()
    : mNumFlipTextures(0),
      mCurrentFlipTexture(0.0f),
      mFlipTextureRate(0.0f),
      m_initialized(false),
      m_enabled(true),
      m_numSubEmitters(-1),
      m_subEmitterId(0),
      m_positions(0),
      m_velocities(0),
      m_enabledCount(0)
{
}

cBaseClass_DynamicEmitter::~cBaseClass_DynamicEmitter()
{
    purge(true);
}

void cBaseClass_DynamicEmitter::Allocate()
{
    t4Vector*& positions = m_positions;
    positions = new t4Vector[m_numSubEmitters];
    t4Vector*& velocities = m_velocities;
    velocities = new t4Vector[m_numSubEmitters];
}

void cBaseClass_DynamicEmitter::purge(bool full)
{
    if (m_positions)
    {
        delete[] m_positions;
        m_positions = 0;
    }
    if (m_velocities)
    {
        delete[] m_velocities;
        m_velocities = 0;
    }
    if (full)
    {
        m_numSubEmitters = -1;
        m_initialized = false;
    }
}

void cBaseClass_DynamicEmitter::reset()
{
    m_subEmitterId = 0;
    for (int i = 0; i < m_numSubEmitters; i++)
    {
        m_positions[i] = t4Vector::Zero;
        m_velocities[i] = t4Vector::Zero;
        m_subEmitterId = 0;
        m_enabledCount = 0;
    }
}

// EA::Math::fCeil with the truncation written in place (DevvyDont's CeilF form): truncates towards zero through
// an int, then steps up one when that is below x.
static inline float emitterCeil(float x)
{
    float t = static_cast<float>(static_cast<int>(x));
    if (t < x) {
        t += 1.0f;
    }
    return t;
}

// One sub-emitter is restarted each 60th of a second, so there is one for each frame a particle batch lives.
void cBaseClass_DynamicEmitter::setupEmitter(const tParticleData* data, float time)
{
    mNumFlipTextures = data->NumFlipTextures;
    mFlipTextureRate = data->FlipTextureRate;
    if (mNumFlipTextures >= 2) {
        float frame = mNumFlipTextures;
        frame *= FXRand(1.0f);
        mCurrentFlipTexture = frame;
    } else {
        mCurrentFlipTexture = 0.0f;
    }
    TextureId = data->TextureId;
    BlendMode = data->BlendMode;
    Duration = data->Duration < 0.0f ? data->Duration : data->Duration + data->Life + data->LifeR * 0.5f;
    float life = data->Duration;
    bool resized = false;
    if (!(life >= 0.0f)) {
        life = data->Life + data->LifeR * 0.5f;
    }
    float frames = life * port_tick_hz;
    if (m_numSubEmitters != static_cast<int>(emitterCeil(frames))) {
        m_numSubEmitters = static_cast<int>(emitterCeil(frames));
        resized = true;
    }
    m_currPosition = t4Vector::Zero;
    m_currVelocity = t4Vector::Zero;
    m_currColour = t4Vector::Zero;
    float endTime = data->Duration >= 0.0f ? data->Duration : data->Life + data->LifeR * 0.5f;
    m_emitter.init(data->NumParticles * m_numSubEmitters, data->NumBlur,
                   endTime, data->BlurStep,
                   t4Vector(data->ForceX, data->ForceY, data->ForceZ, 0.0f), data->Damp);
    m_emitter.setupEmitter(t4Matrix::Identity, data, m_boundBox, time);
    if (resized) {
        purge(false);
        Allocate();
        reset();
    }
    m_initialized = true;
}

// Restarts the next sub-emitter at the given (or last) position and velocity. The velocity's w is the
// sub-emitter's life state (0 while disabled), and m_enabledCount counts the live ones.
void cBaseClass_DynamicEmitter::updateBASE(const t4Vector* position, const t4Vector* velocity, bool enabled,
                                           float time)
{
    if (!m_enabled) {
        return;
    }
    // PORT: there is one sub-emitter for each update a batch lives; a new update rate needs another number of them.
    if (m_numSubEmitters > 0 && m_emitter.Damp > 0.0f) {
        float updates = m_emitter.TimeStep * m_emitter.NumParticles / m_emitter.Damp * port_tick_hz;
        int needed = static_cast<int>(emitterCeil(updates - 0.01f));
        if (needed > 0 && (needed > m_numSubEmitters + 1 || needed < m_numSubEmitters - 1)) {
            int each = m_emitter.NumParticles / m_numSubEmitters;
            m_emitter.TimeStep *= static_cast<float>(m_numSubEmitters) / needed;
            m_emitter.NumParticles = each * needed;
            m_numSubEmitters = needed;
            purge(false);
            Allocate();
            reset();
        }
    }
    bool wasEnabled = m_velocities[m_subEmitterId].w > 0.0f;
    if (wasEnabled) {
        if (!enabled) {
            m_enabledCount--;
        }
    } else if (enabled) {
        m_enabledCount++;
    }
    if (position != 0) {
        m_currPosition = *position;
    } else {
        position = &m_currPosition;
    }
    if (velocity != 0) {
        m_currVelocity = *velocity;
    } else {
        velocity = &m_currVelocity;
    }
    m_positions[m_subEmitterId] = *position;
    m_positions[m_subEmitterId].w = 0.0f;
    m_velocities[m_subEmitterId] = *velocity;
    m_velocities[m_subEmitterId].w = enabled ? FXRand(1.0f) + 1.0f : 0.0f;
    if (--m_subEmitterId < 0) {
        m_subEmitterId = m_numSubEmitters - 1;
    }
    mCurrentFlipTexture += mFlipTextureRate * time;
    if (static_cast<int>(mCurrentFlipTexture) >= mNumFlipTextures) {
        mCurrentFlipTexture = 0.0f;
    }
}

void cBaseClass_DynamicEmitter::setTime(float duration)
{
    if (duration == 0.0f) {
        m_emitter.setTime(0.0f);
    } else {
        Duration = duration;
        m_emitter.setTime(duration);
    }
}

cDynamicColourEmitter::cDynamicColourEmitter()
{
    m_IsAvalanche = false;
    m_colours = 0;
}

cDynamicColourEmitter::~cDynamicColourEmitter()
{
    cDynamicColourEmitter::purge(false);
}

void cDynamicColourEmitter::Allocate()
{
    // Retail takes m_colours' address before the base call (it keeps this + 0x204 in a saved register).
    tByteColour** colours = &m_colours;
    cBaseClass_DynamicEmitter::Allocate();
    *colours = new tByteColour[m_numSubEmitters];
}

void cDynamicColourEmitter::purge(bool full)
{
    if (m_colours)
    {
        delete[] m_colours;
        m_colours = 0;
    }
    cBaseClass_DynamicEmitter::purge(full);
}

void cDynamicColourEmitter::reset()
{
    cBaseClass_DynamicEmitter::reset();
    for (int i = 0; i < m_numSubEmitters; i++) {
        static tByteColour clear(0, 0, 0, 0);
        m_colours[i] = clear;
    }
}

// Stores the next particle's colour as clamped bytes, then runs the base update.
void cDynamicColourEmitter::update(const t4Vector* position, const t4Vector* velocity, const t4Vector* colour,
                                   bool enabled, float time)
{
    if (colour != 0) {
        m_currColour = *colour;
    } else {
        colour = &m_currColour;
    }
    float alphaScaled = colour->w * 255.0f;
    float alpha = alphaScaled >= 0.0f ? (ps2_min(alphaScaled, 255.0f)) : 0.0f;
    m_colours[m_subEmitterId].a = static_cast<int>(alpha);
    float redScaled = colour->x * 255.0f;
    float red = redScaled >= 0.0f ? (ps2_min(redScaled, 255.0f)) : 0.0f;
    m_colours[m_subEmitterId].r = static_cast<int>(red);
    float greenScaled = colour->y * 255.0f;
    float green = greenScaled >= 0.0f ? (ps2_min(greenScaled, 255.0f)) : 0.0f;
    m_colours[m_subEmitterId].g = static_cast<int>(green);
    float blueScaled = colour->z * 255.0f;
    float blue = blueScaled >= 0.0f ? (ps2_min(blueScaled, 255.0f)) : 0.0f;
    m_colours[m_subEmitterId].b = static_cast<int>(blue);
    updateBASE(position, velocity, enabled, time);
}

// Draws the emitter's particles with its texture and blend mode, on that layer.
void cDynamicEmitter::render(int layer)
{
    if (m_enabled && m_enabledCount) {
        cGraphicsMan* graphics = GrMan;
        int textureId = graphics->getEffectTexMap(TextureId + static_cast<int>(mCurrentFlipTexture));
        if (textureId >= 0) {
            graphics->PushDrawState();
            graphics->SetDrawState(emitterDrawState(BlendMode, layer, textureId));
            graphics->RenderDynamicParticleEmitter(this);
            graphics->PopDrawState();
        }
    }
}

// Draws the emitter's particles with its texture and blend mode, on that layer.
void cDynamicColourEmitter::render(int layer)
{
    if (m_enabled && m_enabledCount) {
        cGraphicsMan* graphics = GrMan;
        int textureId = graphics->getEffectTexMap(TextureId + static_cast<int>(mCurrentFlipTexture));
        if (textureId >= 0) {
            graphics->PushDrawState();
            graphics->SetDrawState(emitterDrawState(BlendMode, layer, textureId));
            graphics->RenderDynamicParticleEmitter(this);
            graphics->PopDrawState();
        }
    }
}

} // namespace ssx::online::ssx3::game
