// Copied from SSX 3 (the decomp's src/visualfx/boardwakefx.cpp).
#include "common.h"
#include "visualfx/fxworld.h"
#include "visualfx/boardwakefx.h"
#include "visualfx/renderstateman.h"
#include "outside.h"
#include "render/rendertoggles.h"
#include "eamath.h"
#include "path/pathsys.h"
#include "ai/riderstates.h"
#include "animation/animmodel.h"
#include "util/surfprop.h"

namespace ssx::online::ssx3::game {

cBoardWakeFX::cBoardWakeFX()
{
    mWakeLines = new tWakeLine[32];
    mWakeVerts[0] = new tBoardWakeVertex[5 * 32];
    for (int i = 1; i < 5; i++) {
        mWakeVerts[i] = mWakeVerts[0] + i * 32;
    }
    mWakeLineSegs = -1;
    reset();
}

cBoardWakeFX::~cBoardWakeFX()
{
    delete[] mWakeLines;
    delete[] mWakeVerts[0];
}

// A rider with a view gets a longer, finer wake. The strips are rebuilt when the segment count changes.
void cBoardWakeFX::reset()
{
    int oldSegs = mWakeLineSegs;
    if (ViewIndex >= 0) {
        mWakeLineSegs = 5;
        mWakeMaxNumLines = 32;
        mWakeLife = 1.25f;
    } else {
        mWakeLineSegs = 4;
        mWakeMaxNumLines = 22;
        mWakeLife = 0.8f;
    }
    mGroundColour = tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    mWakeRandomnessSeed = 0.0f;
    mNumWakeLines = 0;
    mCurrentWakeLine = 0;
    mWasSpraying = false;
    mWakeLength = 0;
    mWakeParams.Clear();
    if (oldSegs != mWakeLineSegs) {
        for (int j = 0; j < 5; j++) {
            float u = 0.99f - static_cast<float>(j) * (0.98f / static_cast<float>(mWakeLineSegs - 1));
            for (int i = 0; i < 32; i++) {
                mWakeVerts[j][i].u = 0.0f;
                mWakeVerts[j][i].v = u;
                mWakeVerts[j][i].one = 1.0f;
                mWakeVerts[j][i].pad = 0.0f;
            }
            mPreCalculatedGravityMultiplier[j] =
                static_cast<float>(j) / static_cast<float>(mWakeLineSegs - 1) * -25.000002f;
        }
    }
}

// The speed clamp evaluates its arguments again, as macros do: retail computes the velocity's length twice (the
// PSP build calls kph2cps and the length twice each, so it used macros too). No PSP counterpart by name. The limit
// must stay a kph2cps call: as a plain constant g++ folds the comparison and computes the length once.
#define WAKE_MIN(a, b) ((a) < (b) ? (a) : (b))
#define WAKE_MAX(a, b) ((a) >= (b) ? (a) : (b))

static inline const t4Matrix& boneMatrix(cAnimModel* model, int bone)
{
    return model->SkelMatrices[bone];
}

// Ages the wake lines and moves their strips, then works out this frame's spray from the board (its tilt, lean,
// speed and how hard it digs in) and starts, continues or ends the wake. Speeds are in units per second
// (60 km/h is 1666.67).
void cBoardWakeFX::update()
{
    const tSurfData* surface = SSXApp->getGame()->getSurfPropCache()->getSurfData(SurfaceType);
    int i;
    for (i = 0; i < mNumWakeLines; i++) {
        int index = (mCurrentWakeLine + i) % mWakeMaxNumLines;
        tWakeLine* line = &mWakeLines[index];
        line->mAge += TICK_DT;
        if (mWakeLife < line->mAge) {
            mNumWakeLines = i;
            break;
        }
        float grow =
            ((1.0f - (ps2_min(line->mAge * 20.0f, 1.0f))) * line->mExtraInitalVelocityFactor + 1.0f) * TICK_DT;
        float fade = ps2_max((1.0f - line->mAge * (1.0f / 0.3f)), 0.0f);
        t4Vector drift = line->mAngleCorrection * fade * TICK_DT;
        mWakeVerts[0][index].p += drift;
        for (int j = 1; j < mWakeLineSegs; j++) {
            mWakeVerts[j][index].p += line->mVel[j] * grow + drift;
            line->mVel[j].z += tickStep(mPreCalculatedGravityMultiplier[j]);
        }
    }
    float lean = -Lean.Value;
    float brake = 1.0f - EA::Math::fAbs(Brake.Value);
    cWakeParams target;
    target.mUp = GroundNormal;
    float leanAmount = EA::Math::fAbs(lean) * brake;
    {
        const t4Matrix& board = AnimModel->SkelMatricesScaled[BoardChildSkelIndex];
        target.mForward = board.getXAxis();
    }
    if (IsRidingFakie) {
        target.mForward = target.mForward * -1.0f;
    }
    t4Vector side = target.mForward % target.mUp;
    target.mSide = lean < 0.0f ? side * -1.0f : side;
    float speed = WAKE_MAX(WAKE_MIN(kph2cps(60.0f), ~Velocity), 0.0f);
    target.mAlpha = surface->WakeAlpha;
    float fakieSign = 1.0f;
    if (IsRidingFakie) {
        fakieSign = -1.0f;
    }
    float back = EA::Math::fAbs(TiltBwd.Value) * 118.0f + -40.0f;
    t4Vector pos = boneMatrix(AnimModel, BoardChildSkelIndex).getOffset() +
                   boneMatrix(AnimModel, BoardChildSkelIndex).getXAxis() * back * fakieSign +
                   boneMatrix(AnimModel, BoardChildSkelIndex).getZAxis() * 15.0f * (lean < 0.0f ? -1.0f : 1.0f) *
                       fakieSign;
    t4Vector direction = !Velocity;
    float turn = EA::Math::fAbs(DigDir * direction) * 0.8f + leanAmount * 0.5f;
    turn = EA::Math::fMin(turn, 1.0f);
    float turnSpray = bracket(0.0f, turn + turn, 0.25f);
    float hardTurnSpray = 0.0f;
    if (kph2cps(20.0f) < speed) {
        hardTurnSpray = bracket(0.0f, (turn - 0.25f) * 2.7f, 0.35f);
    }
    float extraVelocity = 0.0f;
    if (surface->HasVeryTightTurnWake && kph2cps(40.0f) < speed) {
        extraVelocity = bracket(0.0f, (turn - 0.54f) * 35.0f, 4.5f);
    }
    target.mSpeed = speed * (turnSpray + hardTurnSpray) * surface->WakeSpeed;
    int spraying = 1;
    if (getMotionState() != MS_Ground || EA::Math::fAbs(BoardPressBal.Value) > 0.15f ||
        kph2cps(15.0f) > target.mSpeed || leanAmount < 0.15f || target.mAlpha < 0.05f) {
        target.mSpeed = 0.0f;
        spraying = 0;
    }
    if (mWasSpraying) {
        if (mLeanPositive ? lean < 0.0f : lean > 0.0f) {
            target.mSpeed = 0.0f;
            mWakeParams.mSpeed = 0.0f;
        }
        if (getMotionState() == MS_Ground) {
            // Retail's blend weight is 0x3E4CCCCC, one ulp below 0.2f.
            const float keep = tickKeep(0.8f);
            const float part = tickPart(0.19999999f);
            mWakeParams.mUp = mWakeParams.mUp * keep + target.mUp * part;
            mWakeParams.mSide = mWakeParams.mSide * keep + target.mSide * part;
            mWakeParams.mForward = mWakeParams.mForward * keep + target.mForward * part;
            mWakeParams.mAlpha = mWakeParams.mAlpha * tickKeep(0.7f) + target.mAlpha * tickPart(0.3f);
            mWakeParams.mSpeed = mWakeParams.mSpeed * keep + target.mSpeed * part;
            if (mWakeParams.mAlpha > 0.05f && mWakeParams.mSpeed > kph2cps(2.0f)) {
                if (~(pos - mLastWakePos) > 50.0f) {
                    createSeg(surface, pos);
                    mLastWakePos = pos;
                }
                fillCurrentSeg(pos, target.mForward, extraVelocity);
            } else {
                mWakeParams.mAlpha = 0.0f;
                mWasSpraying = false;
                fillCurrentSeg(pos, target.mForward, mWakeParams.mAlpha);
            }
        } else {
            mWakeParams.mAlpha = 0.0f;
            mWasSpraying = false;
            fillCurrentSeg(pos, target.mForward, mWakeParams.mAlpha);
        }
    } else if (spraying) {
        mWakeParams.mSpeed = 0.0f;
        extraVelocity = mWakeParams.mSpeed;
        mWakeParams.mForward = target.mForward;
        mWakeParams.mSide = target.mSide;
        mWakeParams.mUp = target.mUp;
        mLastWakePos = pos;
        mWakeLength = 0;
        mLeanPositive = extraVelocity < lean;
        mWakeParams.mAlpha = extraVelocity;
        createSeg(surface, pos);
        fillCurrentSeg(pos, target.mForward, extraVelocity);
        mWakeParams.mAlpha = target.mAlpha;
        createSeg(surface, pos);
        fillCurrentSeg(pos, target.mForward, extraVelocity);
        mWasSpraying = true;
    }
}

void cBoardWakeFX::render()
{
    if (!mNumWakeLines) {
        return;
    }
    float taperStart = 1.25f;
    int drawLines = mNumWakeLines;
    int numLines = drawLines;
    int over = drawLines + 2;
    over -= mWakeMaxNumLines;
    // The PS2 never draws more than two fewer lines than the strips hold.
    if (over > 0) {
        drawLines -= over;
    }
    int newest = (mCurrentWakeLine + numLines - 1) % mWakeMaxNumLines;
    float fade = (mWakeLife - mWakeLines[newest].mAge) / mWakeLife;
    float taper = 1.0f;
    if (fade <= 0.8f) {
        taper = fade * taperStart;
    }
    float taperStep = (taper - taperStart) / static_cast<float>(numLines);
    if (drawLines >= 2) {
        drawBoardWake(*this, drawLines, taperStart, taperStep, SSXApp->Effects[getAIIndex()]);
    }
}

// Fills the current wake line: its spray velocities along the strips and the strip vertices' position and alpha.
void cBoardWakeFX::fillCurrentSeg(const t4Vector& pos, const t4Vector& unused, float extraVelocityFactor)
{
    float noise = perlinNoise(mWakeRandomnessSeed, 3);
    tWakeLine& line = mWakeLines[mCurrentWakeLine];
    float speed = mWakeParams.mSpeed * (noise * 0.25f + 1.0f);
    line.mAge = 0.0f;
    line.mVel[0] = t4Vector::Zero;
    const t4Vector& forward = -mWakeParams.mForward * ~Velocity;
    const t4Vector& back = -Velocity;
    line.mAngleCorrection = (forward - back) * 0.85f;
    for (int i = 0; i < mWakeLineSegs; i++) {
        float t = static_cast<float>(i) / static_cast<float>(mWakeLineSegs - 1);
        float side = t * t;
        if (i == mWakeLineSegs - 1) {
            t *= 0.9f;
        }
        line.mVel[i] = speed * (mWakeParams.mSide * side * 0.75f + mWakeParams.mUp * t);
    }
    mWakeVerts[0][mCurrentWakeLine].p = pos - GroundNormal * 5.0f;
    mWakeVerts[0][mCurrentWakeLine].a = static_cast<int>(mWakeParams.mAlpha * 128.0f);
    for (int j = 1; j < mWakeLineSegs; j++) {
        mWakeVerts[j][mCurrentWakeLine].p = mWakeVerts[0][mCurrentWakeLine].p;
        mWakeVerts[j][mCurrentWakeLine].a = mWakeVerts[0][mCurrentWakeLine].a;
    }
    line.mExtraInitalVelocityFactor = extraVelocityFactor;
}

// Starts a new wake line: it takes the ground colour of the rider's render state and the next stretch of the
// strip texture.
void cBoardWakeFX::createSeg(const tSurfData* surface, const t4Vector& pos)
{
    mWakeRandomnessSeed += 1.0f / 30.0f;
    if (mWakeRandomnessSeed >= 4.0f) {
        mWakeRandomnessSeed -= 4.0f;
    }
    if (mNumWakeLines < mWakeMaxNumLines) {
        mNumWakeLines++;
    }
    mCurrentWakeLine = (mCurrentWakeLine + mWakeMaxNumLines - 1) % mWakeMaxNumLines;

    tARGB colour = thrownColour(cRenderStateMan::m_state[getAIIndex()].m_colour, SurfaceType); // ONLINE
    colour.A *= 2.0f;
    colour.R *= 2.0f;
    colour.G *= 2.0f;
    colour.B *= 2.0f;
    // Each channel clamped to 0..1 (the PSP calls tARGB::bracket(0, 1)).
    float lo = 0.0f;
    float hi = 1.0f;
    colour.R = colour.R >= lo ? EA::Math::fMin(colour.R, hi) : lo;
    colour.G = colour.G >= lo ? EA::Math::fMin(colour.G, hi) : lo;
    colour.B = colour.B >= lo ? EA::Math::fMin(colour.B, hi) : lo;
    colour.A = colour.A >= lo ? EA::Math::fMin(colour.A, hi) : lo;
    mGroundColour = colour;

    mWakeVerts[0][mCurrentWakeLine].u = static_cast<float>(mWakeLength) * 0.5f;
    mWakeVerts[0][mCurrentWakeLine].u -=
        static_cast<int>(mWakeVerts[0][mCurrentWakeLine].u * (1.0f / 64.0f)) * 64.0f + 32.0f;
    mWakeVerts[0][mCurrentWakeLine].r = static_cast<int>(mGroundColour.R * 128.0f);
    mWakeVerts[0][mCurrentWakeLine].g = static_cast<int>(mGroundColour.G * 128.0f);
    mWakeVerts[0][mCurrentWakeLine].b = static_cast<int>(mGroundColour.B * 128.0f);
    for (int j = 1; j < 5; j++) {
        mWakeVerts[j][mCurrentWakeLine].u = mWakeVerts[0][mCurrentWakeLine].u;
        mWakeVerts[j][mCurrentWakeLine].r = mWakeVerts[0][mCurrentWakeLine].r;
        mWakeVerts[j][mCurrentWakeLine].g = mWakeVerts[0][mCurrentWakeLine].g;
        mWakeVerts[j][mCurrentWakeLine].b = mWakeVerts[0][mCurrentWakeLine].b;
    }
    mWakeLength++;
}

void cBoardWakeFX::cWakeParams::Clear()
{
    mAlpha = 0.0f;
    mSpeed = 0.0f;
    mUp = t4Vector::Zero;
    mForward = t4Vector::Zero;
    mSide = t4Vector::Zero;
}

} // namespace ssx::online::ssx3::game
