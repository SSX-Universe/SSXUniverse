// Copied from SSX 3 (the decomp's src/render/shadow.h).
#ifndef RENDER_SHADOW_H
#define RENDER_SHADOW_H

#include "common.h"
#include "render/visualeffect.h"

namespace ssx::online::ssx3::game {

// The rider shadows. Only the settings used by decompiled code are declared (PSP names).
class cShadow : public cVisualEffect {
public:
    virtual ~cShadow() {} // PSP name; out-of-line copy in inline/shadow_2F8280
    static int m_Enable;
    static int m_ShowShadowPolys;
    static float m_ShadowDirX;
    static float m_ShadowDirY;
    static float m_ShadowDirZ;
    static float m_Length;
    static float m_Intensity;
    static float m_StartUV;
    static float m_EndUV;
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_SHADOW_H */
