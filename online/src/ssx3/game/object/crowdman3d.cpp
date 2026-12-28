// Copied from SSX 3 (the decomp's src/object/crowdman3d.cpp).
#include "common.h"
#include "object/crowdman3d.h"
#include "object/keyframeanim.h"
#include "outside.h"
#include "world/world.h"
#include "world/worldcache.h"
#include "util/objectinterface.h"
#include "render/graphicsman.h"
#include "object/instancenode.h"
#include "port/between_steps.h" // ONLINE
#include "bx/bxutil.h"

namespace ssx::online::ssx3::game {

inline void tCrowd3DBlock::add(tResourceID id)
{
    for (int i = 0;; i++) {
        if (i == (int)Instances.size()) { // ONLINE
            Instances.emplace_back();
        }
        if (Instances[i].Id == tResourceID::Invalid()) {
            if (NumInstances <= 0) {
                setInstance(id);
            }
            tInstanceRecord* instance = cObjectInterface::getWorld()->getInstanceResource(id);
            instance->m_iFlags = (instance->m_iFlags & ~2u) | 4;
            Instances[i].Id = id;
            Instances[i].TextureFrame = NumTextures != 0 ? worldRand() % NumTextures : 0;
            NumInstances++;
            return;
        }
    }
}

inline void tCrowd3DBlock::remove(tResourceID id)
{
    for (int i = 0; i < (int)Instances.size(); i++) {
        if (Instances[i].Id == id) {
            tInstanceRecord* instance = cObjectInterface::getWorld()->getInstanceResource(id);
            instance->m_iFlags = (instance->m_iFlags & ~4u) | 2;
            Instances[i].Id.m_ID = 0xFFFFFFFF;
            if (--NumInstances <= 0) {
                freeAnim();
                init();
            }
            return;
        }
    }
}

cCrowdMan3d::cCrowdMan3d()
{
    TheCrowdMan3d = this;
    for (int i = 0; i < (int)Sections.size(); i++) {
        Sections[i].init();
    }
}

cCrowdMan3d::~cCrowdMan3d()
{
    for (int i = 0; i < (int)Sections.size(); i++) {
        Sections[i].purge();
    }
    TheCrowdMan3d = 0;
}

// Restarts each of the five blocks.
void cCrowdMan3d::reset()
{
    for (int i = 0; i < (int)Sections.size(); i++) {
        Sections[i].purge();
        Sections[i].init();
    }
}

void cCrowdMan3d::removeSection(unsigned int section)
{
    for (int i = 0; i < (int)Sections.size(); i++) {
        Sections[i].removeSection(section);
    }
}

void cCrowdMan3d::add(tResourceID id)
{
    tInstanceRecord* inst = cObjectInterface::getWorld()->getInstanceResource(id);
    for (int i = 0; i < (int)Sections.size(); i++) {
        if (inst->m_pModel->m_RID.m_Index == Sections[i].ModelIndex) {
            Sections[i].add(id);
            return;
        }
    }
    for (int i = 0; i < (int)Sections.size(); i++) {
        if (Sections[i].ModelIndex == 0xFFFFFFFF) {
            Sections[i].ModelIndex = inst->m_pModel->m_RID.m_Index;
            Sections[i].add(id);
            return;
        }
    }
    Sections.emplace_back().ModelIndex = inst->m_pModel->m_RID.m_Index; // ONLINE
    Sections.back().add(id);
}

void cCrowdMan3d::remove(tResourceID id)
{
    tModelRecord* model = cObjectInterface::getWorld()->getInstanceResource(id)->m_pModel;
    for (int i = 0; i < (int)Sections.size(); i++) {
        if (model->m_RID.m_Index == Sections[i].ModelIndex) {
            Sections[i].remove(id);
            return;
        }
    }
}

void cCrowdMan3d::update()
{
    for (int i = 0; i < (int)Sections.size(); i++) {
        if (Sections[i].ModelIndex != 0xFFFFFFFF) {
            Sections[i].update();
        }
    }
}

void cCrowdMan3d::render()
{
    for (int i = 0; i < (int)Sections.size(); i++) {
        if (Sections[i].ModelIndex != 0xFFFFFFFF) {
            Sections[i].render();
        }
    }
}

void tCrowd3DBlock::init()
{
    NumInstances = 0;
    Time = 0.0f;
    ModelIndex = 0xFFFFFFFF;
    InstanceId.m_ID = 0xFFFFFFFF;
    AnimMats = 0;
    AnimFrames = 0;
    Model = 0;
    NumTextures = 0;
    NumMaterials = 0;
    for (int i = 0; i < (int)Instances.size(); i++) {
        Instances[i].Id.m_ID = 0xFFFFFFFF;
        Instances[i].TextureFrame = 0;
    }
}

void tCrowd3DBlock::purge()
{
    freeAnim();
}

void tCrowd3DBlock::setInstance(tResourceID id)
{
    InstanceId = id;
    Time = 0.0f;
    TimeStep = 1.0f / cAppMan::getAppMan()->getTimerHz();
    setupAnim();
}

void tCrowd3DBlock::setupAnim()
{
    tInstanceRecord* instance = cObjectInterface::getWorld()->getInstanceResource(InstanceId);
    Model = instance->m_pModel;
    AnimTime = Model->m_fAnimTime;
    t4Matrix*& animMats = AnimMats; // retail takes the member's address before allocating
    animMats = new t4Matrix[Model->m_iNumMeshes];
    tMeshHeirarchyRecord* mesh = ps2_ptr_cast<tMeshHeirarchyRecord*>(Model->m_MeshHeirarchy);
    NumAnimFrames = 0;
    int i;
    for (i = 0; i < Model->m_iNumMeshes; i++, mesh++) {
        if (mesh->m_MeshAnim.m_pAnim) {
            NumAnimFrames++;
        }
    }
    if (NumAnimFrames) {
        cMeshAnimFrame*& animFrames = AnimFrames;
        animFrames = new cMeshAnimFrame[NumAnimFrames];
    } else {
        AnimFrames = 0;
    }
    int frame = 0;
    mesh = ps2_ptr_cast<tMeshHeirarchyRecord*>(Model->m_MeshHeirarchy);
    for (i = 0; i < Model->m_iNumMeshes; i++, mesh++) {
        if (mesh->m_MeshAnim.m_pAnim) {
            AnimFrames[frame++].setAnimRecord(mesh->m_MeshAnim.m_pAnim);
        }
    }
    for (i = 0; i < NumAnimFrames; i++) {
        AnimFrames[i].update(Time);
    }
    buildMeshMatrices();

    NumTextures = 0;
    tMaterialBlockRecord* block = ps2_ptr_cast<tMaterialBlockRecord*>(instance->m_MaterialBlock);
    NumMaterials = block->m_iNumMaterials;
    for (i = 0; i < NumMaterials; i++) {
        tTextureFlipRecord* flip = ps2_ptr_cast<tMaterialBlockRecord*>(instance->m_MaterialBlock)
                                       ->m_Materials[i].m_pMaterial->m_TextureFlip.m_pTextureFlip;
        if (flip) {
            NumTextures = flip->m_iNumTextures;
            break;
        }
    }
    MEM_fill(&MaterialBlock, 0, sizeof(MaterialBlock));
    MaterialBlock.m_iNumMaterials = NumMaterials;
    for (i = 0; i < NumMaterials; i++) {
        tMaterialRecord* material =
            ps2_ptr_cast<tMaterialBlockRecord*>(instance->m_MaterialBlock)->m_Materials[i].m_pMaterial;
        if (material->m_TextureFlip.m_pTextureFlip) {
            MaterialBlock.Materials[i] = &MaterialBlock.MaterialRecords[i];
            MaterialBlock.Materials[i]->Unknown0C = material->Unknown0C;
            tMaterialRecord* first = MaterialBlock.MaterialRecords;
            for (int k = 1; k < 4; k++) {  // counting from 1 keeps retail's upward walk
                // Retail clears the first record's, whichever material this is (as in setupTexFlip).
                first->Unknown02[k - 1] = -1;
            }
            MaterialBlock.MaterialRecords[i].m_sTexture =
                material->m_TextureFlip.m_pTextureFlip->GetTextureTable()[0];
        } else {
            MaterialBlock.Materials[i] = material;
        }
    }
}

void tCrowd3DBlock::setTextureFrame(int frame)
{
    tInstanceRecord* instance = cObjectInterface::getWorld()->getInstanceResource(InstanceId);
    for (int i = 0; i < NumMaterials; i++) {
        tMaterialBlockRecord* block = ps2_ptr_cast<tMaterialBlockRecord*>(instance->m_MaterialBlock);
        tTextureFlipRecord* flip = block->m_Materials[i].m_pMaterial->m_TextureFlip.m_pTextureFlip;
        if (flip) {
            MaterialBlock.MaterialRecords[i].m_sTexture = flip->GetTextureTable()[frame];
        }
    }
}

void tCrowd3DBlock::freeAnim()
{
    delete[] AnimFrames;
    delete[] AnimMats;
    AnimFrames = 0;
    AnimMats = 0;
}

void tCrowd3DBlock::removeSection(unsigned int section)
{
    for (int i = 0; i < (int)Instances.size(); i++) {
        if (Instances[i].isValid() && Instances[i].Id.m_Section == section) {
            remove(Instances[i].Id);
        }
    }
}

void tCrowd3DBlock::update()
{
    Time += TimeStep;
    if (Time > AnimTime) {
        Time -= AnimTime;
    }
    for (int i = 0; i < NumAnimFrames; i++) {
        AnimFrames[i].update(Time);
    }
    buildMeshMatrices();
}

// Builds every mesh's matrix, as cAnimNode::makeAnimMats does but with no root: an animated mesh takes its next
// animation frame's matrix, and every translation is scaled by the scale of the block's own instance (InstanceId).
void tCrowd3DBlock::buildMeshMatrices()
{
    tMeshHeirarchyRecord* mesh = ps2_ptr_cast<tMeshHeirarchyRecord*>(Model->m_MeshHeirarchy);
    float s = cObjectInterface::getWorld()->getInstanceResource(InstanceId)->m_fScale;
    t4Vector scale;
    scale.x = s;
    scale.y = s;
    scale.z = s;
    scale.w = 1.0f;
    int frame = 0;
    for (int i = 0; i < Model->m_iNumMeshes; i++, mesh++) {
        if (mesh->m_MeshAnim.m_pAnim) {
            if (mesh->m_iParentID != -1) {
                AnimMats[i] = animscalemult(AnimMats[mesh->m_iParentID], AnimFrames[frame++].getFrameMatrix(), scale);
            } else {
                AnimMats[i] = AnimFrames[frame++].getFrameMatrix();
                t4Vector scaled;
                t4Vector offset = AnimMats[i].getOffset();
                scaled.x = offset.x * scale.x;
                scaled.y = offset.y * scale.y;
                scaled.z = offset.z * scale.z;
                scaled.w = offset.w * scale.w;
                AnimMats[i].setOffset(scaled);
            }
        } else {
            if (mesh->m_iParentID != -1) {
                AnimMats[i] = animscalemult(AnimMats[mesh->m_iParentID], *mesh->m_MeshMatrix.m_pMatrix, scale);
            } else {
                AnimMats[i] = *mesh->m_MeshMatrix.m_pMatrix;
                t4Vector scaled;
                t4Vector offset = AnimMats[i].getOffset();
                scaled.x = offset.x * scale.x;
                scaled.y = offset.y * scale.y;
                scaled.z = offset.z * scale.z;
                scaled.w = offset.w * scale.w;
                AnimMats[i].setOffset(scaled);
            }
        }
    }
}

void tCrowd3DBlock::render()
{
    cGraphicsMan* graphics = GrMan;
    const t4Matrix* AnimMats = 0; // ONLINE: where they are in this picture
    for (int i = 0; i < (int)Instances.size(); i++) {
        if (Instances[i].Id == tResourceID::Invalid()) {
            continue;
        }
        tInstanceRecord* instance = cObjectInterface::getWorld()->getInstanceResource(Instances[i].Id);
        if (!cWorld::getTheWorld()->isValid(instance)) {
            continue;
        }
        if (!AnimMats && this->AnimMats) {
            AnimMats = port::between_steps(this, this->AnimMats, instance->m_pModel ? instance->m_pModel->m_iNumMeshes : 0);
        }
        if (NumTextures >= 2) {
            setTextureFrame(Instances[i].TextureFrame);
            graphics->RenderModel(instance, reinterpret_cast<tMaterialBlockRecord*>(&MaterialBlock),
                                  instance->m_fmTransform, 1.0f, AnimMats, 0, 0);
        } else {
            graphics->RenderModel(instance, AnimMats, 0, 0);
        }
    }
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
cCrowdMan3d* TheCrowdMan3d = 0;

} // namespace ssx::online::ssx3::game
