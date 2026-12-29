// Copied from SSX Tricky's decomp (ai/boarderrender.cpp): changed only to run in SSX Online (// ONLINE:); without the lights, the signs over riders and the
// rider themself, whom the engine draws, as it does the shadow.
#include "ai/boardspray.h"
#include "ai/boarder.h"
#include "ai/boardercache.h"
#include "ai/boarderhandler.h"
#include "bx/math3d.h"
#include "math/eamath.h"
#include "math/matrix.h"
#include "outside.h"
#include "path/pathsys.h"
#include "render/graphicsman.h"
#include "render/particleman.h"
#include "ui/overlaycolours.h"

namespace ssx::online::tricky::ride {
// Descriptive name: the smaller of the two.
static inline float minFloat(float a, float b) { return b < a ? b : a; }

// Descriptive name: the age a strip goes at.
static const float kStripLife = 0.9949894f;
// Descriptive name: the speed the strips stop growing at.
static const float kStripMaxSpeed = 608.3426f;

// Descriptive name: the velocity of thrown snow, from the rider's along the snow and the snow's normal.
static inline t4Vector throwVelocity(const t4Vector& flat, const t4Vector& normal)
{
    static const float kMaxSpeed = 833.33333f; // 30 km/h
    float speed = ~flat * 0.7f;
    if (speed > kMaxSpeed) {
        return (kMaxSpeed / speed) * flat + (kMaxSpeed * 0.07f) * normal;
    }
    return flat + (speed * 0.07f) * normal;
}

// Descriptive name: moves the colour part of the way to the grey of the same brightness.
static inline void greyOut(tARGB& colour, float amount)
{
    float average = (colour.R + colour.G + colour.B) * (1.0f / 3.0f);
    colour.R += amount * (average - colour.R);
    colour.G += amount * (average - colour.G);
    colour.B += amount * (average - colour.B);
}

// Descriptive name: keeps every channel of the colour inside the range.
static inline void clampColour(tARGB& colour, float lo, float hi)
{
    colour.R = bracket(lo, colour.R, hi);
    colour.G = bracket(lo, colour.G, hi);
    colour.B = bracket(lo, colour.B, hi);
    colour.A = bracket(lo, colour.A, hi);
}

cSnowStrips::cSnowStrips()
{
    reset();
}

void cSnowStrips::reset()
{
    NumStrips = 0;
    NewestStrip = 0;
    RecentTrail = 0;
    NextStripTime = 0;
}

// Shapes a strip as an arch of a jittered radius, leaning along the velocity.
void cSnowStrips::shapeArch(tSnowStrip& strip, float size, const t4Vector& normal, const t4Vector& forward,
                                      const t4Vector& side, float jitter, float alpha, float rise)
{
    float scale = 1.0f; // the random share of the radius
    for (int i = 0; i < strip.NumPoints - 1; i++) {
        scale += FXfrand(-0.3f, 0.3f);
        if (scale < 0.8f) {
            scale = 1.6f - scale;
        }
        if (scale > 1.2f) {
            scale = 2.4f - scale;
        }
        float angle = (i * 2) * EA::Math::kPi / (strip.NumPoints - 1.0f);
        float wave = fabsf(minradian(angle) / EA::Math::kPi) * 2.0f - 1.0f;
        float sine, cosine;
        fSinCos(angle, &sine, &cosine);
        t4Vector offset = cosine * forward + sine * side;
        float radius = (1.0f - jitter * wave) * scale * size;
        strip.Offsets[i] = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
        strip.Velocities[i] = radius * (offset + rise * normal);
        strip.Alphas[i] = alpha * scale;
    }
    strip.Offsets[strip.NumPoints - 1] = strip.Offsets[0];
    strip.Velocities[strip.NumPoints - 1] = strip.Velocities[0];
    strip.Alphas[strip.NumPoints - 1] = strip.Alphas[0];
}

// Shapes a strip as a fan, tapering to its two ends.
// Partial: see doc/problematic_functions.md.
void cSnowStrips::shapeFan(tSnowStrip& strip, float size, const t4Vector& normal, const t4Vector& forward,
                                          const t4Vector& side, const t4Vector& across, float width,
                                          float alpha, float rise)
{
    float scale = 1.0f; // the random share of the radius
    float spread = FXfrand(EA::Math::kPi / 6.0f, EA::Math::kPi * 55.0f / 180.0f); // half the fan's angle
    for (int i = 0; i < strip.NumPoints; i++) {
        scale += FXfrand(-0.3f, 0.3f);
        if (scale < 0.8f) {
            scale = 1.6f - scale;
        }
        if (scale > 1.2f) {
            scale = 2.4f - scale;
        }
        float place = i / (strip.NumPoints - 1.0f) * 2.0f - 1.0f; // from -1 to 1
        float square = place * place;
        float sine, cosine;
        fSinCos(place * spread, &sine, &cosine);
        float taper = 1.0f - square * square;
        t4Vector offset = cosine * forward + sine * side;
        float radius = scale * size * taper;
        strip.Offsets[i] = across * width * place;
        strip.Velocities[i] = radius * (offset + rise * normal);
        strip.Alphas[i] = alpha * scale * taper;
    }
}

// Lays a strip where the rider is, once they have moved far enough.
void cSnowStrips::addTrail(cBoarder* boarder, const t4Vector& position, const t4Vector& velocity,
                                          const t4Vector& normal)
{
    const tSurfData* surface = &cAppMan::TheAppMan->Game->SnowCache->SurfData[boarder->SurfaceType];
    if (boarder->HitType == kHITTYPE_ANIMATED || surface->StripOpacity < 0.02f || normal.Vector.Z < 0.3f) {
        return;
    }
    float distance = ~(position - LastPosition);
    if (NumStrips != 0 && (distance == 0.0f || RecentTrail > 0.3f)) {
        return;
    }
    LastPosition = position;
    RecentTrail += 100.0f / distance;
    if (NumStrips < kMaxStrips) {
        NumStrips++;
    }
    NewestStrip = (NewestStrip + kMaxStrips - 1) % kMaxStrips;
    tSnowStrip& strip = Strips[NewestStrip];
    t4Vector flat = velocity - normal * (velocity * normal);
    t4Vector side = !(flat % normal);
    t4Vector forward = normal % side;
    strip.Life = kStripLife;
    strip.NumPoints = tSnowStrip::kMaxPoints;
    strip.Age = 0.0f;
    strip.Colour = boarder->Handler->TotalLight;
    strip.Position = position + 5.0f * normal;
    strip.Velocity = throwVelocity(boarder->Velocity - normal * (boarder->Velocity * normal), normal);
    float size = FXfrand(250.0f, 400.0f);
    shapeArch(strip, size, normal, forward, side, FXfrand(0.0f, 0.3f), surface->StripOpacity * 0.8f, 0.4f);
}

// Descriptive names, in cm/s: how hard a landing must be to throw up a strip, and from where on it gets no larger.
static const float kSoftLanding = 154.46002f;
static const float kHardLanding = 490.53189f;

// Throws up a strip from a landing.
void cSnowStrips::addLanding(cBoarder* boarder, float amount)
{
    const tSurfData* surface = &cAppMan::TheAppMan->Game->SnowCache->SurfData[boarder->SurfaceType];
    if (boarder->HitType == kHITTYPE_ANIMATED || surface->StripOpacity < 0.02f) {
        return;
    }
    float speed = amount * -0.28114587f;
    if (speed <= kSoftLanding) {
        return;
    }
    if (speed > kHardLanding) {
        speed = kHardLanding;
    }
    if (NumStrips < kMaxStrips) {
        NumStrips++;
    }
    NewestStrip = (NewestStrip + kMaxStrips - 1) % kMaxStrips;
    tSnowStrip& strip = Strips[NewestStrip];
    t4Vector flat = boarder->Velocity - boarder->GroundNormal * (boarder->Velocity * boarder->GroundNormal);
    t4Vector side = !(flat % boarder->GroundNormal);
    t4Vector forward = boarder->GroundNormal % side;
    strip.Life = (speed * (0.8f / kHardLanding) + 0.2f) * kStripLife;
    strip.NumPoints = tSnowStrip::kMaxPoints;
    strip.Age = 0.0f;
    strip.Colour = boarder->Handler->TotalLight;
    strip.Position = boarder->SurfacePos + 3.0f * boarder->GroundNormal;
    strip.Velocity = throwVelocity(flat, boarder->GroundNormal);
    shapeArch(strip, speed, boarder->GroundNormal, forward, side, bracket(0.2f, ~flat / ~boarder->Velocity, 0.8f),
              surface->StripOpacity * 0.8f, 0.4f);
}

// Throws up a new strip when the rider digs an edge in, and moves the old ones.
void cSnowStrips::update(cBoarder* boarder)
{
    RecentTrail *= 0.6666666f;
    float lean = EA::Math::fAbs(boarder->Brake.X);
    if (boarder->HitType != kHITTYPE_ANIMATED && lean > 0.7f && boarder->MotionState == MS_Ground) {
        const tSurfData* surface = &cAppMan::TheAppMan->Game->SnowCache->SurfData[boarder->SurfaceType];
        if (NextStripTime <= 0.0f || surface->StripOpacity < 0.02f) {
            float speed = ~boarder->Velocity * 0.5396713f;
            if (speed > 71.93751f) {
                if (speed > kStripMaxSpeed) {
                    speed = kStripMaxSpeed;
                }
                if (NumStrips < kMaxStrips) {
                    NumStrips++;
                }
                NewestStrip = (NewestStrip + kMaxStrips - 1) % kMaxStrips;
                tSnowStrip& strip = Strips[NewestStrip];
                const t4Vector& normal = boarder->GroundNormal;
                t4Vector flat = boarder->Velocity - normal * (boarder->Velocity * normal);
                t4Vector across = getRow(boarder->BoardMatrix, 0);
                across = !(across - (across * normal) * normal);
                t4Vector forward = !flat;
                t4Vector side = forward % normal;
                if (across * side < 0.0f) {
                    side = -1.0f * side;
                }
                strip.Age = 0.0f;
                strip.NumPoints = 12;
                strip.Life = (speed * (0.8f / kStripMaxSpeed) + 0.2f) * kStripLife;
                strip.Colour = boarder->Handler->TotalLight;
                strip.Position = boarder->SurfacePos;
                strip.Velocity = flat;
                shapeFan(strip, speed, normal, forward, side, across, 80.0f, surface->StripOpacity * 0.4f, 0.4f);
                NextStripTime += (1.0f - speed * (0.6f / kStripMaxSpeed)) * 0.25f + FXfrand(0.0f, 0.08f);
            }
        } else {
            NextStripTime -= TICK_DT;
        }
    } else {
        NextStripTime = 0.0f;
    }
    for (int i = 0; i < NumStrips; i++) {
        tSnowStrip& strip = Strips[(NewestStrip + i) % kMaxStrips];
        strip.Age += TICK_DT;
        if (strip.Age > kStripLife) {
            NumStrips = i;
            break;
        }
        strip.Velocity *= tickKeep(0.98197895f);
        strip.Position += TICK_DT * strip.Velocity;
    }
}

// Descriptive name: e to the power of -x, as the reciprocal of the fourth power of a polynomial for e to the x/4.
static inline float expNeg(float x)
{
    float quarter =
        x * (x * (x * (x * (x * (x * 6.906e-07f + 5.4302e-06f) + 0.000171562f) + 0.0025913713f) + 0.031257585f) +
             0.24999869f) + 1.0f;
    quarter *= quarter;
    quarter *= quarter;
    return 1.0f / quarter;
}

t4Vector cSnowStrips::getPoint(const tSnowStrip* strip, int index, float time, float ago)
{
    float age = strip->Age - ago;
    t4Vector gravity(0.0f, 0.0f, -55.555553f, 0.0f);
    t4Vector drift = strip->Velocities[index] * time;
    t4Vector fall = gravity * time * (time * 0.2f + 0.8f);
    return strip->Position - ago * strip->Velocity + strip->Offsets[index] + drift * (1.0f - expNeg(age * 1.25f)) + fall * age;
}

// Descriptive name: a colour channel of a strip, brightened, as the GS takes it.
static inline int brightChannel(float channel)
{
    return static_cast<int>(bracket(0.0f, channel + 0.5286169f, 1.9941003f) * 128.0f);
}

// Descriptive name: adds a vertex to a strip of thrown snow.
#define ADD_SPRAY_VERTEX(vertices, count, u, v, red, green, blue, alpha, position)                                     \
    vertices[count].U = u;                                                                                             \
    vertices[count].V = v;                                                                                             \
    vertices[count].Q = 1.0f;                                                                                          \
    vertices[count].R = red;                                                                                           \
    vertices[count].G = green;                                                                                         \
    vertices[count].B = blue;                                                                                          \
    vertices[count].A = alpha;                                                                                         \
    vertices[count].Position = position;                                                                               \
    count++

// Draws every strip that is still alive and in view, as four bands reaching back along its flight.
void cSnowStrips::render()
{
    if (NumStrips != 0) {
        cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
        graphics->SetBlendMode(GM_BLEND_ALPHA);
        graphics->SetTexture(cAppMan::TheAppMan->EffectsLoader->Textures[FXTEX_SPRY], 0);
        graphics->SetTextureClamp(GM_CLAMP_REPEAT, 0);
        for (int i = 0; i < NumStrips; i++) {
            tSnowStrip& strip = Strips[(NewestStrip + i) % kMaxStrips];
            if (strip.Age > strip.Life) {
                continue;
            }
            tARGB colour = strip.Colour;
            greyOut(colour, 0.75041556f);
            int red = brightChannel(colour.R);
            int green = brightChannel(colour.G);
            int blue = brightChannel(colour.B);
            float nearV = 0.0f; // the texture row of the band's near edge
            t4Vector previous[tSnowStrip::kMaxPoints]; // where each point of the far edge of the last band was
            t4Vector previousMoved[tSnowStrip::kMaxPoints]; // ONLINE
            const float ago = strip.Age < TICK_DT ? strip.Age : TICK_DT;
            for (int k = 0; k < strip.NumPoints; k++) {
                previous[k] = getPoint(&strip, k, 0.0f);
                previousMoved[k] = previous[k] - getPoint(&strip, k, 0.0f, ago);
            }
            for (int band = 1; band < 5; band++) {
                float time = band * 0.25f; // how far back the band's far edge is
                float farV = 1.0f - time;
                int count = 0;
                tBxVertex vertices[tSnowStrip::kMaxPoints * 2];
                for (int k = 0; k < strip.NumPoints; k++) {
                    int alpha = static_cast<int>((strip.Life - strip.Age) *
                                                 (strip.Alphas[k] * 128.0f / kStripLife));
                    float along = k * 0.25f; // the point's place across the texture
                    t4Vector point = getPoint(&strip, k, time);
                    ADD_SPRAY_VERTEX(vertices, count, along * 3.0f, nearV, red, green, blue, band == 1 ? 0 : alpha,
                                     previous[k]);
                    ADD_SPRAY_VERTEX(vertices, count, along * 3.0f, farV, red, green, blue, alpha, point);
                    vertices[count - 2].Moved = previousMoved[k];
                    vertices[count - 1].Moved = previousMoved[k] = point - getPoint(&strip, k, time, ago);
                    previous[k] = point;
                }
                nearV = farV;
                graphics->DrawMenuStrip(count, vertices, 0);
            }
        }
        graphics->SetBlendMode(GM_BLEND_ALPHA);
    }
}

cSnowBursts::cSnowBursts()
{
    reset();
}

void cSnowBursts::reset()
{
    Strips.reset();
    NumBursts = 0;
    OldestBurst = 0;
    Strength = 0;
    RecentBursts = 0;
}

void cSnowBursts::addTrail(cBoarder* boarder, const t4Vector& position, const t4Vector& velocity,
                                         const t4Vector& normal)
{
    Strips.addTrail(boarder, position, velocity, normal);
    if (boarder->HitType != kHITTYPE_ANIMATED) {
        if (RecentBursts < 0.7f) {
            addParticle(boarder->Handler->TotalLight, position, normal, velocity, 0.1f);
        }
        Strength = minFloat(Strength + 0.5f, 2.0f);
    }
}

// Descriptive name: the value kept inside the range.
static inline int clampInt(int x, int lo, int hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

// Throws up spray around the board, more of it the faster the rider goes.
void cSnowBursts::addLanding(cBoarder* boarder, float speed)
{
    Strips.addLanding(boarder, speed);
    if (boarder->HitType == kHITTYPE_ANIMATED) {
        return;
    }
    const tARGB& light = boarder->Handler->TotalLight;
    int count = static_cast<int>(speed * -0.00090000004f);
    count = clampInt(count, 2, 8);
    float spread = (0.2f - speed * 0.00051428576f) * 1.5f;
    for (int i = 0; i < count; i++) {
        t4Vector position = boarder->Position;
        position += FXfrand(-40.0f, 40.0f) * boarder->SlipDir;
        position += FXfrand(-40.0f, 40.0f) * boarder->DigDir;
        addParticle(light, position, boarder->GroundNormal, boarder->Velocity, 0.1f);
    }
    Strength = minFloat(Strength + spread, 1.5f);
    RecentBursts = 1.0f;
}

// Adds one burst of the light's colour, half greyed, moving over the surface.
// Partial: see doc/problematic_functions.md.
void cSnowBursts::addParticle(const tARGB& colour, const t4Vector& position,
                                         const t4Vector& normal, const t4Vector& velocity, float amount)
{
    if (NumBursts == kMaxBursts) {
        OldestBurst = (OldestBurst + 1) % kMaxBursts;
        NumBursts = kMaxBursts - 1;
    }
    tSnowBurst& burst = Bursts[(OldestBurst + NumBursts) % kMaxBursts];
    NumBursts++;
    int flipX = FXrand() & 1;
    int flipY = FXrand() & 1;
    burst.Age = 0.0f;
    burst.Position = position + (velocity - (velocity * normal) * normal) * FXfrand(0.1f, 0.2f);
    burst.Direction = normal;
    burst.TexCorners[0] = t2Vector(flipX, flipY);
    burst.TexCorners[1] = t2Vector(flipX == 0 ? 1.0f : 0.0f, flipY == 0 ? 1.0f : 0.0f);
    burst.Texture = FXrand() & 3;
    burst.MaxAlpha = amount;
    burst.Colour = colour;
    greyOut(burst.Colour, 0.5f);
    burst.Colour.A = 0.0f;
    clampColour(burst.Colour, 0.0f, 1.0f);
    RecentBursts += 1.0f;
}

void cSnowBursts::update(cBoarder* boarder)
{
    Strips.update(boarder);
    float speed = ~boarder->Velocity;
    if (boarder->HitType != kHITTYPE_ANIMATED && fabsf(boarder->Brake.X) > 0.7f &&
        boarder->MotionState == MS_Ground && speed > kph2cps(10)) {
        Strength = minFloat(Strength + tickStep(0.05f), 1.0f);
    }
    if (Strength > 0.0f) {
        float amount = Strength * 0.1f; // how much is thrown up
        if (RecentBursts < amount + 0.5f) {
            addParticle(boarder->Handler->TotalLight, boarder->SurfacePos, boarder->GroundNormal,
                          boarder->Velocity, amount * 0.5f);
        }
        Strength -= TICK_DT;
    }
    RecentBursts *= tickKeep(0.6666666f);
    for (int i = NumBursts - 1; i >= 0; i--) {
        int index = OldestBurst + i;
        tSnowBurst& burst = Bursts[index % kMaxBursts];
        burst.Age += TICK_DT;
        if (burst.Age > 2.0f) {
            NumBursts -= i + 1;
            OldestBurst = (index + 1) % kMaxBursts;
            break;
        }
    }
}

void cSnowBursts::render()
{
    Strips.render();
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    graphics->SetBlendMode(GM_BLEND_ADD);
    for (int i = 0; i < NumBursts; i++) {
        tSnowBurst& burst = Bursts[(OldestBurst + i) % kMaxBursts];
        graphics->SetTexture(cAppMan::TheAppMan->EffectsLoader->Textures[FXTEX_EX06 + burst.Texture], 0);
        float size;
        if (burst.Age < 0.2f) {
            burst.Colour.A = burst.Age * burst.MaxAlpha / 0.2f;
            size = burst.Age * 120.0f / 0.2f;
        } else {
            float left = (2.0f - burst.Age) * (1.0f / 1.8f); // the share of its life left after fading in
            size = (burst.Age - 0.2f) * 130.0f / 1.8f + 120.0f;
            burst.Colour.A = left * (left * 0.4f + 0.6f) * burst.MaxAlpha;
        }
        t4Vector position = burst.Position + (size * 0.9f) * burst.Direction;
        graphics->DrawSprite(position, t2Vector(size, size), burst.TexCorners[0], burst.TexCorners[1],
                             burst.Colour);
    }
    graphics->SetBlendMode(GM_BLEND_ALPHA);
}

cSnowPuffs::cSnowPuffs()
{
    reset();
}

cSnowPuffs::~cSnowPuffs()
{
}

void cSnowPuffs::reset()
{
    NumPuffs = 0;
    OldestPuff = 0;
}

// Ages the puffs and adds one where the board has moved far enough.
void cSnowPuffs::update(cBoarder* boarder)
{
    for (int i = NumPuffs - 1; i >= 0; i--) {
        int index = OldestPuff + i;
        tSnowPuff& puff = Puffs[index % kMaxPuffs];
        puff.Age += TICK_DT;
        if (puff.Age > 2.0f) {
            NumPuffs -= i + 1;
            OldestPuff = (index + 1) % kMaxPuffs;
            break;
        }
    }
    if (boarder->HitType == kHITTYPE_ANIMATED || boarder->MotionState != MS_Ground) {
        return;
    }
    int surface = boarder->SurfaceType;
    t4Vector position = getRow(boarder->BoardMatrix, 3);
    bool isPowder = surface == eST_Snow_Powder || surface == eST_Snow_DeepPowder;
    if (!isPowder && !(EA::Math::fAbs(boarder->Lean.X) > 0.2f)) {
        return;
    }
    if (~(position - LastPosition) > 70.0f) {
        if (NumPuffs == kMaxPuffs) {
            OldestPuff = (OldestPuff + 1) % kMaxPuffs;
            NumPuffs = kMaxPuffs - 1;
        }
        tSnowPuff& puff = Puffs[(OldestPuff + NumPuffs) % kMaxPuffs];
        NumPuffs++;
        float amount = EA::Math::fAbs(boarder->Lean.X);
        if (isPowder) {
            amount = 1.0f;
        }
        int flipX = FXrand() & 1;
        int flipY = FXrand() & 1;
        puff.Age = 0.0f;
        puff.Position = position;
        puff.Direction = boarder->Up;
        puff.TexCorners[0] = t2Vector(flipX, flipY);
        puff.TexCorners[1] = t2Vector(flipX == 0 ? 1.0f : 0.0f, flipY == 0 ? 1.0f : 0.0f);
        puff.Texture = FXrand() & 3;
        puff.MaxAlpha = amount * 0.2f;
        puff.Colour = boarder->Handler->TotalLight;
        greyOut(puff.Colour, 0.5f);
        puff.Colour.A = 0.0f;
        clampColour(puff.Colour, 0.0f, 1.0f);
        puff.FadeInTime = isPowder ? 0.0f : 0.2f;
        puff.Life = 2.0f;
        puff.MinSize = 80.0f;
        puff.EndSize = 400.0f;
        LastPosition = position;
    }
}

void cSnowPuffs::render()
{
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    graphics->SetBlendMode(GM_BLEND_ADD);
    for (int i = 0; i < NumPuffs; i++) {
        tSnowPuff& puff = Puffs[(OldestPuff + i) % kMaxPuffs];
        if (puff.Age > puff.Life) {
            continue;
        }
        graphics->SetTexture(cAppMan::TheAppMan->EffectsLoader->Textures[FXTEX_EX06 + puff.Texture], 0);
        float size = puff.getSize();
        if (puff.Age < puff.FadeInTime) {
            puff.Colour.A = puff.MaxAlpha * puff.Age / puff.FadeInTime;
        } else {
            puff.Colour.A = (puff.Life - puff.Age) * puff.MaxAlpha /
                                   (puff.Life - puff.FadeInTime);
        }
        t4Vector position = puff.Position + (size * 0.5f) * puff.Direction;
        graphics->DrawSprite(position, t2Vector(size, size), puff.TexCorners[0], puff.TexCorners[1],
                             puff.Colour);
    }
    graphics->SetBlendMode(GM_BLEND_ALPHA);
}

cPowderPuffs::cPowderPuffs()
{
    reset();
}

cPowderPuffs::~cPowderPuffs()
{
}

void cPowderPuffs::reset()
{
    NumPuffs = 0;
    OldestPuff = 0;
}

// Ages the puffs and, on powder, adds some along the board, more the faster the rider goes.
void cPowderPuffs::update(cBoarder* boarder)
{
    for (int i = NumPuffs - 1; i >= 0; i--) {
        int index = OldestPuff + i;
        tPowderPuff& puff = Puffs[index % kMaxPuffs];
        puff.Age += TICK_DT;
        if (puff.Age > 1.0f) {
            NumPuffs -= i + 1;
            OldestPuff = (index + 1) % kMaxPuffs;
            break;
        }
    }
    Colour = boarder->Handler->TotalLight;
    greyOut(Colour, 0.5f);
    Colour.A = 0.0f;
    clampColour(Colour, 0.0f, 0.7f);
    if (boarder->MotionState == MS_Ground) {
        Centre = boarder->SurfacePos;
    } else {
        Centre = boarder->Position;
    }
    Forward = !(boarder->Velocity - (boarder->Velocity * boarder->GroundNormal) * boarder->GroundNormal);
    Side = Forward % boarder->GroundNormal;
    Up = boarder->GroundNormal;
    CentreMoved = TICK_DT * boarder->Velocity;
    if (boarder->HitType == kHITTYPE_ANIMATED || boarder->MotionState != MS_Ground ||
        (boarder->SurfaceType != eST_Snow_Powder && boarder->SurfaceType != eST_Snow_DeepPowder)) {
        return;
    }
    if (!tickFrame60()) { // PORT: so many for each 60th of a second
        return;
    }
    float speed = ~boarder->Velocity;
    int count = static_cast<int>(speed / 1270.69507f + 0.5f);
    if (count <= 0) {
        count = 1;
    }
    for (int i = 0; i < count; i++) {
        if (NumPuffs == kMaxPuffs) {
            OldestPuff = (OldestPuff + 1) % kMaxPuffs;
            NumPuffs = kMaxPuffs - 1;
        }
        tPowderPuff& puff = Puffs[(OldestPuff + NumPuffs++) % kMaxPuffs];
        int flipX = FXrand() & 1;
        int flipY = FXrand() & 1;
        puff.Age = 0.0f;
        puff.Along = FXfrand(-44.168846f, 44.168846f);
        puff.Across = FXfrand(-44.168846f, 44.168846f);
        puff.TexCorners[0] = t2Vector(flipX, flipY);
        puff.TexCorners[1] = t2Vector(flipX == 0 ? 1.0f : 0.0f, flipY == 0 ? 1.0f : 0.0f);
        puff.Texture = FXrand() & 3;
        puff.MaxAlpha = 0.1699688f;
        puff.FadeInTime = 0.0f;
        // The two numbers are 35 km/h.
        puff.Life = FXfrand(0.8f, 1.2f) * 0.44652596f * (speed / 972.222168f > 1.0f ? 1.0f : speed / 972.222168f);
        puff.MinSize = FXfrand(0.8f, 1.2f) * 18.493296f;
        puff.EndSize = FXfrand(0.8f, 1.2f) * 113.950874f;
    }
}

void cPowderPuffs::render()
{
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    graphics->SetBlendMode(GM_BLEND_ADD);
    for (int i = 0; i < NumPuffs; i++) {
        tPowderPuff& puff = Puffs[(OldestPuff + i) % kMaxPuffs];
        if (puff.Age > puff.Life) {
            continue;
        }
        graphics->SetTexture(cAppMan::TheAppMan->EffectsLoader->Textures[FXTEX_EX06 + puff.Texture], 0);
        float size = puff.getSize();
        if (puff.Age < puff.FadeInTime) {
            Colour.A = puff.MaxAlpha * puff.Age / puff.FadeInTime;
        } else {
            Colour.A = (puff.Life - puff.Age) * puff.MaxAlpha /
                            (puff.Life - puff.FadeInTime);
        }
        t4Vector position = Centre + (puff.Along - puff.Age * 200.0f) * Forward +
                            puff.Across * Side + (size * 0.5f) * Up;
        graphics->setMoved(CentreMoved); // ONLINE
        graphics->DrawSprite(position, t2Vector(size, size), puff.TexCorners[0], puff.TexCorners[1],
                             Colour);
    }
    graphics->clearMoved();
    graphics->SetBlendMode(GM_BLEND_ALPHA);
}

cCarveSpray::cCarveSpray()
{
    reset();
}

void cCarveSpray::reset()
{
    Jitter = 0;
    NumPoints = 0;
    NewestPoint = 0;
    IsActive = false;
    NumAdded = 0;
}

// Descriptive name: the vector, pointing the other way when flip is set.
static inline t4Vector flipped(const t4Vector& v, bool flip)
{
    if (flip) {
        return -1.0f * v;
    }
    return v;
}

// Moves the trail's points and adds to it while the rider carves through the snow.
void cCarveSpray::update(cBoarder* boarder)
{
    for (int i = 0; i < NumPoints; i++) {
        tCarvePoint& point = Points[(NewestPoint + i) % kMaxPoints];
        point.Age += TICK_DT;
        if (point.Age > 0.9f) {
            NumPoints = i;
            break;
        }
        for (int j = 0; j < 4; j++) {
            float share = j * 0.25f; // the wave's outer points fall faster
            t4Vector acceleration =
                -3.5f * point.Velocities[j] + t4Vector(0.0f, 0.0f, share * -2800.0f * share, 0.0f);
            point.Positions[j] += point.Velocities[j] * TICK_DT;
            point.Velocities[j] += acceleration * TICK_DT;
        }
    }
    float lean = boarder->Lean.X;
    lean *= 1.0f - EA::Math::fAbs(boarder->Brake.X);
    if (boarder->IsRidingFakie) {
        lean = -lean;
    }
    const tSurfData* surface = &cAppMan::TheAppMan->Game->SnowCache->SurfData[boarder->SurfaceType];
    const t4Vector& axis = boarder->BoardMatrix.getXAxis();
    t4Vector edge = !((axis % boarder->GroundNormal) +
                      (lean > 0.0f ? surface->StripTilt : -surface->StripTilt) * boarder->GroundNormal);
    t4Vector position = boarder->SurfacePos;
    float push = surface->StripPush * ~boarder->Velocity * lean;
    float amount = surface->StripOpacity * (EA::Math::fAbs(lean) - 0.2f) < 0.0f ? 0.0f :
                   surface->StripOpacity * (EA::Math::fAbs(lean) - 0.2f);
    if (IsActive) {
        // The wave ends when the rider changes the edge, or when it has faded out.
        if (Width != 0.0f && (push < 0.0f) != (Width < 0.0f)) {
            IsActive = false;
            placeNewest(position, flipped(axis, boarder->IsRidingFakie), Direction, boarder->Velocity,
                          Jitter * Width + Width, 0.0f);
        } else {
            Width = push * tickPart(1.0f / 30.0f) + Width * tickKeep(29.0f / 30.0f);
            Direction = !(edge * tickPart(1.0f / 6.0f) + tickKeep(5.0f / 6.0f) * Direction);
            if (boarder->MotionState != MS_Ground || boarder->HitType == kHITTYPE_ANIMATED) {
                amount = 0.0f;
            }
            Alpha = amount * tickPart(1.0f / 3.0f) + Alpha * tickKeep(0.6666666f);
            if (Alpha > 0.02f) {
                if (~(position - LastPosition) > 25.0f) {
                    addParticle(boarder->Handler->TotalLight, false);
                    LastPosition = position;
                }
                placeNewest(position, flipped(axis, boarder->IsRidingFakie), Direction, boarder->Velocity,
                    Width, Alpha);
            } else {
                IsActive = false;
                placeNewest(position, flipped(axis, boarder->IsRidingFakie), Direction, boarder->Velocity,
                    Width, 0.0f);
            }
        }
    } else if (boarder->MotionState == MS_Ground && EA::Math::fAbs(lean) > 0.3f && boarder->HitType != kHITTYPE_ANIMATED) {
        // A new wave: it begins with a clear point.
        Direction = edge;
        Width = 0.0f;
        Alpha = amount;
        NumAdded = 0;
        addParticle(boarder->Handler->TotalLight, true);
        placeNewest(position, flipped(axis, boarder->IsRidingFakie), Direction, boarder->Velocity, Width, 0.0f);
        LastPosition = position;
        addParticle(boarder->Handler->TotalLight, false);
        placeNewest(position, flipped(axis, boarder->IsRidingFakie), Direction, boarder->Velocity, Width,
            Alpha);
        IsActive = true;
    }
}

void cCarveSpray::placeNewest(const t4Vector& position, const t4Vector& across, const t4Vector& direction,
                                          const t4Vector& velocity, float width, float alpha)
{
    tCarvePoint& point = Points[NewestPoint];
    float size = width * (Jitter + 1.0f);
    point.Colour.A = alpha * (Jitter * 1.2f + 1.0f);
    point.Age = 0.0f;
    clampColour(point.Colour, 0.0f, 1.0f);
    NewestMoved = TICK_DT * velocity; // ONLINE
    float scale = 100.0f / ~velocity;
    for (int i = 0; i < 4; i++) {
        point.Velocities[i] = i * 0.25f * size * direction;
        point.Positions[i] = position - 50.0f * across + point.Velocities[i] * scale;
    }
    FrontPosition = position + 50.0f * across;
}

// Adds a point of about this colour at the start of the trail.
void cCarveSpray::addParticle(const tARGB& colour, bool isEnd)
{
    Jitter += FXfrand(-0.13333334f, 0.13333334f);
    if (Jitter > 0.3f) {
        Jitter = 0.6f - Jitter;
    }
    if (Jitter < -0.3f) {
        Jitter = -0.6f - Jitter;
    }
    if (NumPoints < kMaxPoints) {
        NumPoints++;
    }
    NewestPoint = (NewestPoint + kMaxPoints - 1) % kMaxPoints;
    tCarvePoint& point = Points[NewestPoint];
    point.Colour = colour;
    greyOut(point.Colour, 0.8f);
    float scroll = NumAdded * 0.25f;
    NumAdded++;
    point.TexU = scroll - (static_cast<int>(scroll * (1.0f / 64.0f)) * 64.0f + 32.0f);
    point.IsEnd = isEnd;
}

// Draws the trail: a fan from the board to the newest point, then three bands along the older ones.
void cCarveSpray::render()
{
    if (NumPoints != 0) {
        cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
        graphics->SetTexture(cAppMan::TheAppMan->EffectsLoader->Textures[FXTEX_SPRY], 0);
        graphics->SetTextureClamp(GM_CLAMP_REPEAT, 0);
        graphics->SetBlendMode(GM_BLEND_ADD);
        const tCarvePoint& newest = Points[NewestPoint];
        float fade = (0.9f - newest.Age) * (1.0f / 0.9f); // the share of its life the newest has left
        // the newest point's colour as the GS takes it
        int red = static_cast<int>(newest.Colour.R * 128.0f);
        int green = static_cast<int>(newest.Colour.G * 128.0f);
        int blue = static_cast<int>(newest.Colour.B * 128.0f);
        int alpha = static_cast<int>(newest.Colour.A * fade * 128.0f);
        int count = 0;
        tBxVertex fan[8];
        for (int i = 0; i < 4; i++) {
            ADD_SPRAY_VERTEX(fan, count, newest.TexU + 1.0f, 0.5f, red, green, blue, 0, FrontPosition);
            ADD_SPRAY_VERTEX(fan, count, newest.TexU, 0.98f - i * 0.32f, red, green, blue, alpha, newest.Positions[i]);
            fan[count - 2].Moved = NewestMoved;
            fan[count - 1].Moved = newest.Age == 0.0f ? NewestMoved : TICK_DT * newest.Velocities[i];
        }
        graphics->DrawMenuStrip(count, fan, 0);
        tBxVertex vertices[kMaxPoints * 2];
        for (int band = 1; band < 4; band++) {
            int count = 0;
            for (int i = 0; i < NumPoints - 1; i++) {
                const tCarvePoint* point = &Points[(NewestPoint + i) % kMaxPoints];
                float left = (0.9f - point->Age) * (1.0f / 0.9f); // the share of its life left
                // its colour as the GS takes it
                int red = static_cast<int>(point->Colour.R * 128.0f);
                int green = static_cast<int>(point->Colour.G * 128.0f);
                int blue = static_cast<int>(point->Colour.B * 128.0f);
                int alpha = static_cast<int>(point->Colour.A * left * 128.0f);
                ADD_SPRAY_VERTEX(vertices, count, point->TexU, 0.98f - (band - 1) * 0.32f, red, green, blue, alpha,
                                 point->Positions[band - 1]);
                ADD_SPRAY_VERTEX(vertices, count, point->TexU, 0.98f - band * 0.32f, red, green, blue, alpha,
                                 point->Positions[band]);
                vertices[count - 2].Moved = point->Age == 0.0f ? NewestMoved : TICK_DT * point->Velocities[band - 1];
                vertices[count - 1].Moved = point->Age == 0.0f ? NewestMoved : TICK_DT * point->Velocities[band];
                if (point->IsEnd) {
                    if (count >= 3) {
                        graphics->DrawMenuStrip(count, vertices, 0);
                    }
                    count = 0;
                }
            }
            if (count >= 3) {
                graphics->DrawMenuStrip(count, vertices, 0);
            }
        }
        graphics->SetBlendMode(GM_BLEND_ALPHA);
    }
}

cBoardEmitters::cBoardEmitters()
{
    reset();
}

void cBoardEmitters::reset()
{
    NumEmitters = 0;
    OldestEmitter = 0;
    IsInAir = false;
    IsSparking = false;
    GlowLight = tARGB(0.0f, 0.0f, 0.0f, 0.0f);
}

// Partial: see doc/problematic_functions.md.
// Steps the emitters, then throws a new one behind the board: powder on snow, a trail in the air, chips on a rail, and
// sparks on the hard surfaces.
void cBoardEmitters::update(cBoarder* boarder)
{
    for (int i = 0; i < NumEmitters; i++) {
        Emitters[(OldestEmitter + i) % kMaxEmitters].Emitter.step(TICK_DT);
    }
    if (!tickFrame60()) { // PORT: one new emitter for each 60th of a second, or the ring would run out of them
        return;
    }

    const t4Matrix& matrix = boarder->BoardMatrix; // the board's frame
    t4Vector forward = matrix.getYAxis();
    t4Vector up = matrix.getZAxis();
    t4Vector side = matrix.getXAxis();
    t4Vector throwing(0.0f, 0.0f, 0.0f, 0.0f); // the emitter's velocity
    eGMBlendMode blend = GM_BLEND_ADD;
    float upSpeed = 400.0f;   // the spread of the velocities along the board's up,
    int texture = 0;
    float forwardSpeed = 50.0f; // along its heading
    float sideSpeed = 400.0f;   // and across it
    float minSize = 2.0f;
    float maxSize = 4.0f;
    float minLife = 0.4f;
    float maxLife = 0.6f;
    float opacity = 0.25f;
    float grey = 0.7f;  // how far the colour goes to grey
    float lighten = 0.2f; // and how much is added to it
    float speed = ~boarder->Velocity;
    float rate = 0.0f; // particles a second

    if (boarder->MotionState == MS_Ground && boarder->HitType != kHITTYPE_ANIMATED) {
        if (boarder->SurfaceType == eST_Rock_Surface || boarder->SurfaceType == eST_Metal_Surface ||
            boarder->SurfaceType == eST_Chute || boarder->SurfaceType == eST_Chute_Plain) {
            // Nothing but the sparks further down.
            throwing = boarder->Velocity;
            texture = FXTEX_SWP2;
            rate = 0.0f;
            IsInAir = false;
        } else {
            // Snow or whatever else the surface is made of, more of it the faster the rider goes and the further they lean.
            throwing = boarder->Velocity;
            rate = speed * 0.006f;
            float lean = boarder->Lean.X; // which way and how far the board is leaning
            if (boarder->IsRidingFakie) {
                lean = -lean;
            }
            IsInAir = false;
            throwing += up * (lean * 1.1f * speed);
            rate *= lean * lean * 149.0f + 1.0f;
            float across = throwing * up; // how much of it goes along the board's up
            if (EA::Math::fAbs(across) < 450.0f) {
                upSpeed = 300.0f;
            } else {
                upSpeed = EA::Math::fAbs(across) - 150.0f;
                if (across < 0.0f) {
                    throwing -= ((across + 450.0f) * 0.5f) * up;
                } else {
                    throwing += ((450.0f - across) * 0.5f) * up;
                }
            }
            float along = throwing * side; // and how much goes across it
            throwing -= (along * 0.5f) * side;
            sideSpeed = along;
            forwardSpeed = 0.0f;
            const tSurfData* surface = &cAppMan::TheAppMan->Game->SnowCache->SurfData[boarder->SurfaceType];
            rate *= surface->SprayRate;
            minSize = surface->SpraySize * 0.8f;
            maxSize = surface->SpraySize * 1.2f;
            minLife = surface->SprayMinLife;
            maxLife = surface->SprayMaxLife;
            texture = surface->SprayTexture;
            opacity = surface->SprayOpacity;
            grey = surface->SprayGrey;
            lighten = surface->SprayLighten;
            blend = static_cast<eGMBlendMode>(surface->SprayBlend);
        }
    } else if (boarder->MotionState == MS_Air) {
        // What still sticks to the board comes off, less and less of it.
        if (!IsInAir) {
            AirRate = 70.0f;
        } else if (AirRate > 10.0f) {
            AirRate *= 0.94666666f;
        }
        IsInAir = true;
        float share = speed / kph2cps(10);
        rate = AirRate * (share > 1.0f ? 1.0f : share);
        throwing = boarder->Velocity;
        texture = FXTEX_SWP2;
    } else if (boarder->MotionState == MS_Railslide) {
        IsInAir = false;
        if (boarder->SurfaceType == eST_Metal_Surface || boarder->SurfaceType == eST_Chute ||
            boarder->SurfaceType == eST_Chute_Plain) {
            rate = 0.0f;
        } else {
            rate = 30.0f;
        }
        texture = FXTEX_SWP2;
        throwing = boarder->Velocity;
    } else {
        IsInAir = false;
    }

    // This frame's share of the particles. The random part makes up for the fraction that is cut off.
    int count = static_cast<int>(rate * (1.0f / 60.0f) + FXfrand(0.0f, 1.0f));
    if (count != 0) {
        if (NumEmitters == kMaxEmitters) {
            OldestEmitter = (OldestEmitter + 1) % kMaxEmitters;
            NumEmitters--;
        }
        int index = (OldestEmitter + NumEmitters++) % kMaxEmitters;
        t4Vector position;
        if (boarder->MotionState != MS_Ground) {
            position = matrix.Rows[3];
        } else {
            position = boarder->SurfacePos;
        }
        tARGB colour = boarder->Handler->TotalLight;
        greyOut(colour, grey);
        colour.R += lighten;
        colour.G += lighten;
        colour.B += lighten;
        clampColour(colour, 0.0f, 1.0f);
        t4Vector start;
        start.x() = colour.R * 128.0f;
        start.y() = colour.G * 128.0f;
        start.z() = colour.B * 128.0f;
        start.w() = opacity * 128.0f;
        t4Vector end(colour.R * 128.0f, colour.G * 128.0f, colour.B * 128.0f, 0.0f);
        Emitters[index].Emitter.init(count, 1, 0.025f, 0.005f, t4Vector(0.0f, 0.0f, -100.0f, 0.0f), 5.0f);
        Emitters[index].Emitter.randomize();
        Emitters[index].Emitter.setSize(minSize, maxSize);
        Emitters[index].Emitter.setLife(minLife, maxLife);
        Emitters[index].Emitter.setPlane(position, up * 15.0f, side * 90.0f);
        Emitters[index].Emitter.setVelocity(throwing, upSpeed * up, forwardSpeed * forward, sideSpeed * side);
        Emitters[index].Emitter.stopMotion();
        Emitters[index].Emitter.setColour(start, end, t4Vector(0.0f, 0.0f, 0.0f, 0.0f),
                                          t4Vector(0.0f, 0.0f, 0.0f, 0.0f), maxLife);
        Emitters[index].Emitter.setTime(0.0f);
        Emitters[index].Texture = cAppMan::TheAppMan->EffectsLoader->Textures[texture];
        Emitters[index].Blend = blend;
    }

    // With the trick boost the rider's hands are to glow brighter and darker, and light up the rider. But the glow moves at a
    // speed of 0 both ways, so it stays at 0.
    if (boarder->HasTrickBoost) {
        if (boarder->Handler->HandGlow.X <= 0.0f) {
            boarder->Handler->HandGlow.RateSlide(1.0f, 0.0f);
        } else if (boarder->Handler->HandGlow.X >= 1.0f) {
            boarder->Handler->HandGlow.RateSlide(0.0f, 0.0f);
        }
        boarder->Handler->HandGlow.update();
        float glow = boarder->Handler->HandGlow.X;
        GlowLight = tARGB(0.0f, glow, glow, glow);
    } else {
        boarder->Handler->HandGlow.clear();
    }

    // Sparks where the board scrapes over something hard, and now and then a shower of them.
    int onRail = boarder->MotionState == MS_Railslide;
    if ((boarder->MotionState == MS_Ground || onRail) &&
        (boarder->SurfaceType == eST_Metal_Surface || boarder->SurfaceType == eST_Chute ||
         boarder->SurfaceType == eST_Chute_Plain || boarder->SurfaceType == eST_Rock_Surface)) {
        t4Vector position = boarder->SurfacePos + 0.02f * boarder->Velocity;
        if (onRail) {
            position += 0.02f * boarder->Velocity;
        }
        if (!IsSparking) {
            LastSparkPosition = position;
        }
        IsSparking = true;
        float sparkRate = 50.0f;
        float sparkLife = 0.25f;
        float widening = 2.0f; // how much the sparks' speed counts
        if (FXfrand(0.0f, 1.0f) < 1.0f / 60.0f) {
            GlowLight = tARGB(0.0f, 0.8f, 0.6f, 0.2f);
            sparkRate = 1050.0f;
            sparkLife = 0.65f;
            widening = 3.0f;
        }
        int count = static_cast<int>(sparkRate * (1.0f / 60.0f) + FXfrand(0.0f, 1.0f));
        if (count != 0) {
            if (NumEmitters == kMaxEmitters) {
                OldestEmitter = (OldestEmitter + 1) % kMaxEmitters;
                NumEmitters--;
            }
            int index = (OldestEmitter + NumEmitters++) % kMaxEmitters;
            float spread = widening * (speed < kph2cps(60) ? speed : kph2cps(60));
            float upSpread = spread * 0.35f < kph2cps(40) ? spread * 0.35f : kph2cps(40);
            Emitters[index].Emitter.init(count, 7, 0.025f, 0.007f, t4Vector(0.0f, 0.0f, -2000.0f, 0.0f), 12.0f);
            Emitters[index].Emitter.randomize();
            Emitters[index].Emitter.setSize(0.75f, 1.25f);
            Emitters[index].Emitter.setLife(0.1f, sparkLife);
            if (boarder->MotionState == MS_Railslide) {
                Emitters[index].Emitter.setLine(position, LastSparkPosition);
            } else {
                Emitters[index].Emitter.setPlane(position, up * 15.0f, side * 90.0f);
            }
            Emitters[index].Emitter.setVelocity((spread * 0.05f) * boarder->Up + (spread * -0.1f) * boarder->Forward,
                                                upSpread * boarder->Side, (spread * 0.2f) * boarder->Forward,
                                                (spread * 0.2f) * boarder->Up);
            Emitters[index].Emitter.stopMotion();
            Emitters[index].Emitter.setColour(t4Vector(200.0f, 90.0f, 0.0f, 80.0f), t4Vector(200.0f, 90.0f, 90.0f, 0.0f),
                              t4Vector(0.0f, 50.0f, 0.0f, 0.0f), t4Vector(0.0f, 0.0f, 50.0f, 0.0f), sparkLife);
            Emitters[index].Emitter.setTime(0.03f);
            Emitters[index].Blend = GM_BLEND_ADD;
            Emitters[index].Texture = cAppMan::TheAppMan->EffectsLoader->Textures[FXTEX_PART];
        }
        LastSparkPosition = position;
    } else {
        IsSparking = false;
    }

    // The light of sparks goes out within a fifth of a second.
    GlowLight += tARGB(0.0f, -1.0f / 12.0f, -1.0f / 12.0f, -1.0f / 12.0f);
    clampColour(GlowLight, 0.0f, 1.0f);
}

void cBoardEmitters::render()
{
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    for (int i = 0; i < NumEmitters; i++) {
        tBoardEmitter& particle = Emitters[(OldestEmitter + i) % kMaxEmitters];
        if (particle.Emitter.NumParticles) {
            graphics->SetTexture(particle.Texture, 0);
            graphics->SetBlendMode(particle.Blend);
            graphics->RenderParticleEmitter(particle.Emitter);
        }
    }
    graphics->SetBlendMode(GM_BLEND_ALPHA);
}

cBoardTrailRing::cBoardTrailRing()
{
    reset();
}

void cBoardTrailRing::reset()
{
    LightSide = 0.0f;
    NumRecords = 0;
    NextRecord = 0;
    TrailFade = 0.0f;
    for (int i = 0; i < kMaxRecords; i++) {
        Records[i].Fade = Records[i].RightLight = Records[i].LeftLight = Records[i].RightAlpha =
            Records[i].LeftAlpha = 0.0f;
    }
    LastPosition = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    HasCurrent = false;
    LastDirection = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    LastWidth = 0.0f;
    IsRecordNew = false;
    CurrentMoved = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    Current.Fade = Current.RightLight = Current.LeftLight = Current.RightAlpha = Current.LeftAlpha = 0.0f;
}

// The three below have descriptive names.
// The sum of a colour's red, green and blue.
static inline float brightness(const tARGB& colour)
{
    return colour.R + colour.G + colour.B;
}
// The colour of one of the rider's three lights,
static inline const tARGB& lightColour(const cBoarderHandler* handler, int light)
{
    return handler->LightColours[light];
}
// and where it comes from.
static inline const t4Vector& lightDirection(const cBoarderHandler* handler, int light)
{
    return handler->LightDirections[light];
}

// How much light the rider gets from a direction: the ambient colour, and each light that shines from that side.
float cBoardTrailRing::getLight(cBoarderHandler* handler, const t4Vector& direction)
{
    float total = brightness(handler->Ambient);
    for (int i = 0; i < 3; i++) {
        float facing = direction * lightDirection(handler, i);
        if (facing > 0.0f) {
            total += facing * brightness(lightColour(handler, i));
        }
    }
    return total;
}



// Descriptive names.
// The part of a vector along a unit vector.
static inline t4Vector along(const t4Vector& v, const t4Vector& n) { return v * n * n; }

// Half of the trail's width, to one side.
static inline t4Vector half(float width, const t4Vector& side) { return width * 0.5f * side; }

static inline float clamp(float x, float low, float high)
{
    if (x < low) {
        x = low;
    } else if (high < x) {
        x = high;
    }
    return x;
}

// A place 10 units over the ground under the rider.
static inline t4Vector above(cBoarder* boarder) { return boarder->SurfacePos + 10.0f * boarder->GroundNormal; }

// t4vect::operator-() const in the PSP build.
static inline t4Vector operator-(const t4Vector& a) { return -1.0f * a; }

// Makes the trail of the board: a new record when the rider has moved or turned far enough.
void cBoardTrailRing::update(cBoarder* boarder)
{
    IsRecordNew = false;
    // What the board leaves a trail in, and how often the trail's picture repeats.
    float textureScale = 0.0f;
    bool isMade;
    switch (boarder->SurfaceType) {
    case eST_Snow_Packed:
    case eST_Snow_Loose:
    case 8:
    case 15:
    case 16:
        textureScale = 0.02855919f;
        isMade = true;
        break;
    case eST_Ice_Surface:
        textureScale = 0.19974777f;
        isMade = true;
        break;
    case eST_Snow_Powder:
    case eST_Snow_DeepPowder:
        textureScale = 0.016661247f;
        isMade = true;
        break;
    case eST_Reset:
    case 6:
    case 7:
    case eST_Rock_Surface:
    case eST_Rock_WipeOut:
    case 11:
    case eST_Wood_Surface:
    case eST_Metal_Surface:
    case eST_Glass_Surface:
    case eST_NoCollision:
    case eST_Chute:
    case eST_Chute_Plain:
    default:
        isMade = false;
        break;
    }
    if (boarder->MotionState != MS_Ground && boarder->MotionState != MS_Wipeout && boarder->MotionState != MS_WipeoutRecover) {
        isMade = false;
    }
    if (boarder->HitType == kHITTYPE_ANIMATED || boarder->HitType == kHITTYPE_NONE) {
        isMade = false;
    }
    if (!isMade) {
        // The trail ends here: its last records fade out towards the end.
        if (TrailFade != 0.0f) {
            float fade = 0.0f;
            int index = NextRecord - 1;
            for (int i = 0; i < NumRecords; i++) {
                if (index < 0) {
                    index += kMaxRecords;
                }
                Records[index].Fade *= fade;
                Records[index].RightAlpha = Records[index].RightLight * Records[index].Fade;
                Records[index].LeftAlpha = Records[index].LeftLight * Records[index].Fade;
                fade += 0.3f;
                if (fade >= 1.0f) {
                    break;
                }
                index--;
            }
        }
        TrailFade = 0.0f;
        HasCurrent = false;
        Records[NextRecord].Fade = Records[NextRecord].RightLight = Records[NextRecord].LeftLight =
            Records[NextRecord].RightAlpha = Records[NextRecord].LeftAlpha = TrailFade;
        return;
    }

    t4Vector tip0; // the corners of the board; of a rider who has fallen, the hands and the board
    t4Vector tip1;
    t4Vector tail0;
    t4Vector tail1;
    if (boarder->MotionState == MS_Ground) {
        tip0 = boarder->BoardCorners.Rows[0];
        tip1 = boarder->BoardCorners.Rows[1];
        tail0 = boarder->BoardCorners.Rows[2];
        tail1 = boarder->BoardCorners.Rows[3];
    } else {
        const t4Matrix* bones = boarder->Model.Parts[kModelPart_Body] ? boarder->Model.Parts[kModelPart_Body]->Matrices : 0;
        tip0 = bones[kRiderJoint_Hand1].getOffset();
        tip1 = bones[kRiderJoint_Hand0].getOffset();
        tail0 = boarder->BoardCorners.Rows[0];
        tail1 = boarder->BoardCorners.Rows[3];
    }

    t4Vector side = !(boarder->Velocity % boarder->GroundNormal);
    // The track is as wide as the longer of the board's two diagonals, seen along the way the rider goes.
    t4Vector across = tip0 - tail1;
    t4Vector other = tip1 - tail0;
    float acrossWidth = across * side;
    float otherWidth = other * side;
    // The edge of the track that faces the light, the one on the far side, is drawn brighter and the other darker, and more so
    // the further the rider leans.
    bool isLitFromLeft = getLight(boarder->Handler, side) < getLight(boarder->Handler, -side);
    float ramp = TrailFade;
    if (ramp == 0.0f) {
        LightSide = isLitFromLeft ? 1.0f : -1.0f;
    } else {
        LightSide = clamp(LightSide + tickStep(isLitFromLeft ? 1.0f / 30.0f : -1.0f / 30.0f), -1.0f, 1.0f);
    }
    float right = LightSide * (2.0f / 3.0f);
    float left = -LightSide * (2.0f / 3.0f);
    float tilt = boarder->Lean.X;
    if (tilt > 0.0f) {
        right *= tilt * 0.5f + 1.0f;
    } else {
        left *= 1.0f - tilt * 0.5f;
    }

    t4Vector move;
    move = boarder->SurfacePos - LastPosition;
    float distance = ~move;
    if (distance != 0.0f) {
        move /= distance;
    }
    float width = EA::Math::fAbs(acrossWidth);
    float otherAbs = EA::Math::fAbs(otherWidth);
    if (width < otherAbs) {
        width = otherAbs;
    }
    if (boarder->Brake.X == 0.0f) {
        width *= 1.0f - EA::Math::fAbs(tilt) * 0.85f;
    }
    float speed = ~boarder->Velocity;
    // A new record when the rider has gone far enough, or the track has changed its width or its direction.
    if (tickFrame60() && (distance > 110.141884f || ramp == 0.0f ||
        (speed > kph2cps(5) && (EA::Math::fAbs(width - LastWidth) > 10.0799465f || move * LastDirection < 0.99604887f)))) {
        t4Vector offset = half(width, side);
        t4Vector centre = above(boarder);
        LastPosition = boarder->SurfacePos;
        LastDirection = move;
        LastWidth = width;
        Records[NextRecord].Right = centre + offset;
        Records[NextRecord].Left = centre - offset;
        Records[NextRecord].Width = width * textureScale;
        Records[NextRecord].SurfaceType = static_cast<eSurfaceType>(boarder->SurfaceType);
        Records[NextRecord].IsEnd = TrailFade == 0.0f;
        NextRecord = (NextRecord + 1) % kMaxRecords;
        TrailFade += 0.3f;
        IsRecordNew = true;
        if (TrailFade > 1.0f) {
            TrailFade = 1.0f;
        }
        float fade = TrailFade;
        Records[NextRecord].LeftAlpha = left * fade;
        Records[NextRecord].RightAlpha = right * fade;
        Records[NextRecord].Fade = fade;
        Records[NextRecord].LeftLight = left;
        Records[NextRecord].RightLight = right;
        if (NumRecords < kMaxRecords) {
            NumRecords++;
        }
        fadeEnd(NumRecords - (kMaxRecords - 10)); // the ten oldest of a full ring
    }

    // The piece between the last record and the board, which moves on every frame.
    across = tip0 - tip1;
    other = tip0 - tail0;
    acrossWidth = side * across;
    otherWidth = side * other;
    if (EA::Math::fAbs(otherWidth) > EA::Math::fAbs(acrossWidth)) {
        across = other;
    }
    float length = ~across;
    t4Vector edge = across / length;
    edge = !(edge - along(edge, boarder->GroundNormal));
    if (edge * side < 0.0f) {
        edge = -edge;
    }
    t4Vector offset = half(length, edge);
    t4Vector centre = above(boarder);
    Current.Width = length * textureScale;
    Current.Right = centre + offset;
    Current.Left = centre - offset;
    Current.RightAlpha = right * TrailFade;
    Current.LeftAlpha = left * TrailFade;
    // When an edge would run back behind the last record, as in a turn on the spot, it stays where it was.
    if (NumRecords >= 2) {
        int index = NextRecord - 1;
        if (index < 0) {
            index += kMaxRecords;
        }
        tBoardTrailRecord& last = Records[index];
        t4Vector step = Current.Right - last.Right;
        if (step * boarder->Velocity < 0.0f) {
            Current.Right = last.Right;
        }
        step = Current.Left - last.Left;
        if (step * boarder->Velocity < 0.0f) {
            Current.Left = last.Left;
        }
    }
    HasCurrent = true;
    CurrentMoved = TICK_DT * boarder->Velocity; // ONLINE
}

void cBoardTrailRing::render()
{
    if (NumRecords >= 2) {
        cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
        int previous = graphics->GetDrawLayer();
        graphics->SetDrawLayer(DRAW_LAYER_TERRAIN);
        graphics->SetTexture(cAppMan::TheAppMan->EffectsLoader->Textures[FXTEX_TRAL], 0);
        graphics->SetTextureClamp(GM_CLAMP_EDGE, 0);
        graphics->SetBlendMode(GM_BLEND_DARKEN);
        renderSide(0);
        graphics->SetBlendMode(GM_BLEND_BRIGHTEN);
        renderSide(1);
        graphics->SetBlendMode(GM_BLEND_ALPHA);
        graphics->SetTextureClamp(GM_CLAMP_REPEAT, 0);
        graphics->SetDrawLayer(previous);
    }
}

// Descriptive name: adds a vertex at one edge of the trail, and keeps where it stands.
#define ADD_TRAIL_VERTEX(vertices, count, position, alpha, u, v, last)                                                 \
    vertices[count].Position = position;                                                                               \
    vertices[count].R = 128;                                                                                           \
    vertices[count].G = 128;                                                                                           \
    vertices[count].A = alpha;                                                                                         \
    vertices[count].B = 128;                                                                                           \
    vertices[count].Q = 1.0f;                                                                                          \
    vertices[count].U = u;                                                                                             \
    vertices[count].V = v;                                                                                             \
    last = &vertices[count];                                                                                           \
    count++

// Draws the edge of the trail in the shade (side 0) or the one in the light (side 1) as strips, newest record first. The
// texture's narrow end is at the fainter edge.
void cBoardTrailRing::renderSide(int side)
{
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    // ONLINE: 10 cm nearer to the eye, wherever that is when it is drawn (RiderSpray::Ribbon::nearer)
    const t4Vector offset(0.0f, 0.0f, 0.0f, 0.0f);
    // The bright side of the trail, or with the sign turned round the dark one: only the parts above 0 are drawn.
    int brightness = side ? 128 : -64;
    int count = 0;
    int odd = 0;
    tBxVertex vertices[(kMaxRecords + 1) * 2];
    int wide = -1; // which edge has the wide end, 0 left and 1 right
    tBxVertex* last[2];
    last[0] = 0;
    last[1] = 0;
    // The piece up to the board.
    if (HasCurrent) {
        int right = static_cast<int>(Current.RightAlpha * brightness);
        int left = static_cast<int>(Current.LeftAlpha * brightness);
        if (right < 0) {
            right = 0;
        }
        if (left < 0) {
            left = 0;
        }
        float rightU;
        float leftU;
        if (left < right) {
            rightU = 0.0f;
            leftU = Current.Width;
            wide = 0;
        } else {
            rightU = Current.Width;
            leftU = 0.0f;
            wide = 1;
        }
        ADD_TRAIL_VERTEX(vertices, count, Current.Right - offset, right, rightU, 0.0f, last[0]);
        ADD_TRAIL_VERTEX(vertices, count, Current.Left - offset, left, leftU, 0.0f, last[1]);
        vertices[count - 2].Moved = vertices[count - 1].Moved = CurrentMoved;
        odd = !odd;
    }
    // Then the records, from the newest back.
    int index = NextRecord - 1;
    for (int i = 0; i < NumRecords - 1; i++) {
        if (index < 0) {
            index += kMaxRecords;
        }
        int right = static_cast<int>(Records[index].RightAlpha * brightness);
        int left = static_cast<int>(Records[index].LeftAlpha * brightness);
        if (right < 0) {
            right = 0;
        }
        if (left < 0) {
            left = 0;
        }
        float rightU;
        float leftU;
        if (left < right) {
            rightU = 0.0f;
            leftU = Records[index].Width;
            if (wide != 0) {
                if (wide != -1) { // the edges change places: fade out here, so that the texture's jump isn't seen
                    left = 0;
                    right = 0;
                    last[0]->A = 0;
                    last[1]->A = 0;
                }
                wide = 0;
            }
        } else {
            rightU = Records[index].Width;
            leftU = 0.0f;
            if (wide != 1) {
                if (wide != -1) { // the edges change places: fade out here, so that the texture's jump isn't seen
                    left = 0;
                    right = 0;
                    last[0]->A = 0;
                    last[1]->A = 0;
                }
                wide = 1;
            }
        }
        ADD_TRAIL_VERTEX(vertices, count, Records[index].Right - offset, right, rightU, odd ? 1.0f : 0.0f, last[0]);
        ADD_TRAIL_VERTEX(vertices, count, Records[index].Left - offset, left, leftU, odd ? 1.0f : 0.0f, last[1]);
        if (i == 0 && IsRecordNew) {
            vertices[count - 2].Moved = vertices[count - 1].Moved = CurrentMoved;
        }
        odd = !odd;
        if (Records[index].IsEnd) {
            if (count >= 3) {
                graphics->DrawMenuStrip(count, vertices, 0);
            }
            count = 0;
        }
        index--;
    }
    if (count >= 3) {
        graphics->DrawMenuStrip(count, vertices, 0);
    }
}
void cBoardSpray::update(cBoarder* boarder)
{
    Puffs.update(boarder);
    Carve.update(boarder);
    Emitters.update(boarder);
    Bursts.update(boarder);
    Powder.update(boarder);
    cGame* game = cAppMan::TheAppMan->Game;
    if (game->NumViews < 2 || game->AI->NumberOfRidersAllocated < 3) {
        Trail.update(boarder);
    }
}

void cBoardSpray::render()
{
    Puffs.render();
    Carve.render();
    Emitters.render();
    Bursts.render();
    Powder.render();
    cGame* game = cAppMan::TheAppMan->Game;
    if (game->NumViews < 2 || game->AI->NumberOfRidersAllocated < 3) {
        Trail.render();
    }
}

void cBoardSpray::reset()
{
    Puffs.reset();
    Carve.reset();
    Emitters.reset();
    Trail.reset();
    Bursts.reset();
    Powder.reset();
}

void cBoardSpray::addTrail(cBoarder* boarder, const t4Vector& position, const t4Vector& velocity, const t4Vector& normal)
{
    Bursts.addTrail(boarder, position, velocity, normal);
}

void cBoardSpray::addLanding(cBoarder* boarder, float speed)
{
    Bursts.addLanding(boarder, speed);
}
// ONLINE: where a view looks, as cGame::updateViews has it: nothing is drawn here, so there is no matrix to take it from.
struct tViewAxes {
    explicit tViewAxes(const tCamShot& shot)
    {
        float sy, cy, sp, cp, sr, cr;
        fSinCos(shot.Yaw, &sy, &cy);
        fSinCos(shot.Pitch, &sp, &cp);
        fSinCos(shot.Roll, &sr, &cr);
        Forward = t4Vector(cp * cy, cp * sy, sp, 0.0f);
        Right = t4Vector(cr * sy + sr * sp * cy, -cr * cy + sr * sp * sy, -sr * cp, 0.0f);
        Eye = t4Vector(shot.Position.Vector.X, shot.Position.Vector.Y, shot.Position.Vector.Z, 1.0f);
    }
    float depth(const t4Vector& at) const
    {
        return (at.Vector.X - Eye.Vector.X) * Forward.Vector.X + (at.Vector.Y - Eye.Vector.Y) * Forward.Vector.Y +
               (at.Vector.Z - Eye.Vector.Z) * Forward.Vector.Z;
    }
    t4Vector Forward, Right, Eye;
};

class cPlayerIndicator {
public:
    cPlayerIndicator();
    // Descriptive name: sets the sizes of the indicator and clears its points.
    void init();
    // Descriptive name: puts the indicator above the rider's head and pulses its middle rows.
    void update(cBoarder* boarder);
    // Descriptive name: draws the indicator above the rider.
    void render(const tViewAxes& view); // ONLINE: one of the views

    /* 0x000 */ t4Vector BottomPoint; // the middles of the picture's four rows, from the bottom up
    /* 0x010 */ t4Vector LowerPoint;
    /* 0x020 */ t4Vector MiddlePoint;
    /* 0x030 */ t4Vector TopPoint;
    /* 0x040 */ t4Vector Unknown040[8]; // init sets them to (0, 0, 0, 1); nothing reads them
    /* 0x0C0 */ tBxVertex Vertices[8];
    /* 0x240 */ float Height;
    /* 0x244 */ float HeadOffset;
    /* 0x248 */ float FadeHeight;
    /* 0x24C */ float ScreenOffset;
    /* 0x250 */ float TextureHeight;
    /* 0x254 */ tBoarderValue Pulse;
};

// Descriptive name: What the display above another rider shows for one player.
struct tVisualAngerEntry {
    tVisualAngerEntry() {}

    /* 0x00 */ float AngerLevel; // from the count below: up to 1 at 60, up to 2 at 81, over 2 above
    /* 0x10 */ t4Vector Position; // above the rider's head
    /* 0x20 */ t2Vector Size;
    /* 0x28 */ t2Vector TexCorner0; // the texture coordinates of the corners
    /* 0x30 */ t2Vector TexCorner1;
    /* 0x38 */ tARGB Colour;
    /* 0x48 */ int IsShown;
    /* 0x4C */ int LastAnger; // the attack last made on the player
    /* 0x50 */ int IsAngerPulsing; // whether the pulse for an attack runs
    /* 0x54 */ float AngerPulse;
    /* 0x58 */ signed char LastAnnoyance; // the count of the last frame
    /* 0x5C */ int IsAnnoyancePulsing; // whether the pulse for a higher count runs
    /* 0x60 */ float AnnoyancePulse;
    /* 0x64 */ int IsSwelling; // whether the value below goes up
    /* 0x68 */ float Swell; // goes between 0 and 1
    /* 0x6C */ bool IsAngry; // whether the rider is angry at this player
    /* 0x70 */ int Anger;
};

// Descriptive name: a colour part of the way between two others.
static inline t4Vector blend(const t4Vector& a, const t4Vector& b, float amount)
{
    return a + amount * (b - a);
}

// The sign over another rider that shows how angry they are (the game allocates it as "VisualAnger").
class cVisualAnger {
public:
    cVisualAnger();
    // Descriptive name: works out what the display above another rider shows, for each player.
    void update(cBoarder* boarder);
    // Descriptive name: draws the display above the rider for one player.
    void render(int i, const tViewAxes& view); // ONLINE: for which player

    // Descriptive name: the colour of a level of anger.
    void getAngerColour(int anger, t4Vector& colour) const
    {
        switch (anger) {
        case kAnger_High:
            colour = FuriousColour;
            break;
        case kAnger_Medium:
            colour = AnnoyedColour;
            break;
        case kAnger_Low:
        default:
            colour = CalmColour;
            break;
        }
    }
    /* 0x000 */ t4Vector CalmColour; // four colours, alpha first
    /* 0x010 */ t4Vector AnnoyedColour;
    /* 0x020 */ t4Vector AngryColour;
    /* 0x030 */ t4Vector FuriousColour;
    /* 0x040 */ int NumPlayers;
    /* 0x050 */ tVisualAngerEntry Entries[cGame::kMostViews]; // ONLINE: 2 in the game
};

cPlayerIndicator::cPlayerIndicator()
{
    init();
}

void cPlayerIndicator::init()
{
    for (int i = 0; i < 8; i++) {
        Unknown040[i] = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
        Vertices[i].Q = 1.0f;
    }
    Height = 20000.0f;
    HeadOffset = -130.90843f;
    FadeHeight = 132.54291f;
    ScreenOffset = 50.5f;
    TextureHeight = 300.13037f;
    Pulse.clear();
}

// Puts the indicator above the rider's head and pulses its two middle rows.
void cPlayerIndicator::update(cBoarder* boarder)
{
    t4Matrix* bones = boarder->Model.Parts[kModelPart_Body] ? boarder->Model.Parts[kModelPart_Body]->Matrices : 0;
    LowerPoint = bones[kRiderJoint_Head].getOffset() + t4Vector(0.0f, 0.0f, -HeadOffset, 0.0f);
    BottomPoint = LowerPoint + t4Vector(0.0f, 0.0f, -FadeHeight, 0.0f);
    MiddlePoint = LowerPoint + t4Vector(0.0f, 0.0f, Height * 0.5f, 0.0f);
    TopPoint = LowerPoint + t4Vector(0.0f, 0.0f, Height, 0.0f);

    // The four rows of the texture.
    float top = 0.0f;
    float bottom = (Height + FadeHeight) / TextureHeight;
    float lower = bottom - FadeHeight / TextureHeight;
    float upper = lower - Height * 0.5f / TextureHeight;
    Vertices[0].U = 0.0f;
    Vertices[0].V = bottom;
    Vertices[1].U = 1.0f;
    Vertices[1].V = bottom;
    Vertices[2].U = 0.0f;
    Vertices[2].V = lower;
    Vertices[3].U = 1.0f;
    Vertices[3].V = lower;
    Vertices[4].U = 0.0f;
    Vertices[4].V = upper;
    Vertices[5].U = 1.0f;
    Vertices[5].V = upper;
    Vertices[6].U = 0.0f;
    Vertices[6].V = top;
    Vertices[7].U = 1.0f;
    Vertices[7].V = top;
    // Red for the first player, orange for the second.
    if (cRace::Now->Game.Views[0].Rider == boarder->AIIndex) {
        for (int i = 0; i < 8; i++) {
            Vertices[i].R = 128;
            Vertices[i].G = 0;
            Vertices[i].B = 0;
        }
    } else {
        for (int i = 0; i < 8; i++) {
            Vertices[i].R = 128;
            Vertices[i].G = 110;
            Vertices[i].B = 0;
        }
    }

    // The two middle rows pulse, the two ends stay clear.
    if (Pulse.X <= 20.0f) {
        Pulse.RateSlide(40.0f, 45.192516f);
    } else if (Pulse.X >= 40.0f) {
        Pulse.RateSlide(20.0f, 45.192516f);
    }
    Pulse.update();
    for (int i = 2; i < 6; i++) {
        Vertices[i].A = static_cast<int>(Pulse.X);
    }
    Vertices[0].A = 0;
    Vertices[1].A = 0;
    Vertices[6].A = 0;
    Vertices[7].A = 0;
}

// Draws the indicator: a strip through the four points, as wide on the screen at any distance within a range.
void cPlayerIndicator::render(const tViewAxes& view)
{
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    graphics->SetTexture(cAppMan::TheAppMan->EffectsLoader->Textures[FXTEX_BEAM], 0);
    graphics->SetBlendMode(GM_BLEND_ALPHA);
    graphics->SetTextureClamp(GM_CLAMP_REPEAT, 0); // ONLINE
    float seen = view.depth(MiddlePoint); // ONLINE
    float size;
    if (seen <= 0.0f) {
        size = 76.48759f;
    } else if (seen >= 31128.541f) {
        size = 139.85631f;
    } else {
        size = seen / 31128.541f * 63.36872f + 76.48759f;
    }
    t4Vector side = size * view.Right;
    side.Vector.W = 0.0f;
    t4Vector up = ScreenOffset * view.Forward; // away from the eye
    up.Vector.W = 0.0f;
    Vertices[0].Position = BottomPoint - side + up;
    Vertices[1].Position = BottomPoint + side + up;
    Vertices[2].Position = LowerPoint - side + up;
    Vertices[3].Position = LowerPoint + side + up;
    Vertices[4].Position = MiddlePoint - side + up;
    Vertices[5].Position = MiddlePoint + side + up;
    Vertices[6].Position = TopPoint - side + up;
    Vertices[7].Position = TopPoint + side + up;
    graphics->DrawMenuStrip(8, Vertices, 0);
    graphics->SetBlendMode(GM_BLEND_ALPHA);
}

cVisualAnger::cVisualAnger()
{
    CalmColour = t4Vector(0.33327362f, 1.0f, 1.0f, 1.0f);
    AnnoyedColour = t4Vector(0.33327362f, 1.99f, 1.99f, 0.0f);
    AngryColour = t4Vector(0.33327362f, 1.99f, 1.0f, 0.0f);
    FuriousColour = t4Vector(0.33327362f, 1.99f, 0.0f, 0.0f);
    NumPlayers = 1;
    for (int i = 0; i < cGame::kMostViews; i++) {
        Entries[i].AngerLevel = 0;
        Entries[i].IsShown = 0;
        Entries[i].Colour = tARGB(1.0f, 1.0f, 1.0f, 1.0f);
        Entries[i].TexCorner0.Vector.X = 0.0f;
        Entries[i].TexCorner0.Vector.Y = 1.0f;
        Entries[i].TexCorner1.Vector.X = 1.0f;
        Entries[i].TexCorner1.Vector.Y = 0.0f;
        Entries[i].LastAnnoyance = 0;
        Entries[i].IsAnnoyancePulsing = 0;
        Entries[i].AnnoyancePulse = 0;
        Entries[i].LastAnger = 3; // none of the three levels
        Entries[i].IsAngerPulsing = 0;
        Entries[i].AngerPulse = 0;
        Entries[i].IsSwelling = 1;
        Entries[i].Swell = 0;
    }
}

// Works out what the display above another rider shows: how much the rider has against each player.
void cVisualAnger::update(cBoarder* boarder)
{
    // ONLINE: for up to four players, and only of riders whose anger this machine knows.
    for (tVisualAngerEntry& entry : Entries) {
        entry.IsShown = 0;
    }
    // Only computer riders in a race have it.
    cAI* ai = cAppMan::TheAppMan->Game->AI;
    if (gGameData.getRoster()->getMode() != kGameModePracticeRace || ai->CurrentAIState != AIS_Race || boarder->Driver == kDriver_Player || boarder->Elsewhere) {
        return;
    }
    int players[cGame::kMostViews];
    NumPlayers = cAppMan::TheAppMan->Game->NumPlayers;
    for (int i = 0; i < NumPlayers; i++) {
        players[i] = cAppMan::TheAppMan->Game->Views[i].Rider;
    }
    for (int i = 0; i < NumPlayers; i++) {
        Entries[i].IsShown = 1;
        float amount = boarder->Slots[players[i]].Anger;
        // The two steps, at 60 and 80.98926, are the colours' too: see render.
        Entries[i].AngerLevel = amount < 60.0f ? amount / 60.0f
            : amount < 80.98926f                 ? (amount - 60.0f) / 20.989258f + 1.0f
                                                 : (amount - 80.98926f) / 40.0f + 2.0f;

        // One pulse runs at a time, for about a second; an attack's goes before a higher count's.
        if (Entries[i].IsAngerPulsing) {
            if (Entries[i].AngerPulse >= 1.0f) {
                Entries[i].AngerPulse = 0.0f;
                Entries[i].IsAngerPulsing = 0;
            }
            Entries[i].AngerPulse += 0.016386366f;
            if (Entries[i].AngerPulse > 1.0f) {
                Entries[i].AngerPulse = 1.0f;
            }
        } else if (Entries[i].IsAnnoyancePulsing) {
            if (Entries[i].AnnoyancePulse >= 1.0f) {
                Entries[i].AnnoyancePulse = 0.0f;
                Entries[i].IsAnnoyancePulsing = 0;
            }
            Entries[i].AnnoyancePulse += 0.016652344f;
            if (Entries[i].AnnoyancePulse > 1.0f) {
                Entries[i].AnnoyancePulse = 1.0f;
            }
        }

        // The sign of an angry rider swells and shrinks all the time.
        if (Entries[i].IsSwelling) {
            Entries[i].Swell += 0.066181876f;
            if (Entries[i].Swell >= 1.0f) {
                Entries[i].IsSwelling = 0;
                Entries[i].Swell = 1.0f - (Entries[i].Swell - 1.0f);
            }
        } else {
            Entries[i].Swell -= 0.066181876f;
            if (Entries[i].Swell <= 0.0f) {
                Entries[i].IsSwelling = 1;
                Entries[i].Swell = -Entries[i].Swell;
            }
        }

        // Is the rider angry at this player, and has the player annoyed them once more?
        Entries[i].IsAngry = false;
        if (boarder->PissedOff && boarder->PissedAIIndex == players[i]) {
            int anger = boarder->PissedOffType;
            Entries[i].IsAngry = true;
            Entries[i].Anger = anger;
            if (anger != Entries[i].LastAnger) { // it starts the pulse, and ends the other one
                Entries[i].LastAnger = anger;
                Entries[i].IsAngerPulsing = 1;
                Entries[i].AngerPulse = 0.0f;
                if (Entries[i].IsAnnoyancePulsing) {
                    Entries[i].IsAnnoyancePulsing = 0;
                    Entries[i].AnnoyancePulse = 0.0f;
                }
            }
        }
        if (!Entries[i].IsAngerPulsing && Entries[i].LastAnnoyance < boarder->Slots[players[i]].Annoyance) {
            Entries[i].AnnoyancePulse = 0.0f;
            Entries[i].IsAnnoyancePulsing = 1;
        }
        Entries[i].LastAnnoyance = boarder->Slots[players[i]].Annoyance;
        t4Matrix* bones = boarder->Model.Parts[kModelPart_Body] ? boarder->Model.Parts[kModelPart_Body]->Matrices : 0;
        Entries[i].Position = bones[kRiderJoint_Head].getOffset() + boarder->RiderMatrix.getZAxis() * 95.90865f;
    }
}

// Draws the display above the rider for the player whose view this is.
void cVisualAnger::render(int i, const tViewAxes& view)
{
    if (!Entries[i].IsShown || (!Entries[i].IsAngry && !Entries[i].IsAnnoyancePulsing)) {
        return;
    }
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    float depth = view.depth(Entries[i].Position); // ONLINE
    if (depth <= 0.0f || depth >= 3700.0784f) {
        return;
    }

    t2Vector scale(1.0f, 1.0f);
    t4Vector colour(1.0f, 1.0f, 1.0f, 1.0f);
    if (Entries[i].IsAnnoyancePulsing) {
        // The sign flashes up quickly in the colour of the count and fades slowly, over the sign of an angry rider if there
        // is one.
        float amount = Entries[i].AnnoyancePulse;
        float fade = amount < 0.1f ? amount / 0.1f : 1.0f - (amount - 0.1f) / 0.9f;
        if (!Entries[i].IsAngry) {
            float level = Entries[i].AngerLevel;
            if (level < 1.0f) {
                colour = CalmColour + level * (AnnoyedColour - CalmColour);
            } else if (level < 2.0f) {
                colour = AnnoyedColour + (level - 1.0f) * (AngryColour - AnnoyedColour);
            } else {
                colour = AngryColour + (level - 2.0f) * (FuriousColour - AngryColour);
            }
            colour.Vector.X = fade * 0.77786f;
        } else {
            t4Vector from;
            getAngerColour(Entries[i].Anger, from);
            t4Vector to;
            float level = Entries[i].AngerLevel;
            if (level < 1.0f) {
                to = CalmColour + level * (AnnoyedColour - CalmColour);
            } else if (level < 2.0f) {
                to = AnnoyedColour + (level - 1.0f) * (AngryColour - AnnoyedColour);
            } else {
                to = AngryColour + (level - 2.0f) * (FuriousColour - AngryColour);
            }
            colour = blend(from, to, fade);
            scale.Vector.Y = scale.Vector.X = fade * (1.3f - 1.0f) + 1.0f;
            colour.Vector.X += fade * (0.77786f - colour.Vector.X);
        }
    } else if (Entries[i].IsAngerPulsing) {
        // After an attack the sign grows tall, then wide, then takes its own shape again, a third of the time for each.
        getAngerColour(Entries[i].Anger, colour);
        float progress;
        float time = Entries[i].AngerPulse;
        if (time < 1.0f / 3.0f) {
            progress = time * 3.0f;
            scale.Vector.X = progress * (0.2f - 0.2f) + 0.2f;
            scale.Vector.Y = progress * (1.401849f - 0.3f) + 0.3f;
        } else if (time < 2.0f / 3.0f) {
            progress = (time - 1.0f / 3.0f) * 3.0f;
            scale.Vector.X = progress * (1.5982834f - 0.2f) + 0.2f;
            scale.Vector.Y = progress * (0.4342727f - 1.401849f) + 1.401849f;
        } else {
            progress = (time - 2.0f / 3.0f) * 3.0f;
            scale.Vector.X = progress * (1.0f - 1.5982834f) + 1.5982834f;
            scale.Vector.Y = progress * (1.0f - 0.4342727f) + 0.4342727f;
        }
        Entries[i].Swell = 0.0f;
    } else {
        getAngerColour(Entries[i].Anger, colour);
        scale.Vector.Y = scale.Vector.X = Entries[i].Swell * (1.3408505f - 1.0f) + 1.0f;
        colour.Vector.X += Entries[i].Swell * (0.77786f - colour.Vector.X);
    }
    Entries[i].Colour.A = colour.Vector.X;
    Entries[i].Colour.R = colour.Vector.Y;
    Entries[i].Colour.G = colour.Vector.Z;
    Entries[i].Colour.B = colour.Vector.W;

    graphics->SetBlendMode(GM_BLEND_ALPHA);
    graphics->SetTexture(cAppMan::TheAppMan->EffectsLoader->Textures[FXTEX_EXLM], 0);
    // As large in the world at any distance from 500 to 3000; nearer and further away, as large on the screen.
    if (depth <= 500.0f) {
        Entries[i].Size.Vector.Y = Entries[i].Size.Vector.X = depth / 500.0f * 33.20431f;
    } else if (depth >= 3000.0f) {
        Entries[i].Size.Vector.Y = Entries[i].Size.Vector.X = depth / 3000.0f * 33.20431f;
    } else {
        Entries[i].Size.Vector.Y = Entries[i].Size.Vector.X = 33.20431f;
    }
    Entries[i].Size[0] *= scale[0];
    Entries[i].Size[1] *= scale[1];
    // It fades out with the distance.
    if (depth > 2777.4009f) {
        Entries[i].Colour.A *= 1.0f - (depth - 2777.4009f) / (3700.0784f - 2777.4009f);
    }
    graphics->DrawSprite(Entries[i].Position, Entries[i].Size, Entries[i].TexCorner0, Entries[i].TexCorner1,
                         Entries[i].Colour);
}

cBoarderRender::cBoarderRender()
{
    BoardStreamer.Colour = tARGB(0.0f, tRGB(0.8f, 0.8f, 0.9f)); // VisualAngerColour
    Spray = new cBoardSpray;
    Indicator = new cPlayerIndicator;
    VisualAnger = new cVisualAnger;
    HandGlow.clear();
    HasHandParticles = 0;
}

cBoarderRender::~cBoarderRender()
{
    delete Spray;
    delete Indicator;
    delete VisualAnger;
    HasHandParticles = 0;
    HandParticles[0] = -1;
    HandParticles[1] = -1;
}

// Updates the rider's lighting and effects, and runs the two particle systems at the hands.
void cBoarderRender::update()
{
    updateLights();
    t4Matrix* bones = Model.Parts[kModelPart_Body] ? Model.Parts[kModelPart_Body]->Matrices : 0;
    // With the trick boost the hands leave stars behind.
    if (HasTrickBoost) {
        if (!HasHandParticles) {
            tParticleSettings settings;
            HasHandParticles = 1;
            settings.LastPosition = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
            settings.Velocity = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
            settings.Damp = 0.9903558f;
            settings.Count = 0.4455377f;
            settings.CountR = 0.0f;
            settings.CountRest = 0.0f;
            settings.StartColour = t4Vector(1.0f, 1.3134012f, 1.2891573f, 1.0417476f);
            settings.StartColourR = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
            settings.EndColour = t4Vector(0.0f, 0.0f, 0.0f, 1.2399222f);
            settings.EndColourR = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
            settings.Force = t4Vector(0.0f, 0.0f, -52.315754f, 60.0f) / 60.0f;
            settings.Life = 60;
            settings.LifeR = 0;
            settings.StartSize = 22.386444f;
            settings.StartSizeR = 0.0f;
            settings.EndSize = 2.5005205f;
            settings.EndSizeR = 0.0f;
            settings.TextureId = cAppMan::TheAppMan->EffectsLoader->Textures[FXTEX_STR3];

            t3Vector wrist0;
            t3Vector hand0;
            t3Vector direction0;
            hand0 = asVector3(bones[kRiderJoint_Hand1].getOffset());
            wrist0 = asVector3(bones[kRiderJoint_Wrist1].getOffset());
            direction0 = !(hand0 - wrist0);
            settings.Position = t4Vector(hand0 + 3.0679526f * direction0, 1.0f);
            HandParticles[0] = cAppMan::TheAppMan->Game->ParticleMan->addSlot(&settings);

            t3Vector wrist1;
            t3Vector hand1;
            t3Vector direction1;
            hand1 = asVector3(bones[kRiderJoint_Hand0].getOffset());
            wrist1 = asVector3(bones[kRiderJoint_Wrist0].getOffset());
            direction1 = !(hand1 - wrist1);
            settings.Position = t4Vector(hand1 + 3.0679526f * direction1, 1.0f);
            HandParticles[1] = cAppMan::TheAppMan->Game->ParticleMan->addSlot(&settings);
        }
    } else if (HasHandParticles) {
        HasHandParticles = 0;
        cAppMan::TheAppMan->Game->ParticleMan->removeSlot(HandParticles[0]);
        HandParticles[0] = -1;
        cAppMan::TheAppMan->Game->ParticleMan->removeSlot(HandParticles[1]);
        HandParticles[1] = -1;
    }
    if (!cAppMan::TheAppMan->Game->isPaused()) {
        Spray->update(this);
        updateStreamers();
        if (HasHandParticles) {
            for (int i = 0; i < 2; i++) {
                // PORT: a hand left without an emitter (the manager was full) has no settings (cParticleMan::addSlot).
                tParticleSettings* hand = cAppMan::TheAppMan->Game->ParticleMan->getSettings(HandParticles[i]);
                if (hand) {
                    hand->Alpha = HandGlow.X;
                }
            }
            t4Vector back0;
            t4Vector front0;
            t4Vector heading0;
            front0 = bones[kRiderJoint_Hand1].getOffset();
            back0 = bones[kRiderJoint_Wrist1].getOffset();
            heading0 = !(front0 - back0);
            cAppMan::TheAppMan->Game->ParticleMan->updateSlot(
                HandParticles[0], front0 + 3.0679526f * heading0, Velocity * (1.0f / 60.0f));

            t4Vector back1;
            t4Vector front1;
            t4Vector heading1;
            front1 = bones[kRiderJoint_Hand0].getOffset();
            back1 = bones[kRiderJoint_Wrist0].getOffset();
            heading1 = !(front1 - back1);
            cAppMan::TheAppMan->Game->ParticleMan->updateSlot(
                HandParticles[1], front1 + 3.0679526f * heading1, Velocity * (1.0f / 60.0f));
        }
    }
    if (cAppMan::TheAppMan->Game->isOfPlayer(AIIndex)) {
        Indicator->update(this);
    }
    if (getDriver() != kDriver_Player) {
        VisualAnger->update(this);
    }
}

// Takes the light at the rider from the world: an ambient colour, three lights, and their sum in TotalLight.
void cBoarderRender::updateLights()
{
    {
        t4vect line[2];
        line[0] = line[1] = RiderMatrix.Rows[3];
        getLightsAt(&gCourseData, line, &Ambient, LightColours, LightDirections);
    }
    cCourseConf* course = cAppMan::TheAppMan->Game->CourseConf;
    t3Vector colour(Ambient.R, Ambient.G, Ambient.B);
    t3Vector target(course->RiderTint.R, course->RiderTint.G, course->RiderTint.B);
    float amount = course->RiderTintAmount;
    t3Vector mixed = colour + amount * (target - colour);
    float brightness = course->RiderBrightness;
    mixed.Vector.X *= brightness;
    mixed.Vector.Y *= brightness;
    mixed.Vector.Z *= brightness;
    Ambient.R = mixed.Vector.X;
    Ambient.G = mixed.Vector.Y;
    Ambient.B = mixed.Vector.Z;
    for (int i = 0; i < 3; i++) {
        LightColours[i].R *= brightness;
        LightColours[i].G *= brightness;
        LightColours[i].B *= brightness;
    }
    Ambient += Spray->Emitters.GlowLight;
    TotalLight = Ambient;
    tARGB lights = LightColours[0];
    lights += LightColours[1];
    lights += LightColours[2];
    TotalLight += lights;
}

void cBoarderRender::updateStreamers()
{
    if (!tickFrame60()) { // PORT: a point of the streamers for each 60th of a second
        return;
    }
    if (cAppMan::TheAppMan->Game->AI->Tick % 3 == 0) {
        if (BoostWarp > 0.0f || SpeedBoostSec > 0.0f) {
            if (SpeedBoostSec > 0.0f) {
                HandStreamer.Colour = tARGB(0.0f, OverlayRed);
            } else if (BoostWarp > kBoostLevelHigh) {
                HandStreamer.Colour = tARGB(0.0f, OverlayRed);
            } else if (BoostWarp > kBoostLevelMedium) {
                HandStreamer.Colour = tARGB(0.0f, OverlayOrange);
            } else {
                HandStreamer.Colour = tARGB(0.0f, OverlayYellow);
            }
            getHandPoints(HandStreamer.next());
            HandStreamer.add();
        } else {
            HandStreamer.remove();
        }
    }
    if (ControlState == CS_Spin || ElsewhereSpins) {
        getBoardPoints(BoardStreamer.next());
        BoardStreamer.add();
    } else {
        BoardStreamer.remove();
    }
}
// Draws the rider and what goes with them: the trails, the displays above and the shadow.
void cBoarderHandler::renderEffects()
{
    if (!Model.Loaded || Opacity == 0.0f) {
        return;
    }
    if (HandStreamer.isDrawable()) {
        tBoarderRenderMatrix newest;
        getHandPoints(&newest);
        HandStreamer.draw(&newest, TICK_DT * Velocity);
    }
    if (BoardStreamer.isDrawable() && !Entry->WalksWithoutBoard) {
        tBoarderRenderMatrix newest;
        getBoardPoints(&newest);
        BoardStreamer.draw(&newest, TICK_DT * Velocity);
    }
    Spray->render();
    // ONLINE: the particle manager's node draws these.
    if (HasHandParticles) {
        cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
        graphics->SetBlendMode(GM_BLEND_ALPHA);
        for (int i = 0; i < 2; i++) {
            cAppMan::TheAppMan->Game->ParticleMan->renderSlot(HandParticles[i], TICK_DT * Velocity);
        }
    }
    // ONLINE: what each player here sees by themselves, once for each.
    cGame* game = cAppMan::TheAppMan->Game;
    for (int i = 0; i < game->NumPlayers; i++) {
        tViewAxes view(*game->getViewCamera(i)->getShot());
        cAppMan::TheAppMan->GraphicsMan->setViewer(game->Views[i].Rider);
        if (game->Views[i].Rider != AIIndex && game->isOfPlayer(AIIndex)) {
            Indicator->render(view);
        }
        if (getDriver() != kDriver_Player) {
            VisualAnger->render(i, view);
        }
    }
    cAppMan::TheAppMan->GraphicsMan->setViewer(-1);
}

// The points are 15 units past the hands, on the line from the wrist, and at the elbows.
void cBoarderRender::getHandPoints(tBoarderRenderMatrix* out)
{
    t4Matrix* bones = Model.Parts[kModelPart_Body] ? Model.Parts[kModelPart_Body]->Matrices : 0;
    {
        t4Vector end = bones[kRiderJoint_Hand0].getOffset();
        t4Vector start = bones[kRiderJoint_Wrist0].getOffset();
        t4Vector direction = !(end - start);
        out->Row0 = t4Vector(asVector3(end + 15.000990f * direction), 1.0f);
        out->Row1 = bones[kRiderJoint_Elbow0].getOffset();
    }
    {
        t4Vector end = bones[kRiderJoint_Hand1].getOffset();
        t4Vector start = bones[kRiderJoint_Wrist1].getOffset();
        t4Vector direction = !(end - start);
        out->Row2 = t4Vector(asVector3(end + 15.000990f * direction), 1.0f);
        out->Row3 = bones[kRiderJoint_Elbow1].getOffset();
    }
}

void cBoarderRender::getBoardPoints(tBoarderRenderMatrix* out)
{
    out->Row0.t4vect::operator=(BoardCorners.Rows[0]);
    out->Row1.t4vect::operator=(BoardCorners.Rows[1]);
    out->Row2.t4vect::operator=(BoardCorners.Rows[2]);
    out->Row3.t4vect::operator=(BoardCorners.Rows[3]);
}

void cBoarderHandler::addTrail(const t4Vector& position, const t4Vector& velocity, const t4Vector& normal)
{
    Spray->addTrail(this, position, velocity, normal);
}

void cBoarderHandler::addLanding(float speed)
{
    Spray->addLanding(this, speed);
}

void resetHandlerEffects(cBoarderHandler* rider)
{
    rider->Spray->reset();
    rider->HandStreamer.clear();
    rider->BoardStreamer.clear();
}

} // namespace ssx::online::tricky::ride
