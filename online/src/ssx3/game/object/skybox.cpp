// Copied from SSX 3 (the decomp's src/object/skybox.cpp).
#include "common.h"
#include "object/skybox.h"
#include "util/objectinterface.h"
#include "world/world.h"
#include "world/worldcache.h"
#include "object/instancenode.h"
#include "render/graphicsman.h"
#include "render/rendertoggles.h"

namespace ssx::online::ssx3::game {

cSkyBox::cSkyBox()
{
    m_iSectionID = -1;
    m_pInstanceSky = 0;
}

cSkyBox::~cSkyBox()
{
}

// Draws the sky model centred on the camera.
void cSkyBox::render()
{
    if (cRenderToggles::m_DisableSkyBox == 0) {
        cGraphicsMan* graphics = GrMan;
        if (m_pInstanceSky) {
            t4Matrix transform;
            transform = t4Matrix::Identity;
            t4Vector position = cObjectInterface::getCameraPosition(cObjectInterface::getCurrentCameraNum());
            transform.Rows.Offset = position;
            graphics->PushDrawState();
            int layer = graphics->CurrentDrawState()->getDrawLayer();
            graphics->SetDrawLayer(0);
            graphics->SetTextureClamp(3);
            graphics->SetDepthMask(1);
            graphics->SetPixelTest(2, 0, 0x14);
            if (m_pInstanceSky) {
                m_pInstanceSky->m_iFlags = (m_pInstanceSky->m_iFlags & ~2u) | 4;
                graphics->RenderModel(
                    m_pInstanceSky,
                    ps2_ptr_cast<const tMaterialBlockRecord*>(m_pInstanceSky->m_pModel->m_MaterialBlock),
                    transform, 1.0f, 0, 0, 0x5420);
            }
            graphics->PopDrawState();
            graphics->SetDrawLayer(layer);
        }
    }
}

// The section's sky is its first instance; a negative section clears it.
void cSkyBox::setSection(int sectionId)
{
    m_iSectionID = sectionId;
    if (sectionId < 0) {
        reset();
        return;
    }
    cWorld* world = cObjectInterface::getWorld();
    if (world->getNumInstances(sectionId) > 0) {
        tResourceID id;
        id.m_ID = 0;
        id.m_Section = sectionId;
        m_pInstanceSky = world->getInstanceResource(id);
    }
}

void cSkyBox::reset()
{
    m_pInstanceSky = 0;
    m_iSectionID = -1;
}

} // namespace ssx::online::ssx3::game
