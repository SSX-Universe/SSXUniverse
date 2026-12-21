// Copied from SSX 3 (the decomp's src/visualfx/boardsparkfx.cpp).
#include "common.h"
#include "visualfx/fxworld.h"
#include "visualfx/boardsparkfx.h"
#include "outside.h"
#include "render/particle.h"
#include "object/particlenode.h"
#include "util/surfprop.h"
#include "visualfx/renderstateman.h"
#include "animation/animmodel.h"
#include "confman/cmrender.h"

namespace ssx::online::ssx3::game {

cBoardSparkFX::cBoardSparkFX() : mSetupEmitters(1)
{
    mEmitter = new cDynamicColourEmitter;
    mEmitterData = new tParticleData;
    mSparkEmitter = new tParticleEmitter;
    mSparkEmitter->randomize();
    mSparkEmitter->init(30, 8, 0.4f, 0.012f, t4Vector(0.0f, 0.0f, -3000.0f, 0.0f), 1.5f);
    mSparkEmitter->setSize(7.5f, 0.0f, 7.5f);
    mSparkEmitter->setLife(0.1f, 0.194f);
    mSparkEmitter->stopMotion();
    mSparkEmitter->setTime(0.0f);
    mEmitterData->NumParticles = 1;
    mEmitterData->NumBlur = 0;
    mEmitterData->Duration = -1.0f;
    mEmitterData->Damp = 1.0f;
    mEmitterData->Size = 6.0f;
    mEmitterData->Life = 4.0f;
    mEmitterData->SizeR = 6.0f;
    mEmitterData->LifeR = 0.0f;
    mEmitterData->BlurStep = 0.0f;
    mEmitterData->OffX = 0.0f;
    mEmitterData->OffY = 0.0f;
    mEmitterData->OffZ = 0.0f;
    mEmitterData->R0X = 0.0f;
    mEmitterData->R0Y = 0.0f;
    mEmitterData->R0Z = 0.0f;
    mEmitterData->R1X = 0.0f;
    mEmitterData->R1Y = 0.0f;
    mEmitterData->R1Z = 0.0f;
    mEmitterData->VelX = 0.0f;
    mEmitterData->VelY = 0.0f;
    mEmitterData->VelZ = 600.0f;
    mEmitterData->R0VX = 200.0f;
    mEmitterData->R0VY = 0.0f;
    mEmitterData->R0VZ = 0.0f;
    mEmitterData->R1VX = 0.0f;
    mEmitterData->R1VY = 200.0f;
    mEmitterData->R1VZ = 0.0f;
    mEmitterData->R2VX = 0.0f;
    mEmitterData->R2VY = 0.0f;
    mEmitterData->R2VZ = 100.0f;
    mEmitterData->ForceX = 0.0f;
    mEmitterData->ForceY = 0.0f;
    mEmitterData->ForceZ = -800.0f;
    mEmitterData->StartColA = 1.0f;
    mEmitterData->StartColR = 1.0f;
    mEmitterData->StartColG = 1.0f;
    mEmitterData->StartColB = 1.0f;
    mEmitterData->EndColA = 0.0f;
    mEmitterData->EndColR = 0.2156f;
    mEmitterData->EndColG = 0.18f;
    mEmitterData->EndColB = 0.137f;
    mEmitterData->R0A = 0.0f;
    mEmitterData->R0R = 0.0f;
    mEmitterData->R0G = 0.0f;
    mEmitterData->R0B = 0.0f;
    mEmitterData->R1A = 0.0f;
    mEmitterData->R1R = 0.0f;
    mEmitterData->R1G = 0.0f;
    mEmitterData->R1B = 0.0f;
    mEmitterData->BlendMode = 1;
    mEmitterData->SizeFinal = 6.0f;
    mEmitterData->TextureId = 5;
    mEmitterData->NumFlipTextures = 8;
    mEmitterData->FlipTextureRate = 27.0f;
    mEmitterData->TextureId = 14;
    mEmitter->setupEmitter(mEmitterData, mEmitter->m_emitter.SeedX0);
    mSetupEmitters = 0;
    reset();
}

cBoardSparkFX::~cBoardSparkFX()
{
    delete mEmitter;
    delete mEmitterData;
    delete mSparkEmitter;
}

void cBoardSparkFX::reset()
{
    mFlashBasePosition = t4Vector::Origin;
    mRenderSparks = 0;
    mRenderSparkFlash = 0;
    mRenderChunks = 0;
    // ONLINE: how they are drawn is drawSparks' and drawFlashes'.
}

void cBoardSparkFX::update()
{
    const tSurfData* surface = SSXApp->getGame()->getSurfPropCache()->getSurfData(SurfaceType);
    mSparkEmitter->stepContinous(1.0f / SSXApp->getTimerHz());
    if (mSetupEmitters) {
        mEmitter->setupEmitter(mEmitterData, mEmitter->m_emitter.SeedX0);
        mSetupEmitters = 1;
    }
    mRenderSparks = 0;
    mRenderSparkFlash = 0;
    mRenderChunks = 0;

    bool moving = true;
    float speed = ~Velocity;
    if (!(277.77777f < speed)) {
        moving = false;
    }
    bool grinding = getMotionState() == MS_Railslide;
    if (moving) {
        if (surface->GrindingSparks) {
            mRenderSparks = 1;
            if (grinding) {
                mRenderSparkFlash = 1;
            }
        }
        if ((grinding && surface->GrindingParticles) || SurfaceType == 9) {
            mRenderChunks = 1;
        }
    }

    t4Vector position = SurfacePos + Velocity * 0.01f;
    mFlashBasePosition = position;
    if (mRenderChunks) {
        t4Vector colour;
        float intensity = 0.6f;
        if (SurfaceType == 9) {
            colour = t4Vector(0.2156f, 0.18f, 0.137f, 1.0f);
            intensity = 0.1f;
        } else {
            tARGB ground = cRenderStateMan::m_state[getAIIndex()].m_colour;
            colour = t4Vector(ground.R, ground.G, ground.B, ground.A);
            colour *= 2.0f;
            colour.w = 1.0f;
        }
        t4Vector along = Transform.getXAxis() * speed * 0.25f;
        t4Vector velocity = Velocity * 1.2f + along - along * FXRand(2.0f);
        float chance = speed / 1666.6667f * 0.1f < intensity ? speed / 1666.6667f * 0.1f : intensity;
        bool enabled = FXRand(1.0f) < chance;
        mEmitter->update(&position, &velocity, &colour, enabled, TICK_DT);
    } else {
        mEmitter->update(&position, 0, 0, false, TICK_DT);
    }

    if (mRenderSparks) {
        // Each axis takes the board matrix afresh (retail forms the address twice) and is held by reference.
        const t4Matrix& sideMat = AnimModel->SkelMatricesScaled[BoardChildSkelIndex];
        const t4Vector& axis0 = sideMat.getZAxis();
        const t4Matrix& frontMat = AnimModel->SkelMatricesScaled[BoardChildSkelIndex];
        const t4Vector& axis1 = frontMat.getXAxis();
        bool lit = false;
        if (UberStateSec > 0.0f) { // ONLINE: without the game's test toggles
            lit = true;
        }
        if (lit) {
            mSparkEmitter->setColour(t4Vector(255.0f, 0.0f, 255.0f, 153.0f), t4Vector(255.0f, 0.0f, 255.0f, 102.0f),
                                     t4Vector(0.0f, 0.0f, 0.0f, 0.0f), t4Vector(0.0f, 0.0f, 0.0f, 0.0f), 0.194f);
        } else {
            mSparkEmitter->setColour(t4Vector(77.0f, 77.0f, 255.0f, 153.0f), t4Vector(255.0f, 51.0f, 51.0f, 102.0f),
                                     t4Vector(0.0f, 0.0f, 0.0f, 0.0f), t4Vector(0.0f, 0.0f, 0.0f, 0.0f), 0.194f);
        }
        mSparkEmitter->setVelocity(t4Vector(0.0f, 0.0f, 400.0f, 0.0f), t4Vector(600.0f, 0.0f, 0.0f, 0.0f),
                                   t4Vector(0.0f, 600.0f, 0.0f, 0.0f), t4Vector(0.0f, 0.0f, 600.0f, 0.0f));
        if (grinding) {
            mSparkEmitter->setPlane(position, axis0 * 10.0f, axis1 * 10.0f);
        } else {
            mSparkEmitter->setPlane(position, axis0 * 15.0f, axis1 * 90.0f);
        }
    }

    if (mRenderSparkFlash && 0.7f < FXRand(1.0f)) {
        for (int i = 0; i < 3; i++) {
            mFlashSizes[i] = FXRand(20.0f, 30.0f);
            mFlashPositions[i] =
                mFlashBasePosition + t4Vector(FXRand(-4.0f, 4.0f), FXRand(-4.0f, 4.0f), FXRand(-4.0f, 4.0f), 0.0f);
        }
    } else {
        mRenderSparkFlash = 0;
    }
}

void cBoardSparkFX::render()
{
    tRiderEffects& to = SSXApp->Effects[getAIIndex()];
    if (mEmitter->getEnabledCount() > 0) {
        drawParticles(*mEmitter, to);
    }
    if (mRenderSparks) {
        drawSparks(*mSparkEmitter, to);
    }
    if (mRenderSparkFlash) {
        for (int i = 0; i < 3; i++) {
            drawFlash(mFlashPositions[i], mFlashSizes[i], to);
        }
    }
}

} // namespace ssx::online::ssx3::game
