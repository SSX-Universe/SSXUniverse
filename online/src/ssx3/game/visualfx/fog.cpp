// Copied from SSX 3 (the decomp's src/visualfx/fog.cpp).
#include "common.h"
#include "render/ps2graphicsman.h"
#include "outside.h"
#include "world/chunkresolve.h"
#include <stdlib.h>
#include "render/graphicsman.h"
#include "visualfx/fogparticleman.h"
#include "confman/cmrender.h"

namespace ssx::online::ssx3::game {

cFogParticleMan::cFogParticleMan()
{
    miNumSphere = 0;
}

// Draws this frame's fog spheres back to front with the fog texture, then empties the list.
void cFogParticleMan::render()
{
    if (miNumSphere != 0) {
        qsort(mSortKey, miNumSphere, sizeof(tFogSortKey), _FogSortFuc);
        cGraphicsMan::TheGraphicsMan->PushDrawState();
        int texture = cGraphicsMan::TheGraphicsMan->getEffectTexMap(4);
        cGraphicsMan::TheGraphicsMan->SetDrawLayer(7);
        cGraphicsMan::TheGraphicsMan->SetAlphaSort(2, 0x3FF);
        cGraphicsMan::TheGraphicsMan->SetTexture(texture, 0);
        cGraphicsMan::TheGraphicsMan->SetTextureClamp(3);
        cGraphicsMan::TheGraphicsMan->SetTexture(-1, 1);
        cGraphicsMan::TheGraphicsMan->SetBlendMode(5);
        cGraphicsMan::TheGraphicsMan->SetDepthMask(1);
        cGraphicsMan::TheGraphicsMan->SetPixelTest(0, 3, 0);
        platformrender();
        cGraphicsMan::TheGraphicsMan->PopDrawState();
        miNumSphere = 0;
    }
}

int cFogParticleMan::_FogSortFuc(const void* a, const void* b)
{
    const tFogSortKey* ka = static_cast<const tFogSortKey*>(a);
    const tFogSortKey* kb = static_cast<const tFogSortKey*>(b);
    if (ka->miZ < kb->miZ) {
        return 1;
    }
    if (kb->miZ < ka->miZ) {
        return -1;
    }
    return 0;
}

// The clip outcode of a projected point (cPS2GraphicsMan::GetOutCode's tests without its transform).
static inline int fogOutCode(const cPS2GraphicsMan* graphicsMan, const t4Vector& p)
{
    int code = 0;
    if (p.x < graphicsMan->ScreenMin.x) {
        code |= 2;
    }
    if (graphicsMan->ScreenMax.x < p.x) {
        code |= 1;
    }
    if (p.y < graphicsMan->ScreenMin.y) {
        code |= 8;
    }
    if (graphicsMan->ScreenMax.y < p.y) {
        code |= 4;
    }
    if (p.w < 0.0f) {
        code ^= 0x2F;
    } else {
        if (graphicsMan->ScreenMin.z < p.z) {
            code |= 0x20;
        }
        if (p.z < graphicsMan->ScreenMax.z) {
            code |= 0x10;
        }
    }
    return code;
}

// Adds a sprite for each fog sphere of each volume (ported from DevvyDont's cPS2FogParticleMan_addFogInstance).
// Volumes 25000 or more away are skipped and fade out from 18000; spheres fade in from 500 to 2500. With
// clipCodes set, a sprite with both corners outside the same clip edge is dropped. Only the first mesh of the
// hierarchy is read, once per mesh, and miNumSphere is never checked against the 256 sprites.
void cPS2FogParticleMan::addFogInstance(const tParticleInstanceRecord** volumes, int count, GMClipCodes clipCodes)
{
    cPS2GraphicsMan* graphicsMan = static_cast<cPS2GraphicsMan*>(GrMan);
    if (graphicsMan->NetMatrixValid == 0) {
        graphicsMan->ComputeNetMatrix();
    }
    for (int i = 0; i < count; i++) {
        const tParticleInstanceRecord* volume = volumes[i];
        t4Vector viewCentre = graphicsMan->ScreenNetMatrix * t4Vector((volume->m_fvMin + volume->m_fvMax) * 0.5f, 1.0f);
        float centreDepth = (int)viewCentre.w;
        if (centreDepth >= 25000.0f) {
            continue;
        }
        float fade;
        if (centreDepth < 18000.0f) {
            fade = 1.0f;
        } else {
            fade = (25000.0f - centreDepth) * 0.000142857141f;
        }
        t4Matrix modelView = *reinterpret_cast<const t4Matrix*>(volume->m_fmTransform) * graphicsMan->ScreenNetMatrix;
        tParticleModelRecord* model = volume->m_pModel;
        tParticleMeshHeirarchyRecord* heirarchy = model->m_ParticleMeshHeirarchy.m_pMeshHeirarchy;
        for (int j = 0; j < model->m_iNumParticleMeshes; j++) {
            tParticleMeshRecord* mesh = heirarchy->m_ParticleMesh.m_pParticleMesh;
            if (mesh != 0 && mesh->m_iNumParticleVolumes != 0) {
                tParticleVolumeRecord* sphere = mesh->m_ParticleVolumes.m_pVolume;
                for (int k = 0; k < mesh->m_iNumParticleVolumes; k++, sphere++) {
                    t4Vector viewPos = modelView * t4Vector(sphere->m_fvPos.x, sphere->m_fvPos.y, sphere->m_fvPos.z, 1.0f);
                    int depth = (int)viewPos.w;
                    if (depth > 0) {
                        float fd = depth;
                        float nearFade;
                        if (fd <= 500.0f) {
                            nearFade = 0.0f;
                        } else if (fd < cfm_sav::Render_Fog_kFogFadeOutDistBegin) {
                            nearFade = (fd - 500.0f) * 0.00050008314f;
                        } else {
                            nearFade = 1.0f;
                        }
                        float alpha = fade * nearFade;
                        if (alpha != 0.0f) {
                            if (miNumSphere >= kMaxSprites) { // PORT: see mSortKey
                                return;
                            }
                            viewPos.w = 1.0f / viewPos.w;
                            unsigned short id = miNumSphere;
                            mSortKey[id].mIdx = id;
                            mSortKey[id].miZ = depth;
                            viewPos.x *= viewPos.w;
                            viewPos.y *= viewPos.w;
                            float size = sphere->m_fRadius * viewPos.w;
                            t4Vector offset(graphicsMan->ScreenMatrix.Matrix.M[0][0] * size,
                                            graphicsMan->ScreenMatrix.Matrix.M[1][1] * size, 0.0f, 0.0f);
                            Unknown010[miNumSphere].TopLeft = viewPos - offset;
                            Unknown010[miNumSphere].BottomRight = viewPos + offset;
                            if (clipCodes != GM_CLIPCODE_INSIDE) {
                                if (fogOutCode(graphicsMan, Unknown010[miNumSphere].TopLeft) &
                                    fogOutCode(graphicsMan, Unknown010[miNumSphere].BottomRight)) {
                                    continue;
                                }
                            }
                            Unknown010[miNumSphere].Colour[0] = alpha * 128.0f;
                            Unknown010[miNumSphere].Colour[1] = sphere->m_fvRGB.x * 128.0f;
                            Unknown010[miNumSphere].Colour[2] = sphere->m_fvRGB.y * 128.0f;
                            Unknown010[miNumSphere].Colour[3] = sphere->m_fvRGB.z * 128.0f;
                            miNumSphere++;
                        }
                    }
                }
            }
        }
    }
}

// Draws the sorted fog sprites (PSP name, slot 3): one GS packet per batch of sprites that fits the scratchpad
// buffer, each sprite a textured SPRITE pair (ST, RGBAQ and XYZ2 per corner), queued with the current draw state.
// PORT: the native renderer's GS sprite (port/game/graphics_man.cpp).
void portDrawGSSprite(cPS2GraphicsMan* gm, float x0, float y0, float x1, float y1, float z, float s0, float t0, float s1,
                      float t1, const float rgba[4]);

void cPS2FogParticleMan::platformrender()
{
    // PORT: the same sprites, in sort order, queued natively instead of as GS packets built in the scratchpad: each
    // corner's ST is scaled by q and XYZ2 has x and y in 1/16 pixels and z times q, as the packets had them.
    {
        cPS2GraphicsMan* gm = static_cast<cPS2GraphicsMan*>(GrMan);
        for (int i = 0; i < miNumSphere; i++) {
            const tFogParticle* sprite = &Unknown010[mSortKey[i].mIdx];
            float q = sprite->TopLeft.w;
            float rgba[4] = {(float)(int)sprite->Colour[1], (float)(int)sprite->Colour[2], (float)(int)sprite->Colour[3],
                             (float)(int)sprite->Colour[0]};
            portDrawGSSprite(gm, (float)(int)sprite->TopLeft.x, (float)(int)sprite->TopLeft.y,
                             (float)(int)sprite->BottomRight.x, (float)(int)sprite->BottomRight.y,
                             (float)(int)(sprite->BottomRight.z * q), 0.0f, 0.0f, 1.0f, 1.0f, rgba);
        }
        return;
    }
}

} // namespace ssx::online::ssx3::game
