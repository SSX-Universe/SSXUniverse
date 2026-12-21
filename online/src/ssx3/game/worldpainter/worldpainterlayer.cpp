// Copied from SSX 3 (the decomp's src/worldpainter/worldpainterlayer.cpp).
#include "common.h"
#include "visualfx/renderstateman.h"
#include "outside.h"
#include "worldpainter/worldpainterman.h"
#include "worldpainter/worldpainterlayer.h"
#include "worldpainter/quadtree.h"
#include "bx/bxstring.h"
#include "worldpainter/worldpainterquery.h"

namespace ssx::online::ssx3::game {

// Turns the saved offsets (from the layer) into pointers.
void cWorldPainterLayer::resolve()
{
    m_pQuadTree = reinterpret_cast<cQuadTree*>(reinterpret_cast<char*>(this) + ps2_ptr_cast<int>(m_pQuadTree));
    m_pQuadTree->resolve();
    m_pRegions = reinterpret_cast<tWPRegion*>(reinterpret_cast<char*>(this) + ps2_ptr_cast<int>(m_pRegions));
    tWPRegion* region = m_pRegions;
    for (int i = 0; i < m_iNumRegions; i++, region++) {
        if (ps2_ptr_cast<int>(region->Unknown4) != -1) {
            region->Unknown4 = reinterpret_cast<char*>(this) + ps2_ptr_cast<int>(region->Unknown4);
        } else {
            region->Unknown4 = static_cast<void*>(0); // PORT: ptr32
        }
    }
}

int cWorldPainterLayer::getQuadTreeContents(float x, float y) const
{
    return m_pQuadTree->getLeaf(x, y)->getKey();
}

// The static initialiser, which GCC builds from worldpainterquery.h's statics. Its symbol and its $I stub
// (func_002BB0E0) get these names through config/static_inits.txt.

} // namespace ssx::online::ssx3::game
