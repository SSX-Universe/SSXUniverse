// Copied from SSX 3 (the decomp's src/render/rendertoggles.h).
#ifndef RENDER_RENDERTOGGLES_H
#define RENDER_RENDERTOGGLES_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "common.h"
#include "render/visualeffect.h"

namespace ssx::online::ssx3::game {

// Debug-menu render switches (PSP names).
class cRenderToggles : public cVisualEffect {
public:
    // Static accessors, in member order (their out-of-line copies are in src/inline units).
    static int& AIUpdatesPerRender() { return m_AIUpdatesPerRender; }
    static int& DisplayRenderStats() { return m_DisplayRenderStats; }
    static int& ResetStats() { return m_ResetStats; }
    static int& UseSmallTexture0() { return m_UseSmallTexture0; } // named after the member like its siblings
    static int& UseSmallTexture1() { return m_UseSmallTexture1; } // named after the member like its siblings
    static int& DisablePatches() { return m_DisablePatches; }
    static int& DisablePatchReflection() { return m_DisablePatchReflection; } // named after the member like its siblings
    static int& DisablePatchShadow() { return m_DisablePatchShadow; } // named after the member like its siblings
    static int& DisableSparkles() { return m_DisableSparkles; } // named after the member like its siblings
    static int& DisableLineStrips() { return m_DisableLineStrips; }
    static int& DisableTriStrips() { return m_DisableTriStrips; }
    static int& DisableTransformStrips() { return m_DisableTransformStrips; } // named after the member like its siblings
    static int& DisableMeshes() { return m_DisableMeshes; }
    static int& DisableMeshReflection() { return m_DisableMeshReflection; } // named after the member like its siblings
    static int& DisableStaticEmitters() { return m_DisableStaticEmitters; }
    static int& DisableDynamicEmitters() { return m_DisableDynamicEmitters; }
    static int& DisableDynamicColourEmitters() { return m_DisableDynamicColourEmitters; }
    static int& DisableSprites() { return m_DisableSprites; }
    static int& Disable3DSprites() { return m_Disable3DSprites; }
    static int& DisableTextureRects() { return m_DisableTextureRects; } // named after the member like its siblings
    static int& DisablePlayerStrips() { return m_DisablePlayerStrips; }
    static int& DisableShadows() { return m_DisableShadows; } // named after the member like its siblings
    static int& DisableBoardTrail() { return m_DisableBoardTrail; }
    static int& DisableAIBoardTrail() { return m_DisableAIBoardTrail; } // named after the member like its siblings
    static int& DisableVisibilityRects() { return m_DisableVisibilityRects; } // named after the member like its siblings
    static int& DisableSnowFall() { return m_DisableSnowFall; }
    static int& DisableBoardWake() { return m_DisableBoardWake; }
    static int& DisableSkyBox() { return m_DisableSkyBox; }
    static int& DisableCharacterSpecular() { return m_DisableCharacterSpecular; } // named after the member like its siblings
    static int& DisableAIVisualFX() { return m_DisableAIVisualFX; }
    static int& DisableBoundingBoxes() { return m_DisableBoundingBoxes; }
    static int& UseReflectionVector() { return m_UseReflectionVector; } // named after the member like its siblings
    static int& DisableHUD() { return m_DisableHUD; }
    static int& TestTunnel() { return m_TestTunnel; } // named after the member like its siblings
    static float& ParticleSizeScale() { return m_ParticleSizeScale; } // named after the member like its siblings
    static int& TestSurfaceTypes() { return m_TestSurfaceTypes; }
    static int& SoftwareDynamicParticleSystems() { return m_SoftwareDynamicParticleSystems; } // named after the member like its siblings
    static int& TempInt() { return m_TempInt; } // named after the member like its siblings
    static float& Prog2x() { return m_Prog2x; } // named after the member like its siblings
    static float& Prog2y() { return m_Prog2y; } // named after the member like its siblings
    static float& Prog2z() { return m_Prog2z; } // named after the member like its siblings
    static float& Prog2w() { return m_Prog2w; } // named after the member like its siblings
    static int& DebugInfo() { return m_DebugInfo; }
    static int& DebugNISMemInfo() { return m_DebugNISMemInfo; }
    static int& DebugGameModeInfo() { return m_DebugGameModeInfo; }
    static int& ProfileIndividualFX() { return m_ProfileIndividualFX; }
    static int& ShowSurfaceTypes() { return m_ShowSurfaceTypes; } // named after the member like its siblings
    // Passes m_AIUpdatesPerRender to the graphics manager and clears m_ResetStats (the PS2 build has no stats reset).
    virtual void update();

    static int m_AIUpdatesPerRender;
    static int m_DisplayRenderStats;
    static int m_ResetStats;
    static int m_UseSmallTexture0;
    static int m_UseSmallTexture1;
    static int m_DisablePatches;
    static int m_DisablePatchReflection;
    static int m_DisablePatchShadow;
    static int m_DisableSparkles;
    static int m_DisableLineStrips;
    static int m_DisableTriStrips;
    static int m_DisableTransformStrips;
    static int m_DisableMeshes;
    static int m_DisableMeshReflection;
    static int m_DisableStaticEmitters;
    static int m_DisableDynamicEmitters;
    static int m_DisableDynamicColourEmitters;
    static int m_DisableSprites;
    static int m_Disable3DSprites;
    static int m_DisableTextureRects;
    static int m_DisablePlayerStrips;
    static int m_DisableShadows;
    static int m_DisableBoardTrail;
    static int m_DisableAIBoardTrail;
    static int m_DisableVisibilityRects;
    static int m_DisableSnowFall;
    static int m_DisableBoardWake;
    static int m_DisableSkyBox;
    static int m_DisableCharacterSpecular;
    static int m_DisableAIVisualFX;
    static int m_DisableBoundingBoxes;
    static int m_UseReflectionVector;
    static int m_DisableHUD;
    static int m_TestTunnel;
    static float m_ParticleSizeScale;
    static int m_TestSurfaceTypes;
    static int m_SoftwareDynamicParticleSystems;
    static int m_TempInt;
    static float m_Prog2x;
    static float m_Prog2y;
    static float m_Prog2z;
    static float m_Prog2w;
    static int m_DebugInfo;
    static int m_DebugNISMemInfo;
    static int m_DebugGameModeInfo;
    static int m_ProfileIndividualFX;
    static int m_ShowSurfaceTypes;
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_RENDERTOGGLES_H */
