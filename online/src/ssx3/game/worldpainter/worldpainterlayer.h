// Copied from SSX 3 (the decomp's src/worldpainter/worldpainterlayer.h).
#ifndef WORLDPAINTER_WORLDPAINTERLAYER_H
#define WORLDPAINTER_WORLDPAINTERLAYER_H

#include "common.h"

namespace ssx::online::ssx3::game {

class cQuadTree;
struct tWPData;

// Which painted layer and region id a query is about. Size 0x4 (names from the PSP build).
struct tWorldPainterRegionType {
    tWorldPainterRegionType() {}
    tWorldPainterRegionType(int layer, int id)
    {
        m_layer = layer;
        m_id = id;
    }

    unsigned int m_layer : 8;
    unsigned int m_id : 24;
};

// One painted region (names from the PSP build). Size 0x8.
struct tWPRegion {
    /* 0x0 */ int m_iRegionType;
    /* 0x4 */ ps2::ptr32<void> Unknown4; // saved as an offset from the layer, -1 for none; PORT: ptr32 (file record)
    const tWPData* getData() const { return reinterpret_cast<const tWPData*>(Unknown4.get()); } // no source name
};

// A layer of the world painter: a quad tree whose leaves hold region indices. Size 0xC. Only the members used
// by decompiled code are declared.
class cWorldPainterLayer {
public:
    // The region index at a position, or -1 for none.
    void resolve();
    int getQuadTreeContents(float x, float y) const;
    tWPRegion* getRegion(int index) { return &m_pRegions[index]; }

    // PORT: ptr32s (the layer is read in place from the world painter file).
    /* 0x0 */ ps2::ptr32<cQuadTree> m_pQuadTree;
    /* 0x4 */ int m_iNumRegions;
    /* 0x8 */ ps2::ptr32<tWPRegion> m_pRegions;
};
static_assert(sizeof(tWPRegion) == 0x8, "a world painter file record");
static_assert(sizeof(cWorldPainterLayer) == 0xC, "a world painter file record");

} // namespace ssx::online::ssx3::game

#endif /* WORLDPAINTER_WORLDPAINTERLAYER_H */
