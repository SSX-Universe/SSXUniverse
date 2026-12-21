// Copied from SSX 3 (the decomp's src/render/renderToggles.cpp).
#include "common.h"
#include "render/rendertoggles.h"
#include "render/graphicsman.h"
#include "visualfx/boardtrailfx.h"

namespace ssx::online::ssx3::game {

// File name from the prototype builds' file list. cRenderToggles::update matches the PSP's step for step (the PS2 build
// has no cStatsMan::resetStats); the unit sits directly before render/screentint, as does its .sdata.

// The render toggles and board trail settings (PSP names), in retail .sdata order.
int cRenderToggles::m_AIUpdatesPerRender = 0;
int cRenderToggles::m_DisplayRenderStats = 0;
int cRenderToggles::m_ResetStats = 0;
int cRenderToggles::m_UseSmallTexture0 = 0;
int cRenderToggles::m_UseSmallTexture1 = 0;
int cRenderToggles::m_DisablePatches = 0;
int cRenderToggles::m_DisablePatchReflection = 0;
int cRenderToggles::m_DisablePatchShadow = 0;
int cRenderToggles::m_DisableSparkles = 0;
int cRenderToggles::m_DisableLineStrips = 0;
int cRenderToggles::m_DisableTriStrips = 0;
int cRenderToggles::m_DisableTransformStrips = 0;
int cRenderToggles::m_DisableMeshes = 0;
int cRenderToggles::m_DisableMeshReflection = 0;
int cRenderToggles::m_DisableStaticEmitters = 0;
int cRenderToggles::m_DisableDynamicEmitters = 0;
int cRenderToggles::m_DisableDynamicColourEmitters = 0;
int cRenderToggles::m_DisableSprites = 0;
int cRenderToggles::m_Disable3DSprites = 0;
int cRenderToggles::m_DisableTextureRects = 0;
int cRenderToggles::m_DisablePlayerStrips = 0;
int cRenderToggles::m_DisableShadows = 0;
int cRenderToggles::m_DisableBoardTrail = 0;
int cRenderToggles::m_DisableAIBoardTrail = 0;
int cRenderToggles::m_DisableVisibilityRects = 0;
int cRenderToggles::m_DisableSnowFall = 0;
int cRenderToggles::m_DisableBoardWake = 0;
int cRenderToggles::m_DisableSkyBox = 0;
int cRenderToggles::m_DisableCharacterSpecular = 0;
int cRenderToggles::m_DisableAIVisualFX = 0;
int cRenderToggles::m_DisableBoundingBoxes = 1;
int cRenderToggles::m_UseReflectionVector = 0;
int cRenderToggles::m_DisableHUD = 0;
int cRenderToggles::m_TestTunnel = 0;
float cRenderToggles::m_ParticleSizeScale = 500.0f;
int cRenderToggles::m_TestSurfaceTypes = 0;
int cRenderToggles::m_SoftwareDynamicParticleSystems = 0;
int cRenderToggles::m_TempInt = 0;
float cRenderToggles::m_Prog2x = 0.0f;
float cRenderToggles::m_Prog2y = 0.0f;
float cRenderToggles::m_Prog2z = 1.0f;
float cRenderToggles::m_Prog2w = 0.0f;
int cRenderToggles::m_DebugInfo = 0;
int cRenderToggles::m_DebugNISMemInfo = 0;
int cRenderToggles::m_DebugGameModeInfo = 0;
int cRenderToggles::m_ProfileIndividualFX = 0;
int cRenderToggles::m_ShowSurfaceTypes = 0;
int cBoardTrail::m_Enable = 1;
float cBoardTrail::m_InnerWidthScale = 5.0f;
float cBoardTrail::m_OuterWidthScale = 2.9f;
float cBoardTrail::m_HeightScale = 9.0f;
float cBoardTrail::m_Depth2HeightScale = 0.2f;
float cBoardTrail::m_PackedDepthScale = 5.0f;
float cBoardTrail::m_LooseDepthScale = 0.0f;
float cBoardTrail::m_PowderDepthScale = -20.0f;
float cBoardTrail::m_DeepPowderDepthScale = -40.0f;
float cBoardTrail::m_TopBiasFront = 0.0f;
float cBoardTrail::m_TopBiasBehind = 1000.0f;
float cBoardTrail::m_TopBiasClear = 1000.0f;
float cBoardTrail::m_InnerPositionJitter = 3.0f;
float cBoardTrail::m_BaseU = 0.375f;
float cBoardTrail::m_InnerU = 0.25f;
float cBoardTrail::m_OuterU = 0.0f;
float cBoardTrail::m_OuterNormalOffset = -0.5f;
float cBoardTrail::m_InnerNormalOffset = 0.0f;
float cBoardTrail::m_BaseNormalOffset = 0.25f;
int cBoardTrail::m_NumFadeSegments = 16;
int cBoardTrail::m_DrawFixupLayer = 1;
int cBoardTrail::m_UseSliceCaps = 0;
int cBoardTrail::m_Texture = 0;

void cRenderToggles::update()
{
    GrMan->SetAIUpdatesPerRender(m_AIUpdatesPerRender);
    if (m_ResetStats) {
        m_ResetStats = 0;
    }
}

} // namespace ssx::online::ssx3::game
