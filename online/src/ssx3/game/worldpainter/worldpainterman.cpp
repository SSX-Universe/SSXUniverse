// Copied from SSX 3 (the decomp's src/worldpainter/worldpainterman.cpp).
#include "common.h"
#include "outside.h"
#include "ai/rider.h"
#include "ai/player.h"
#include "world/world.h"
#include "visualfx/renderstateman.h"
#include "worldpainter/worldpainterman.h"
#include "worldpainter/worldpainterlayer.h"
#include "worldpainter/quadtree.h"
#include "bx/bxstring.h"
#include "render/graphicsman.h"
#include "worldpainter/worldpainterquery.h"

namespace ssx::online::ssx3::game {

unsigned int cWorldPainterMan::m_iCurrSection = 0;
// This unit's .sdata string literals (global char arrays in retail; decompiled code refers to some by their D_
// names, so they stay defined).
char D_004A3868[] = "WPFile";
char D_004A3870[] = "|";
char D_004A3878[] = ".swp";

bool operator!=(const tWPNameField& a, const tWPNameField& b)
{
    return a.m_resolved.m_nameId != b.m_resolved.m_nameId || a.m_resolved.m_resolvedTag != b.m_resolved.m_resolvedTag;
}

cWorldPainterMan::cWorldPainterMan()
{
    m_pCache = 0;
}

cWorldPainterMan::~cWorldPainterMan()
{
    delete[] m_pCache;
}

void cWorldPainterMan::init(int numSections)
{
    delete[] m_pCache;
    m_uiNumSections = numSections;
    cWorldPainterSection*& cache = m_pCache;
    cache = new cWorldPainterSection[numSections];
}

void cWorldPainterMan::update()
{
    for (unsigned int i = 0; i < m_uiNumSections; i++) {
        m_pCache[i].update();
    }
}

void cWorldPainterMan::load(unsigned int section, tWPHeader* header)
{
    m_pCache[section].load(section, header);
}

cWorldPainterSection::cWorldPainterSection()
{
    m_iAsyncHandle = -1;
    m_pWPHeader = 0;
    m_iState = 0;
    m_iStreamed = 0;
}

cWorldPainterSection::~cWorldPainterSection()
{
    if (m_pWPHeader != 0 && m_iStreamed == 0) {
        delete[] m_pWPHeader;
    }
}

// Once the section's file has loaded, takes it over, unpacking it if it is packed.
void cWorldPainterSection::update()
{
    // ONLINE: a section's data comes only with the world's stream (load(section, header)), never from its own file.
}

// Takes data that is already in memory; the section does not own it.
void cWorldPainterSection::load(unsigned int section, tWPHeader* header)
{
    m_iStreamed = 1;
    m_iState = 2;
    m_pWPHeader = header;
    resolve();
}

// Frees the section's data (streamed data is not owned here).
void cWorldPainterSection::unload()
{
    if (m_pWPHeader != 0) {
        if (m_iStreamed == 0) {
            delete[] m_pWPHeader;
        }
        m_pWPHeader = 0;
    }
    m_iState = 0;
}

// Throws away data of the wrong version, then turns the layer offsets (from the header) into pointers.
void cWorldPainterSection::resolve()
{
    if (m_pWPHeader != 0 && m_pWPHeader->m_iVersion != 16) {
        if (m_iStreamed == 0) {
            delete[] m_pWPHeader;
        }
        m_pWPHeader = 0;
    }
    if (m_pWPHeader == 0) {
        m_iState = 3;
        return;
    }
    ps2::ptr32<cWorldPainterLayer>* layer = getWPLayers(); // PORT: ptr32 entries
    for (int i = 0; i < getNumWPLayers(); i++, layer++) {
        if (ps2_ptr_cast<int>(*layer) == -1) {
            *layer = static_cast<cWorldPainterLayer*>(0); // PORT: ptr32
        } else {
            *layer = reinterpret_cast<cWorldPainterLayer*>(reinterpret_cast<char*>(m_pWPHeader) + ps2_ptr_cast<int>(*layer));
            (*layer)->resolve();
        }
    }
    m_iState = 3;
}

#define WP_MIN(a, b) ((a) < (b) ? (a) : (b))
#define WP_MAX(a, b) ((a) > (b) ? (a) : (b))

#undef WP_MIN
#undef WP_MAX

// A variadic stub (retail has its debug printing compiled out) that returns its format string.
const char* func_002BBBF8(const char* format, ...)
{
    return format;
}

// A static initialiser that GCC builds from worldpainterquery.h's and cfm_sav.h's statics, in that order. Its
// symbol gets this name through config/static_inits.txt; its $I stub func_002BC4E0 is another _Unknown file.

} // namespace ssx::online::ssx3::game
