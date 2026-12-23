// Copied from SSX 3 (the decomp's src/visualfx/trickboostfx.cpp).
#include "common.h"
#include "visualfx/fxworld.h"
#include "visualfx/trickboostfx.h"
#include "ai/riderhandler.h"
#include "animation/animmodel.h"
#include "outside.h"
#include "render/powerupfxtoggles.h"

namespace ssx::online::ssx3::game {

cTrickBoostFX::cTrickBoostFX()
{
    reset();
}

cTrickBoostFX::~cTrickBoostFX()
{
}

void cTrickBoostFX::reset()
{
    mNumActiveBlurBuffers = 0;
    mCurrentBlurBuffer = 0;
}

// While a trick boost runs, lights the board in blue and, in the air, records the board's outline in a ring
// of three buffers for render to draw as blur trails.
void cTrickBoostFX::update()
{
    float boostSec = TrickBoostSec;
    if (cPowerUpFXToggles::m_TestTrickBoost) {
        boostSec = 10.0f;
    }
    if (boostSec > 0.0f) {
        RiderHandler->BoardIsAdditive(true);
        tRGB colour(2.0f, 2.0f, 2.0f);
        RiderHandler->AddDirectional(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), colour);
    }
    if (boostSec > 0.0f && getMotionState() == MS_Air) {
        if (tickFrame60() || !mNumActiveBlurBuffers) {
            mCurrentBlurBuffer = (mCurrentBlurBuffer + 2) % 3;
            int count = mNumActiveBlurBuffers + 1;
            mNumActiveBlurBuffers = count < 4 ? count : 3;
        }
        // Each row goes through its own reference to the board bone matrix, as in cDynamicSprayFX: retail
        // recomputes the matrix address per row with the buffer as the first addu operand.
        const t4Matrix& boardOffset = AnimModel->SkelMatrices[BoardChildSkelIndex];
        t4Vector position = boardOffset.getOffset();
        const t4Matrix& boardX = AnimModel->SkelMatrices[BoardChildSkelIndex];
        t4Vector forward = boardX.getXAxis();
        const t4Matrix& boardZ = AnimModel->SkelMatrices[BoardChildSkelIndex];
        t4Vector side = boardZ.getZAxis();
        mConnectVertLeft = position - side * 12.0f;
        mConnectVertRight = position + side * 12.0f;
        mPositionBuffer[mCurrentBlurBuffer][0] = position + forward * 70.0f - side * 18.0f;
        mPositionBuffer[mCurrentBlurBuffer][1] = position + forward * 70.0f + side * 18.0f;
        mPositionBuffer[mCurrentBlurBuffer][2] = position - forward * 70.0f + side * 18.0f;
        mPositionBuffer[mCurrentBlurBuffer][3] = position - forward * 70.0f - side * 18.0f;
    } else {
        mNumActiveBlurBuffers = 0;
    }
}

// Writes one blur-trail vertex: an 8-bit colour from colour (alpha out of 128), UVs and a position.
static inline void addVertex(tBxVertex* vertex, const tARGB& colour, float u, float v, const t4Vector& position)
{
    vertex->r = static_cast<int>(colour.R * 255.0f);
    vertex->g = static_cast<int>(colour.G * 255.0f);
    vertex->b = static_cast<int>(colour.B * 255.0f);
    vertex->a = static_cast<int>(colour.A * 128.0f);
    vertex->one = 1.0f;
    vertex->p = position;
    vertex->u = u;
    vertex->v = v;
}

// Draws the blur trails as four triangle strips through the recorded board outlines (newest first).
void cTrickBoostFX::render()
{
    if (mNumActiveBlurBuffers < 2) {
        return;
    }
    tBxVertex vertices[4][7];
    int counts[4];
    for (int i = 3; i >= 0; i--) {
        counts[i] = 0;
    }
    tARGB colour(1.0f, 1.0f, 1.0f, 1.0f);
    addVertex(&vertices[1][counts[1]++], colour, 0.5f, 0.0f, mConnectVertRight);
    addVertex(&vertices[3][counts[3]++], colour, 0.5f, 0.0f, mConnectVertLeft);
    for (int i = 0; i < mNumActiveBlurBuffers; i++) {
        int slot = (mCurrentBlurBuffer + i) % 3;
        colour.set(0.5f, 0.5f, 0.5f, 0.5f);
        float v = 1.0f - static_cast<float>(i) / static_cast<float>(mNumActiveBlurBuffers - 1);
        addVertex(&vertices[0][counts[0]++], colour, 0.0f, v, mPositionBuffer[slot][0]);
        addVertex(&vertices[0][counts[0]++], colour, 1.0f, v, mPositionBuffer[slot][1]);
        addVertex(&vertices[1][counts[1]++], colour, 1.0f, v, mPositionBuffer[slot][1]);
        addVertex(&vertices[1][counts[1]++], colour, 0.0f, v, mPositionBuffer[slot][2]);
        addVertex(&vertices[2][counts[2]++], colour, 0.0f, v, mPositionBuffer[slot][2]);
        addVertex(&vertices[2][counts[2]++], colour, 1.0f, v, mPositionBuffer[slot][3]);
        addVertex(&vertices[3][counts[3]++], colour, 1.0f, v, mPositionBuffer[slot][3]);
        addVertex(&vertices[3][counts[3]++], colour, 0.0f, v, mPositionBuffer[slot][0]);
    }
    // ONLINE: the strips go to the online engine, which draws them as light on top (visualfx/fxworld.h).
    for (int i = 0; i < 4; i++) {
        drawStrip(62, counts[i], vertices[i], Velocity * TICK_DT, t4Vector(0.0f, 0.0f, 0.0f, 0.0f), false, true,
                  SSXApp->Effects[getAIIndex()]);
    }
}

} // namespace ssx::online::ssx3::game
