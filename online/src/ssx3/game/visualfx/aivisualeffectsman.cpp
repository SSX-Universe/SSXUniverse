// Copied from SSX 3 (the decomp's src/visualfx/aivisualeffectsman.cpp).
#include "common.h"
#include "visualfx/aivisualeffectsman.h"
#include "visualfx/avalanche.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

cAIVisualEffectsMan* aivisualEffectsMan()
{
    return gAIVisualEffectsMan;
}

cAIVisualEffectsMan::cAIVisualEffectsMan()
{
    m_Avalanche = 0;
    gAIVisualEffectsMan = this;
}

// Empty in retail (cVisualEffectsMan has its own commonUpdate).
void cAIVisualEffectsMan::commonUpdate(eRenderStateQueryId id) {}

cAIVisualEffectsMan* cAIVisualEffectsMan::construct()
{
    return new cPS2AIVisualEffectsMan;
}

cPS2AIVisualEffectsMan::cPS2AIVisualEffectsMan()
{
    m_Avalanche = new cAvalanche;
}

cPS2AIVisualEffectsMan::~cPS2AIVisualEffectsMan()
{
    delete m_Avalanche;
}

void cPS2AIVisualEffectsMan::update()
{
    m_Avalanche->update();
}

void cPS2AIVisualEffectsMan::render()
{
    m_Avalanche->render();
}

} // namespace ssx::online::ssx3::game
