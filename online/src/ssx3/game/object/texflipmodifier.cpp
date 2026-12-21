// Copied from SSX 3 (the decomp's src/object/texflipmodifier.cpp).
#include "common.h"
#include "outside.h"
#include "object/modifierblock.h"
#include "bx/bxutil.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

cTexFlipModifier::cTexFlipModifier(const tAddTexFlipData& data, tInstanceRecord* instance)
{
    Instance = instance;
    TexIndex = 0;
    NumMaterials = 0;
    NumTexFlipMaterials = 0;
    Type = data.Type;
    Speed = data.Speed * (1.0f / cAppMan::getAppMan()->getTimerHz());
    Dir = data.Dir;
    Time = 0.0f;
    BaseSpeed = Speed;
    if (data.StartId < Time) {
        TexIndex = static_cast<int>(EA::Math::fCeil(worldFrand(8.0f)));
    } else {
        TexIndex = data.StartId;
    }
    setupTexFlip();
}

// Finds how many textures the instance's flipping materials have, and gives each of them its own copy of the
// material record.
void cTexFlipModifier::setupTexFlip()
{
    NumTexFlipMaterials = 0;
    NumMaterials = ps2_ptr_cast<tMaterialBlockRecord*>(Instance->m_MaterialBlock)->m_iNumMaterials;
    int i;
    for (i = 0; i < NumMaterials; i++) {
        tTextureFlipRecord* flip = ps2_ptr_cast<tMaterialBlockRecord*>(Instance->m_MaterialBlock)
                                       ->m_Materials[i].m_pMaterial->m_TextureFlip.m_pTextureFlip;
        if (flip) {
            NumTexFlipMaterials = flip->m_iNumTextures;
            break;
        }
    }
    setTexIndex(TexIndex);

    MEM_fill(&MaterialBlock, 0, sizeof(MaterialBlock));
    MaterialBlock.m_iNumMaterials = NumMaterials;
    for (i = 0; i < NumMaterials; i++) {
        tMaterialRecord* material =
            ps2_ptr_cast<tMaterialBlockRecord*>(Instance->m_MaterialBlock)->m_Materials[i].m_pMaterial;
        if (material->m_TextureFlip.m_pTextureFlip) {
            MaterialBlock.Materials[i] = &MaterialBlock.MaterialRecords[i];
            MaterialBlock.Materials[i]->Unknown0C = material->Unknown0C;
            tMaterialRecord* first = MaterialBlock.MaterialRecords;
            for (int k = 1; k < 4; k++) {  // counting from 1 keeps retail's upward walk
                // Retail clears the first record's, whichever material this is.
                first->Unknown02[k - 1] = -1;
            }
            MaterialBlock.MaterialRecords[i].m_sTexture =
                material->m_TextureFlip.m_pTextureFlip->GetTextureTable()[TexIndex];
        } else {
            MaterialBlock.Materials[i] = material;
        }
    }
}

// Picks a texture; an index past the end gives the last one.
void cTexFlipModifier::setTexIndex(int index)
{
    if (index >= getNumTextures()) {
        index = getNumTextures() - 1;
    }
    TexIndex = index;
    setupMaterialRecords();
}

// Gives each animated material copy the current texture of its flip.
void cTexFlipModifier::setupMaterialRecords()
{
    for (int i = 0; i < NumMaterials; i++) {
        tMaterialBlockRecord* block = ps2_ptr_cast<tMaterialBlockRecord*>(Instance->m_MaterialBlock);
        tTextureFlipRecord* flip = block->m_Materials[i].m_pMaterial->m_TextureFlip.m_pTextureFlip;
        if (flip) {
            MaterialBlock.MaterialRecords[i].m_sTexture = flip->GetTextureTable()[TexIndex];
        }
    }
}

// Type 0 steps through the textures in the direction of Dir. Types 1 and 2 alternate: a quick step, then a
// slower one of random length.
void cTexFlipModifier::update()
{
    if (Speed > 0.0f) {
        Time += Speed;
        if (Time >= 1.0f) {
            Time -= 1.0f;
            if (Type == 0) {
                if (Dir == 0) {
                    TexIndex++;
                    if (TexIndex >= getNumTextures()) {
                        TexIndex = 0;
                    }
                } else {
                    TexIndex--;
                    if (TexIndex < 0) {
                        TexIndex = getNumTextures() - 1;
                    }
                }
            } else if (Type == 1) {
                Speed = 10.0f / cAppMan::getAppMan()->getTimerHz();
                Type = 2;
                TexIndex++;
                if (TexIndex >= getNumTextures()) {
                    TexIndex = 0;
                }
            } else if (Type == 2) {
                float scale = worldFrand(0.25f, 1.0f);
                Speed = BaseSpeed * scale;
                Type = 1;
                TexIndex++;
                if (TexIndex >= getNumTextures()) {
                    TexIndex = 0;
                }
            }
            setTexIndex(TexIndex);
        }
    }
}

// The signal numbers have no names: 300 sets the speed, 301 picks a texture and 302 steps to the next one.
void cTexFlipModifier::signal(int signal, float value)
{
    switch (signal) {
    case 300:
        Speed = value;
        break;
    case 301:
        if (value >= 0.0f && value < 9.0f) {
            TexIndex = static_cast<int>(EA::Math::fCeil(value));
            setTexIndex(TexIndex);
        }
        break;
    case 302:
        TexIndex++;
        if (TexIndex >= getNumTextures()) {
            TexIndex = 1;
        }
        setTexIndex(TexIndex);
        break;
    }
}

} // namespace ssx::online::ssx3::game
