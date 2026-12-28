// Copied from SSX 3 (the decomp's src/object/flagnode.cpp).
#include "common.h"
#include "object/flagnode.h"
#include "util/objectinterface.h"
#include "outside.h"
#include "render/graphicsman.h"
#include "object/instancenode.h"
#include "object/animobject.h"
#include "bx/bxutil.h"
#include "world/worldcache.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

int cFlagSet::mgFrameToUpdateGridCounter = 0;

// The values are all read before the first is stored.
static inline void setVector(t3Vector& v, float x, float y, float z)
{
    v.x = x;
    v.y = y;
    v.z = z;
}

// Speeds are per second in the script data and per timer tick here.
tFlagState::tFlagState(tMakeFlagData* data)
{
    mBaseSideHeld = data->BaseSideHeld != 0;
    mOppositeSideHeld = data->OppositeSideHeld != 0;
    mPerpSideHeld = data->PerpSideHeld != 0;
    mOverSaturate = data->OverSaturate != 0;
    setVector(mLowWindMovement, data->LowWindX, data->LowWindY, data->LowWindZ);
    setVector(mHighWindMovement, data->HighWindX, data->HighWindY, data->HighWindZ);
    mMinWindFactor = data->MinWindFactor;
    mUScrollRate = data->UScroll * ticks2secs(1.0f);
    mVScrollRate = data->VScroll * ticks2secs(1.0f);
    mSpeed[0] = data->Speed1 * ticks2secs(1.0f);
    mMagnitude[0] = data->Magnitude1;
    mFrequency[0] = data->Frequency1;
    mSpeed[1] = data->Speed2 * ticks2secs(1.0f);
    mMagnitude[1] = data->Magnitude2;
    mFrequency[1] = data->Frequency2;
    mSpeed[2] = data->Speed3 * ticks2secs(1.0f);
    mMagnitude[2] = data->Magnitude3;
    mFrequency[2] = data->Frequency3;
    mSpeed[3] = data->Speed4 * ticks2secs(1.0f);
    mMagnitude[3] = data->Magnitude4;
    mFrequency[3] = data->Frequency4;
}

cFlagNode::cFlagNode(const int id, tInstanceRecord* instance, tMakeFlagData* data)
    : cInstanceNode(id, ATYPE_FLAG, instance)
{
    instance->m_iFlags = (instance->m_iFlags & ~2u) | 4;
    tFlagState state(data);
    cObjectInterface::getFlagManager()->AddFlag(instance, &state);
}

cFlagNode::~cFlagNode()
{
    cObjectInterface::getFlagManager()->RemoveFlag(Instance);
}

void cFlagNode::render()
{
}

tFlagSetState::tFlagSetState()
{
    mModelID.m_ID = 0xFFFFFFFF;
    mCurrentNumInstances = 0;
}

cFlagSet::cFlagSet()
{
    mGridMesh = 0;
    mVerts = 0;
    mFrameToUpdateGrid = mgFrameToUpdateGridCounter;
    mgFrameToUpdateGridCounter++;
    if (mgFrameToUpdateGridCounter >= 2) {
        mgFrameToUpdateGridCounter = 0;
    }
}

cFlagSet::~cFlagSet()
{
}

// True if this set already holds flags with the same model and settings as the new instance.
bool cFlagSet::SameKind(tFlagState* state, tInstanceRecord* instance)
{
    if (Empty()) {
        return false;
    }
    if (instance->m_pModel->m_RID.m_ID != mModelID.m_ID) {
        return false;
    }
    return memcmp(state, &mFlagData, sizeof(tFlagState)) == 0;
}

// The first flag of a set decides its kind and creates the mesh.
void cFlagSet::AddFlag(tFlagState* state, tInstanceRecord* instance)
{
    if (Empty()) {
        mFlagData = *state;
        mModelID = instance->m_pModel->m_RID;
        CreateMesh(instance);
    }
    mInstances.resize(mCurrentNumInstances);
    mInstances.push_back(instance);
    mCurrentNumInstances++;
}

// Removes the flag, moving the last one into its place; the mesh goes with the last flag.
bool cFlagSet::RemoveFlag(tInstanceRecord* instance)
{
    if (Empty()) {
        return false;
    }
    if (instance->m_pModel->m_RID.m_ID != mModelID.m_ID) {
        return false;
    }
    for (int i = 0; i < mCurrentNumInstances; i++) {
        if (mInstances[i]->m_RID.m_ID == instance->m_RID.m_ID) {
            mInstances[i] = mInstances[mCurrentNumInstances - 1];
            mInstances[mCurrentNumInstances - 1] = 0;
            mCurrentNumInstances--;
            if (Empty()) {
                PurgeMesh();
            }
            return true;
        }
    }
    return false;
}

// A random float in [0, 1).
static inline float frandUnit()
{
    union {
        unsigned int i;
        float f;
    } value;
    value.i = (worldRand() & 0x7FFFFF) | 0x3F800000;
    return value.f - 1.0f;
}

// Builds the cloth grid from the instance's first quad: 8 by 2 vertices for a flag with almost no ripple, else 8 by 5.
void cFlagSet::CreateMesh(tInstanceRecord* instance)
{
    for (int i = 0; i < 4; i++) {
        mFlagTime[i] = frandUnit();
    }
    mScrollU = 0.0f;
    mScrollV = 0.0f;
    cGraphicsMan* gfx = GrMan;
    t2Vector quv[4];
    tARGB qcol[4];
    t3Vector pos[4];
    gfx->GetMeshQuad(instance, 0, pos, quv, qcol);
    if (mFlagData.mMagnitude[2] < 0.01f && mFlagData.mMagnitude[3] < 0.01f) {
        mFlagVertsHorizontal = 8;
        mFlagVertsVertical = 2;
    } else {
        mFlagVertsHorizontal = 8;
        mFlagVertsVertical = 5;
    }
    mfFlagVertsHorizontalMinusOne = static_cast<float>(mFlagVertsHorizontal - 1);
    mfFlagVertsVerticalMinusOne = static_cast<float>(mFlagVertsVertical - 1);
    mGridMesh = gfx->CreateGridMesh(mFlagVertsHorizontal, mFlagVertsVertical, 0x60000000);
    if (mGridMesh == 0) {
        return;
    }
    mVerts = new t3Vector[mFlagVertsHorizontal * mFlagVertsVertical];
    t2Vector uv[50];
    tARGB col[50];
    int idx = 0;
    for (int row = 0; row < mFlagVertsVertical; row++) {
        for (int column = 0; column < mFlagVertsHorizontal; column++) {
            float fc = column / mfFlagVertsHorizontalMinusOne;
            float fr = row / mfFlagVertsVerticalMinusOne;
            mVerts[idx] = (pos[0] * (1.0f - fc) + pos[1] * fc) * (1.0f - fr) + (pos[2] * (1.0f - fc) + pos[3] * fc) * fr;
            uv[idx] = (quv[0] * (1.0f - fc) + quv[1] * fc) * (1.0f - fr) + (quv[2] * (1.0f - fc) + quv[3] * fc) * fr;
            col[idx].A = 1.0f;
            col[idx].R = (qcol[0].R * (1.0f - fc) + qcol[1].R * fc) * (1.0f - fr) +
                         (qcol[2].R * (1.0f - fc) + qcol[3].R * fc) * fr;
            col[idx].G = (qcol[0].G * (1.0f - fc) + qcol[1].G * fc) * (1.0f - fr) +
                         (qcol[2].G * (1.0f - fc) + qcol[3].G * fc) * fr;
            col[idx].B = (qcol[0].B * (1.0f - fc) + qcol[1].B * fc) * (1.0f - fr) +
                         (qcol[2].B * (1.0f - fc) + qcol[3].B * fc) * fr;
            idx++;
        }
    }
    t3Vector verts[50];
    updateGrid(verts);
    mGridMesh->Update(verts, col, uv);
}

void cFlagSet::PurgeMesh()
{
    if (mGridMesh != 0) {
        GrMan->DeleteGridMesh(mGridMesh);
        mGridMesh = 0;
    }
    if (mVerts != 0) {
        delete[] mVerts;
        mVerts = 0;
    }
}

// Runs the wave clocks, rebuilds the grid on this set's turn and scrolls the texture.
void cFlagSet::update()
{
    if (!cFlags::EnableUpdate() || Empty() || mGridMesh == 0) {
        return;
    }
    float windFactor = cObjectInterface::getFlagManager()->mCurrentWindFactor;
    float speed = mFlagData.mMinWindFactor + windFactor * (1.0f - mFlagData.mMinWindFactor);
    for (int i = 0; i < 4; i++) {
        mFlagTime[i] += tickStep(mFlagData.mSpeed[i] * speed);
        if (mFlagTime[i] >= 1.0f) {
            mFlagTime[i] -= 1.0f;
        }
    }
    if (tickFrame60() && cObjectInterface::getAITick() % 2 == mFrameToUpdateGrid) {
        t3Vector verts[50];
        updateGrid(verts);
        mGridMesh->Update(verts);
    }
    if (mFlagData.mUScrollRate > 0.001f || mFlagData.mVScrollRate > 0.001f) {
        mScrollU += tickStep(mFlagData.mUScrollRate);
        if (mScrollU > 1.0f) {
            mScrollU -= 1.0f;
        }
        mScrollV += tickStep(mFlagData.mVScrollRate);
        if (mScrollV > 1.0f) {
            mScrollV -= 1.0f;
        }
    }
}

// Draws every flag of the set that is loaded and on screen, with the scrolled texture matrix.
void cFlagSet::render()
{
    if (!cFlags::m_EnableRender) {
        return;
    }
    cGraphicsMan* gfx = GrMan;
    gfx->PushDrawState();
    *gfx->CurrentDrawState() = sDrawState::s_defaultDrawState;
    if (mFlagData.mOverSaturate) {
        // The context in a local gives retail's register order for the mask constants (a literal 0 is 99.23%).
        unsigned int context = 0;
        GrMan->CurrentDrawState()->alphaFix(0xFF, context);
        GrMan->CurrentDrawState()->blendMode(11);
    } else {
        gfx->CurrentDrawState()->blendMode(5);
    }
    for (int i = 0; i < mCurrentNumInstances; i++) {
        tInstanceRecord* instance = mInstances[i];
        if (cWorld::getTheWorld()->isValid(instance)) {
            int clipped = gfx->ClipBoundBox(t4Vector(instance->m_fvMin, 1.0f), t4Vector(instance->m_fvMax, 1.0f),
                                            gfx->GetNetMatrix());
            if (clipped != 1) {
                const t4Matrix& transform = instance->m_fmTransform;
                t4Matrix texMatrix;
                texMatrix.setIdentity();
                texMatrix.Matrix.M[3][0] = mScrollU;
                texMatrix.Matrix.M[3][1] = mScrollV;
                if (mGridMesh != 0) {
                    mGridMesh->Render(&transform, ps2_ptr_cast<const tMaterialBlockRecord*>(instance->m_MaterialBlock),
                                      &texMatrix);
                } else {
                    gfx->RenderModel(instance, 0, 0, 0);
                }
            }
        }
    }
    gfx->PopDrawState();
}

// Animates the flag grid into verts: sine waves along the columns, then ripples per vertex.
void cFlagSet::updateGrid(t3Vector* verts)
{
    bool bothHeld = mFlagData.mBaseSideHeld != 0 && mFlagData.mOppositeSideHeld != 0;
    bool neitherHeld = mFlagData.mBaseSideHeld == 0 && mFlagData.mOppositeSideHeld == 0;
    float wind = mFlagData.mMinWindFactor +
                 cObjectInterface::getFlagManager()->mCurrentWindFactor * (1.0f - mFlagData.mMinWindFactor);
    float aTime[4];
    float mag[4];
    for (int i = 0; i < 4; i++) {
        aTime[i] = mFlagTime[i] * -(2.0f * EA::Math::kPi);
        mag[i] = mFlagData.mMagnitude[i] * wind;
    }
    t3Vector horizontalOffset[10];
    float fi = 0.0f;
    float accX = 0.0f;
    float accY = 0.0f;
    for (int i = 0; i < mFlagVertsHorizontal; i++) {
        float iRatio = fi / mfFlagVertsHorizontalMinusOne;
        float iRatioMultiplier = iRatio;
        int idx = i;
        if (neitherHeld) {
            iRatioMultiplier = 1.0f;
        } else if (bothHeld) {
            if (iRatio > 0.5f) {
                iRatioMultiplier = 1.0f - iRatio;
            }
        } else if (mFlagData.mOppositeSideHeld == 1) {
            idx = mFlagVertsHorizontal - i - 1;
        }
        float waveSin;
        float waveCos;
        cSinCosTable::sincos(aTime[0] + iRatio * (2.0f * EA::Math::kPi) * mFlagData.mFrequency[0], waveSin, waveCos);
        if (!bothHeld) {
            accX += mag[0] * iRatioMultiplier * waveCos;
        }
        horizontalOffset[idx] = t3Vector(mag[0] * iRatioMultiplier * waveSin, accX, 0.0f);
        cSinCosTable::sincos(aTime[1] + iRatio * (2.0f * EA::Math::kPi) * mFlagData.mFrequency[1], waveSin, waveCos);
        if (!bothHeld) {
            accY += mag[1] * iRatioMultiplier * waveCos;
        }
        horizontalOffset[idx] += t3Vector(mag[1] * iRatioMultiplier * waveSin, accY, 0.0f);
        t3Vector highWind = mFlagData.mHighWindMovement * iRatioMultiplier * wind;
        t3Vector lowWind = mFlagData.mLowWindMovement * iRatioMultiplier * (1.0f - wind);
        horizontalOffset[idx] += highWind + lowWind;
        fi += 1.0f;
    }
    int vertexIndex = 0;
    float fj = 0.0f;
    for (int j = 0; j < mFlagVertsVertical; j++) {
        float fi2 = 0.0f;
        for (int i = 0; i < mFlagVertsHorizontal; i++, fi2 += 1.0f) {
            float iRatioMultiplier = fi2 / mfFlagVertsHorizontalMinusOne;
            float jRatio = fj / mfFlagVertsVerticalMinusOne;
            float iRatio = iRatioMultiplier;
            if (bothHeld) {
                if (iRatio > 0.5f) {
                    iRatioMultiplier = 1.0f - iRatio;
                }
            } else if (mFlagData.mOppositeSideHeld == 1) {
                iRatioMultiplier = 1.0f - iRatio;
                iRatio = iRatioMultiplier;
            } else if (neitherHeld) {
                iRatioMultiplier = 1.0f;
            }
            if (mFlagData.mPerpSideHeld && jRatio == 0.0f) {
                verts[vertexIndex] = mVerts[vertexIndex];
            } else {
                verts[vertexIndex] = mVerts[vertexIndex] + horizontalOffset[i];
                if (iRatio > 0.0f && mag[2] > 0.01f) {
                    float waveSin;
                    float waveCos;
                    float tRatio = (iRatio + jRatio) * 0.5f;
                    float tRatioMultiplier = (iRatioMultiplier + jRatio) * 0.5f;
                    cSinCosTable::sincos(aTime[2] + tRatio * (mFlagData.mFrequency[2] * (2.0f * EA::Math::kPi)), waveSin,
                                         waveCos);
                    verts[vertexIndex] += t3Vector(mag[2] * iRatioMultiplier * waveSin, mag[2] * tRatioMultiplier * waveCos,
                                                   mag[2] * jRatio * waveSin);
                }
                if (iRatio > 0.0f && mag[3] > 0.01f) {
                    float waveSin;
                    float waveCos;
                    float tRatio = (iRatio + jRatio) * 0.5f;
                    float tRatioMultiplier = (iRatioMultiplier + jRatio) * 0.5f;
                    cSinCosTable::sincos(aTime[3] + tRatio * (mFlagData.mFrequency[3] * (2.0f * EA::Math::kPi)), waveSin,
                                         waveCos);
                    verts[vertexIndex] += t3Vector(mag[3] * iRatioMultiplier * waveSin, mag[3] * tRatioMultiplier * waveCos,
                                                   mag[3] * (1.0f - jRatio) * waveSin);
                }
                vertexIndex++;
            }
        }
        fj += 1.0f;
    }
}

cFlagManager::cFlagManager(int id)
    : cObjNode(id)
{
    mWindBase = 0.5f;
    mWindDelta = 0.25f;
    mWindTime = 0.0f;
    mCurrentWindFactor = 0.0f;
}

cFlagManager::~cFlagManager()
{
}

// Puts the instance's flag in a set of its kind, or starts a new set in an empty one.
void cFlagManager::AddFlag(tInstanceRecord* instance, tFlagState* state)
{
    for (int i = 0; i < (int)mFlagSets.size(); i++) {
        if (!mFlagSets[i].Empty() && mFlagSets[i].SameKind(state, instance)) {
            mFlagSets[i].AddFlag(state, instance);
            return;
        }
    }
    for (int i = 0; i < (int)mFlagSets.size(); i++) {
        if (mFlagSets[i].Empty()) {
            mFlagSets[i].AddFlag(state, instance);
            return;
        }
    }
    mFlagSets.emplace_back().AddFlag(state, instance); // ONLINE
}

// Takes the instance's flag out of whichever set holds it.
void cFlagManager::RemoveFlag(tInstanceRecord* instance)
{
    for (int i = 0; i < (int)mFlagSets.size(); i++) {
        if (!mFlagSets[i].Empty() && mFlagSets[i].RemoveFlag(instance)) {
            return;
        }
    }
}

// Once a second the wind moves to a new base with a random change of up to the peak's gust strength, kept
// within 0 to 1; the factor blends towards it. Then every set in use is updated.
void cFlagManager::update()
{
    float gust = 0.15f;
    switch (cObjectInterface::getPeakNumber()) {
    case 1:
        break;
    case 2:
        gust = 0.3f;
        break;
    case 3:
        gust = 0.45f;
        break;
    }
    mWindTime += 1.0f / cAppMan::getAppMan()->getTimerHz();
    if (mWindTime >= 1.0f) {
        mWindTime -= 1.0f;
        mWindBase += mWindDelta;
        mWindDelta = worldFrand(-gust, gust);
        if (mWindBase + mWindDelta < 0.0f) {
            mWindDelta = -mWindBase;
        }
        if (mWindBase + mWindDelta > 1.0f) {
            mWindDelta = 1.0f - mWindBase;
        }
    }
    mCurrentWindFactor = mWindBase + mWindDelta * mWindTime;
    for (int i = 0; i < (int)mFlagSets.size(); i++) {
        if (!mFlagSets[i].Empty()) {
            mFlagSets[i].update();
        }
    }
}

void cFlagManager::render()
{
    for (int i = 0; i < (int)mFlagSets.size(); i++) {
        cFlagSet* flags = &mFlagSets[i];
        if (flags->mCurrentNumInstances != 0) {
            flags->render();
        }
    }
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
int cFlags::m_EnableUpdate = 1;
int cFlags::m_EnableRender = 1;

} // namespace ssx::online::ssx3::game
