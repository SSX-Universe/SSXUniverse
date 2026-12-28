// Copied from SSX 3 (the decomp's src/main/crowdman2d.cpp).
#include "common.h"
#include "visualfx/fxworld.h"
#include "outside.h"
#include "main/crowdman2d.h"
#include "bx/bxutil.h"
#include "visualfx/crowdrender2d.h"
#include "render/graphicsman.h"
#include "world/chunkresolve.h"
#include "world/worldcache.h"
#include "util/objectinterface.h"

namespace ssx::online::ssx3::game {

// The material the crowd meshes are drawn with; its texture is the current animation frame.
extern tMaterialRecord gCrowdMaterial;
extern const char D_0047B320[];

cCrowdMan2d::cCrowdMan2d()
{
    TheCrowdMan2d = this;
    mRender = new cCrowdRender2D;
    mAnim = static_cast<cCrowdAnim2D*>(newCrowdAnim(mRender));
    int texture = mAnim->m_iCurrentFrameTexID;
    gCrowdMaterial.m_sTexture = texture;
    gCrowdMaterial.Unknown02[0] = -1;
    gCrowdMaterial.Unknown02[1] = -1;
    gCrowdMaterial.Unknown02[2] = -1;
    gCrowdMaterial.Unknown08 = 0;
    gCrowdMaterial.Unknown0C = 0x20000;
    gCrowdMaterial.m_TextureFlip.m_iTextureFlip = 0;
    reset();
}

cCrowdMan2d::~cCrowdMan2d()
{
    removeAll();
    TheCrowdMan2d = 0;
    delete mAnim;
    delete static_cast<cCrowdRender2D*>(mRender);
}

void cCrowdMan2d::reset()
{
    mLevel = 0;
    MEM_fill(mAreas, 0, sizeof(mAreas));
    for (int i = 0; i < 128; i++) {
        mSlots[i].Id.m_ID = 0xFFFFFFFF;
        mAreas[i].Timer = BXrand() % 300 + 300;
    }
    mNextFlash = 0;
    MEM_fill(mFlashes, 0, sizeof(mFlashes));
}

void cCrowdMan2d::removeAll()
{
    for (int i = 0; i < 128; i++) {
        if (mSlots[i].Id != tCrowd2DSlot().Id) {
            clearSlot(i);
        }
    }
}

void cCrowdMan2d::removeSection(unsigned int section)
{
    for (int i = 0; i < 128; i++) {
        if (mSlots[i].Id != tCrowd2DSlot().Id) {
            if (mSlots[i].Id.m_Section == section) {
                clearSlot(i);
            }
        }
    }
}

void cCrowdMan2d::clear()
{
    removeAll();
    reset();
}

void cCrowdMan2d::update()
{
    updateCrowdAnim(mAnim);
    int texture = mAnim->m_iCurrentFrameTexID;
    gCrowdMaterial.m_sTexture = texture;
    if (!tickFrame60()) {
        return;
    }
    for (int i = 0; i < 40; i++) {
        if (mFlashes[i].Life > 0) {
            mFlashes[i].Life--;
        }
    }
    updateLevel();
}

void cCrowdMan2d::updateLevel()
{
    int level = gSSXAudio->GetInstanceIntensity(0);
    if (level < 0) {
        level = -level;
    }
    if (level != mLevel) {
        int intensity = level > 0 ? level : 1;
        mLevel = level;
        mAnim->m_TargetState = intensity;
    }
    int step = mLevel * 10 + 4;
    for (int i = 0; i < 128; i++) {
        if (mSlots[i].Id.m_ID != 0xFFFFFFFF) {
            mAreas[i].Timer -= step;
            if (mAreas[i].Timer <= 0) {
                // ONLINE: the effects' random numbers (visualfx/fxworld.h), never the ride's.
                float x = FXRand(-1.0f, 1.0f);
                float y = FXRand(-1.0f, 1.0f);
                addFlash(mAreas[i].Center + mAreas[i].AxisX * x + mAreas[i].AxisY * y, 3);
                mAreas[i].Timer = 300 + (int)FXRand(0.0f, 300.0f);
            }
        }
    }
}

void cCrowdMan2d::addFlash(const t4Vector& position, int life)
{
    mFlashes[mNextFlash].Position = position;
    mFlashes[mNextFlash].Life = life;
    mNextFlash++;
    mNextFlash %= 40;
}

void cCrowdMan2d::add(tResourceID id)
{
    for (int i = 0; i < 128; i++) {
        if (mSlots[i].Id == tCrowd2DSlot().Id) {
            setSlot(i, id);
            break;
        }
    }
}

void cCrowdMan2d::remove(tResourceID id)
{
    for (int i = 0; i < 128; i++) {
        if (mSlots[i].Id == id) {
            clearSlot(i);
            break;
        }
    }
}

void cCrowdMan2d::setCrowdMaterial(tResourceID id, int mesh, int context)
{
    tInstanceRecord* instance = cObjectInterface::getWorld()->getInstanceResource(id);
    if (instance != 0) {
        tModelRecord* model = instance->m_pModel;
        tMaterialID* list = ps2_ptr_cast<tMaterialBlockRecord*>(instance->m_MaterialBlock)->m_Materials;
        tMeshHeirarchyRecord* meshes = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
        if (mesh < model->m_iNumMeshes) {
            tMeshRecord* record = meshes[mesh].m_Mesh.m_pMesh;
            if (context < record->m_iNumContexts) {
                list[record->m_pContexts[context].m_pContext->m_sMaterialIndex].m_pMaterial = &gCrowdMaterial;
            }
        }
    }
}

void cCrowdMan2d::setSlot(int slot, tResourceID id)
{
    mSlots[slot].Id = id;
    t4Vector corners[4];
    t3Vector verts[4];
    t2Vector uvs[4];
    tARGB colours[4];
    cGraphicsMan* graphics = GrMan;
    tInstanceRecord* instance = cWorld::getTheWorld()->getInstanceResource(id);
    graphics->GetMeshQuad(instance, 0, verts, uvs, colours);
    for (int i = 0; i < 4; i++) {
        corners[i] = instance->m_fmTransform * t4Vector(verts[i], 1.0f);
    }
    float edge = 0.45f;
    mAreas[slot].Center = corners[0] + (corners[3] - corners[0]) * 0.5f;
    float height = 150.0f;
    mAreas[slot].AxisX = (corners[2] - corners[0]) * edge;
    mAreas[slot].AxisY = (corners[1] - corners[0]) * edge;
    mAreas[slot].Center += t4Vector(0.0f, 0.0f, height, 0.0f);
}

void cCrowdMan2d::clearSlot(int slot)
{
    mSlots[slot] = tCrowd2DSlot();
}

// Draws each live flash as a 100 x 100 white sprite of effect texture 65; the draw state is set up before the first
// one and popped after the loop.
void cCrowdMan2d::renderFlashes()
{
    cGraphicsMan* graphics = GrMan;
    int started = 0;
    t2Vector uv0(0.0f, 0.0f);
    t2Vector uv1(1.0f, 1.0f);
    tARGB colour(1.0f, 1.0f, 1.0f, 1.0f);
    t2Vector size(100.0f, 100.0f);
    for (int i = 0; i < 40; i++) {
        if (mFlashes[i].Life > 0) {
            if (!started) {
                started = 1;
                graphics->PushDrawState();
                *graphics->CurrentDrawState() = sDrawState::s_defaultDrawState;
                graphics->SetTexture(graphics->getEffectTexMap(65), 0);
                graphics->SetTextureClamp(3, 0);
                graphics->SetDepthMask(1);
                graphics->SetPixelTest(0, 0, 0x14);
                graphics->SetAlphaSort(1, 0);
                graphics->SetDrawLayer(4);
                graphics->SetBlendMode(7);
            }
            graphics->DrawSprite(mFlashes[i].Position, size, uv0, uv1, colour);
        }
    }
    if (started) {
        graphics->PopDrawState();
    }
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
cCrowdMan2d* TheCrowdMan2d = 0;

} // namespace ssx::online::ssx3::game
