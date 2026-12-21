// Copied from SSX 3 (the decomp's src/visualfx/aivisualeffectsman.h).
#ifndef VISUALFX_AIVISUALEFFECTSMAN_H
#define VISUALFX_AIVISUALEFFECTSMAN_H

#include "common.h"
#include "render/graphicsman.h"

namespace ssx::online::ssx3::game {

// Effects driven by the AI. The vtable pointer follows one word of data; only the virtual slots used by
// decompiled code are named.
class cAvalanche;

class cAIVisualEffectsMan {
public:
    cAIVisualEffectsMan();
    void commonUpdate(eRenderStateQueryId id); // PSP name; empty in retail
    static cAIVisualEffectsMan* construct();
    virtual ~cAIVisualEffectsMan() {} // out-of-line copy in inline/aivisualeffectsman_2F8340
    virtual void update() = 0;
    virtual void render() = 0;

    /* 0x0 */ cAvalanche* m_Avalanche;
    // vtable pointer at 0x4
};

// The AI visual effects manager (PSP name).
extern cAIVisualEffectsMan* gAIVisualEffectsMan;
// Returns gAIVisualEffectsMan. Descriptive name, after the PSP's SSXStatsMan(), which returns gSSXStatsMan.
cAIVisualEffectsMan* aivisualEffectsMan();

// The PS2 implementation. Size 0x8.
class cPS2AIVisualEffectsMan : public cAIVisualEffectsMan {
public:
    cPS2AIVisualEffectsMan();
    virtual ~cPS2AIVisualEffectsMan();
    virtual void update();
    virtual void render();
};

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_AIVISUALEFFECTSMAN_H */
