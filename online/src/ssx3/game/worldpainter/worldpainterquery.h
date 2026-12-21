// Copied from SSX 3 (the decomp's src/worldpainter/worldpainterquery.h).
#ifndef WORLDPAINTER_WORLDPAINTERQUERY_H
#define WORLDPAINTER_WORLDPAINTERQUERY_H

#include "common.h"
#include "worldpainter/worldpainterlayer.h"
#include "visualfx/renderstateman.h"

namespace ssx::online::ssx3::game {

// The null name field and the region types that every unit including this header gets its own copy of
// (file statics, set up by the unit's static initialiser; PSP names). Only the -DSKIP_ASM objects
// define them. A unit's initialiser sets them up in include order: before cfm_sav.h's colours if this
// header comes first, after them otherwise.
static tWPNameField kNullNameField;

static tWorldPainterRegionType kWPR_MusicTrigger(0, 0);
static tWorldPainterRegionType kWPR_Mix(1, 1);
static tWorldPainterRegionType kWPR_Ambience(2, 2);
static tWorldPainterRegionType kWPR_Speech(3, 3);
static tWorldPainterRegionType kWPR_Camera(4, 4);
static tWorldPainterRegionType kWPR_Fog(5, 5);
static tWorldPainterRegionType kWPR_LightGlow(6, 6);
static tWorldPainterRegionType kWPR_ScreenTint(7, 7);
static tWorldPainterRegionType kWPR_SkyBox(8, 8);
static tWorldPainterRegionType kWPR_Sun(9, 9);
static tWorldPainterRegionType kWPR_Surface(10, 10);
static tWorldPainterRegionType kWPR_Lighting(11, 11);
static tWorldPainterRegionType kWPR_Weather(12, 12);
static tWorldPainterRegionType kWPR_Danger(13, 13);

// A query of the world painter's regions; all queries are kept in a list. Size 0x18. Only the members used by
// decompiled code are declared.
class cWorldPainterQuery : public tWorldPainterQuery {
public:
    cWorldPainterQuery(tWorldPainterRegionType regionType);
    virtual ~cWorldPainterQuery();
    // The region data at a position (a tWPInGameData subclass for the query type).
    virtual tWPInGameData* queryPosition(float x, float y, float travelDistance);
    static void reset();
    tWPRegion* lookupRegion(cWorldPainterLayer* layer, float x, float y);

    /* 0x08 */ float m_x; // the last position queried
    /* 0x0C */ float m_y;
    /* 0x10 */ tWorldPainterRegionType m_regionType;
    /* 0x14 */ cWorldPainterQuery* m_next;

    static cWorldPainterQuery* m_queryListStart;
};

} // namespace ssx::online::ssx3::game

#endif /* WORLDPAINTER_WORLDPAINTERQUERY_H */
