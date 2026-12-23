// Copied from SSX 3 (the decomp's src/visualfx/attachedemitterfx.cpp).
#include "visualfx/attachedemitterfx.h"
#include "visualfx/boardwakefx.h"
#include "visualfx/fxworld.h"
#include "ai/rider.h"
#include "animation/animmodel.h"

namespace ssx::online::ssx3::game {

tAttachedEmitterType* gpAttachedEmitterTypes = 0;
int gNumAttachedEmitters = 0;
// This unit's .sdata string literals (global char arrays in retail; decompiled code refers to some by their D_
// names, so they stay defined).
char D_004A3BB8[] = "head";

// ONLINE: what they give off, for the online engine to draw (cDynamicEmitter::render with the rider's draw layer).
void cAttachedEmitterFX::render()
{
    tRiderEffects& to = mFERider ? mFERider->Effects : SSXApp->Effects[mRider->getAIIndex()];
    for (int i = 0; i < 10; i++) {
        if (mEmitters[i] && mEmitters[i]->m_enabled && mEmitters[i]->getEnabledCount()) {
            drawParticles(*mEmitters[i], to);
        }
    }
}

cAttachedDynamicEmitter::cAttachedDynamicEmitter()
{
    Unknown200 = 0;
    Unknown204 = 0;
    Unknown208 = 0;
}

cAttachedDynamicEmitter::~cAttachedDynamicEmitter() {}

void initAttachedEmitterTypes()
{
    gpAttachedEmitterTypes = new tAttachedEmitterType[20]; // ONLINE: constructed, as its particle data has members
    fillEmitterTypes0To9();
    fillEmitterTypes10To19();
}

void purgeAttachedEmitterTypes()
{
    func_002F8FF8();
    func_002FA5F8();
    delete[] gpAttachedEmitterTypes;
    gpAttachedEmitterTypes = 0;
}

cAttachedEmitterFX::cAttachedEmitterFX(cRider* rider)
{
    mAnimModel = 0;
    mFERider = 0;
    mRider = rider;
    init();
}

cAttachedEmitterFX::cAttachedEmitterFX(cFERider* rider)
{
    mAnimModel = 0;
    mRider = 0;
    mFERider = rider;
    init();
    func_002F1A00();
}

void cAttachedEmitterFX::init()
{
    if (gNumAttachedEmitters == 0)
        initAttachedEmitterTypes();
    gNumAttachedEmitters++;
    for (int i = 9; i >= 0; i--)
        mEmitters[i] = 0;
}

cAttachedEmitterFX::~cAttachedEmitterFX()
{
    if (--gNumAttachedEmitters == 0)
        purgeAttachedEmitterTypes();
    for (int i = 0; i < 10; i++) {
        delete mEmitters[i];
        mEmitters[i] = 0;
    }
}

void cAttachedEmitterFX::setAnimModel(cAnimModel* model)
{
    mAnimModel = model;
    mBonesFound = 0;
}

void cAttachedEmitterFX::func_002F1A00()
{
    UnknownA0 = 0;
}

// Updates the emitters of a cAttachedEmitterFX (fx): each moves to its bone (plus its type's offset, turned by the
// bone) and emits when it isn't stopped, the rider's speed is in its type's range (km/h) and its chance and noise
// pulse allow. Bones 23 and 24 sit 75 to either side; bone 25 is spread at random and sets UnknownA0.
void updateAttachedEmitters(void* data)
{
    cAttachedEmitterFX* fx = static_cast<cAttachedEmitterFX*>(data);
    if (!fx->mBonesFound) {
        fx->findBones();
    }
    t4Vector velocity = t4Vector::Zero;
    fx->UnknownA0 = 0;
    t4Vector normal;
    normal.x = 0.0f;
    normal.y = 0.0f;
    normal.z = 1.0f;
    normal.w = 1.0f;
    if (fx->mRider) {
        velocity = fx->mRider->getVelocity();
        normal = fx->mRider->getGroundNormal();
    }
    float speed = ~velocity;
    for (int i = 0; i < 10; i++) {
        int emit = 0;
        if (!fx->mEmitters[i]) {
            continue;
        }
        tAttachedEmitterType* type = fx->mEmitters[i]->mType;
        if (fx->mBoneIndices[fx->mEmitters[i]->Unknown200] < 0) {
            continue; // ONLINE: a model without that bone
        }
        if (fx->mEmitters[i]->Unknown204 == 0 && type->MinSpeed * 27.777779f <= speed &&
            speed <= type->MaxSpeed * 27.777779f) {
            emit = 1;
        }
        if (type->Chance < 0.99f && type->Chance < FXRand(1.0f)) {
            emit = 0;
        }
        if (type->Pulse < 0.99f) {
            fx->mEmitters[i]->Unknown208 += type->PulseRate * TICK_DT;
            if (fx->mEmitters[i]->Unknown208 >= 4.0f) {
                fx->mEmitters[i]->Unknown208 -= 4.0f;
            }
            if (type->Pulse < (perlinNoise(fx->mEmitters[i]->Unknown208, 3) + 1.0f) * 0.5f) {
                emit = 0;
            }
        }
        const t4Matrix& bone = fx->mAnimModel->SkelMatrices[fx->mBoneIndices[fx->mEmitters[i]->Unknown200]];
        t4Vector position = bone.getOffset();
        {
            float x = type->OffsetX;
            float y = type->OffsetY;
            float z = type->OffsetZ;
            t4Vector offset;
            offset.x = x;
            offset.y = y;
            offset.z = z;
            offset.w = 1.0f;
            int bone = fx->mEmitters[i]->Unknown200;
            // Set in each arm that uses it, as in DevvyDont: retail loads the 75 in each arm (x + 75.0f directly is
            // 97.52%).
            float side;
            if (bone == 25) {
                fx->UnknownA0 = 1;
                float spreadX = FXRand(-85.0f, 85.0f);
                float spreadZ = FXRand(-14.0f, 14.0f);
                offset.x = x + spreadX;
                offset.z = z + spreadZ;
            } else if (bone == 23) {
                side = 75.0f;
                offset.x = x + side;
            } else if (bone == 24) {
                side = 75.0f;
                offset.x = x - side;
            }
            offset.x *= fx->mAnimModel->ScaleVect.x;
            offset.y *= fx->mAnimModel->ScaleVect.y;
            offset.z *= fx->mAnimModel->ScaleVect.z;
            if (offset.x != 0.0f || offset.y != 0.0f || offset.z != 0.0f) {
                t4Matrix boneMatrix = fx->mAnimModel->SkelMatrices[fx->mBoneIndices[fx->mEmitters[i]->Unknown200]];
                boneMatrix.setOffset(t4Vector::Zero);
                offset = boneMatrix * offset;
                position += offset;
            }
        }
        if (emit) {
            t4Vector emitVelocity =
                velocity * type->VelScale + normal * type->NormalScale + normal * type->NormalSpeedScale * speed;
            if (type->DirX != 0.0f || type->DirY != 0.0f || type->DirZ != 0.0f) {
                t4Matrix boneMatrix = fx->mAnimModel->SkelMatrices[fx->mBoneIndices[fx->mEmitters[i]->Unknown200]];
                boneMatrix.setOffset(t4Vector::Zero);
                float x = type->DirX;
                float y = type->DirY;
                float z = type->DirZ;
                t4Vector direction;
                direction.x = x;
                direction.y = y;
                direction.z = z;
                direction.w = 1.0f;
                direction = boneMatrix * direction;
                emitVelocity += direction;
            }
            fx->mEmitters[i]->updateBASE(&position, &emitVelocity, true, TICK_DT);
        } else {
            fx->mEmitters[i]->updateBASE(&position, 0, false, TICK_DT);
        }
    }
}

int cAttachedEmitterFX::addEmitter(int type, int unknown)
{
    for (int i = 0; i < 10; i++) {
        if (!mEmitters[i]) {
            mEmitters[i] = new cAttachedDynamicEmitter;
            mEmitters[i]->Unknown200 = unknown;
            mEmitters[i]->Unknown204 = 0;
            mEmitters[i]->mType = gpAttachedEmitterTypes + type;
            mEmitters[i]->setupEmitter(reinterpret_cast<const tParticleData*>(mEmitters[i]->mType),
                                       mEmitters[i]->m_emitter.SeedX0);
            mEmitters[i]->reset();
            return i;
        }
    }
    return -1;
}

void cAttachedEmitterFX::removeEmitter(int slot)
{
    delete mEmitters[slot];
    mEmitters[slot] = 0;
}

void cAttachedEmitterFX::stopEmitter(int slot)
{
    mEmitters[slot]->Unknown204 = 1;
}

void cAttachedEmitterFX::startEmitter(int slot)
{
    mEmitters[slot]->Unknown204 = 0;
}

void cAttachedEmitterFX::disableEmitter(int slot)
{
    mEmitters[slot]->m_enabled = false;
}

void cAttachedEmitterFX::enableEmitter(int slot)
{
    mEmitters[slot]->m_enabled = true;
}

void cAttachedEmitterFX::findBones()
{
    mBoneIndices[0] = mAnimModel->getBoneSkelIndex(0, "head");
    mBoneIndices[1] = mAnimModel->getBoneSkelIndex(0, "neck");
    mBoneIndices[2] = mAnimModel->getBoneSkelIndex(0, "upperspine");
    mBoneIndices[3] = mAnimModel->getBoneSkelIndex(0, "middlespine");
    mBoneIndices[4] = mAnimModel->getBoneSkelIndex(0, "lowerspine");
    mBoneIndices[5] = mAnimModel->getBoneSkelIndex(0, "hips");
    mBoneIndices[6] = mAnimModel->getBoneSkelIndex(0, "clavicleleft");
    mBoneIndices[7] = mAnimModel->getBoneSkelIndex(0, "bicepleft");
    mBoneIndices[8] = mAnimModel->getBoneSkelIndex(0, "biceptwistleft");
    mBoneIndices[9] = mAnimModel->getBoneSkelIndex(0, "forearmleft");
    mBoneIndices[10] = mAnimModel->getBoneSkelIndex(0, "handleft");
    mBoneIndices[11] = mAnimModel->getBoneSkelIndex(0, "clavicleright");
    mBoneIndices[12] = mAnimModel->getBoneSkelIndex(0, "bicepright");
    mBoneIndices[13] = mAnimModel->getBoneSkelIndex(0, "biceptwistright");
    mBoneIndices[14] = mAnimModel->getBoneSkelIndex(0, "forearmright");
    mBoneIndices[15] = mAnimModel->getBoneSkelIndex(0, "handright");
    mBoneIndices[16] = mAnimModel->getBoneSkelIndex(0, "thighleft");
    mBoneIndices[17] = mAnimModel->getBoneSkelIndex(0, "shinleft");
    mBoneIndices[18] = mAnimModel->getBoneSkelIndex(0, "footleft");
    mBoneIndices[19] = mAnimModel->getBoneSkelIndex(0, "thighright");
    mBoneIndices[20] = mAnimModel->getBoneSkelIndex(0, "shinright");
    mBoneIndices[21] = mAnimModel->getBoneSkelIndex(0, "footright");
    mBoneIndices[22] = mAnimModel->getBoneSkelIndex(1, "board_childg");
    mBoneIndices[23] = mAnimModel->getBoneSkelIndex(1, "board_childg");
    mBoneIndices[24] = mAnimModel->getBoneSkelIndex(1, "board_childg");
    mBoneIndices[25] = mAnimModel->getBoneSkelIndex(1, "board_childg");
    // An empty loop over the 26 indices in retail (probably a compiled-out check).
    // ONLINE: a rider who isn't one of the game's may lack some of them, and -1 is no bone to read.
    for (int i = 25; i >= 0; i--) {
        if (mBoneIndices[i] < 0) {
            mBoneIndices[i] = mBoneIndices[5];
        }
    }
    mBonesFound = 1;
}

// ONLINE: empty on the PS2 (visualfx/attachedemittertypes*.cpp).
void func_002F8FF8() {}
void func_002FA5F8() {}

} // namespace ssx::online::ssx3::game
