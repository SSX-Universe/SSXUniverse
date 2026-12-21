// Copied from SSX 3 (the decomp's src/worldpainter/worldpainterman.h).
#ifndef WORLDPAINTER_WORLDPAINTERMAN_H
#define WORLDPAINTER_WORLDPAINTERMAN_H

#include "common.h"

namespace ssx::online::ssx3::game {

class cBXString;
class cWorldPainterQuery;
class cWorldPainterLayer;
struct tWorldPainterRegionType;

// The head of a section's world painter data. Size 0x8.
struct tWPHeader {
    /* 0x0 */ int m_iVersion;
    /* 0x4 */ int m_iNumLayers;
};

// One section's world painter data. Size 0xC.
class cWorldPainterSection {
public:
    cWorldPainterSection();
    ~cWorldPainterSection();
    void unload();
    void update();
    void load(unsigned int section, tWPHeader* header); // descriptive name
    // Unnamed (see docs/unnamed_symbols.md): starts loading the section's data from the file called name.
    void load(const cBXString& name); // descriptive name
    void resolve();
    // PORT: the table after the header holds 4-byte pointers (ps2::ptr32).
    ps2::ptr32<cWorldPainterLayer>* getWPLayers() { return reinterpret_cast<ps2::ptr32<cWorldPainterLayer>*>(m_pWPHeader + 1); }
    int getNumWPLayers() const { return m_pWPHeader->m_iNumLayers; }
    cWorldPainterLayer* getWPLayer(int layer) { return getWPLayers()[layer]; }
    // Whether the section's data is resolved and has any layers.
    bool hasLayerData() const { return m_iState == 3 && m_pWPHeader && getNumWPLayers() > 0; }

    /* 0x0 */ short m_iState;
    /* 0x2 */ short m_iStreamed;
    /* 0x4 */ int m_iAsyncHandle;
    /* 0x8 */ tWPHeader* m_pWPHeader;
};

class cQuadTree;
union tQuadTreeNode;

// Only the members used by decompiled code are declared.
class cWorldPainterMan {
public:
    cWorldPainterMan();
    ~cWorldPainterMan();
    void init(int numSections);
    void update();
    // Unnamed (see docs/unnamed_symbols.md): loads a section's data from the file called name.
    void loadSection(unsigned int section, const cBXString& name); // descriptive name
    void load(unsigned int section, tWPHeader* header);
    // PSP name (the same calls as the PSP render(void)): draws the world painter debug view (cWorldPainterManRender
    // calls it).
    void render();
    // Draws the outline of every leaf under node (PSP name; render calls it on each tree's root): branches
    // split the square from lo to hi into four, leaves are drawn as a line strip at the first player's height.
    void render(cQuadTree* tree, const tQuadTreeNode* node, struct tBxVertex* verts, t4Vector& lo, t4Vector& hi);
    static void reset();
    cWorldPainterQuery* getQuery(const tWorldPainterRegionType& regionType);
    bool hasLayerData(unsigned int section) const { return m_pCache[section].hasLayerData(); }
    cWorldPainterSection* getWPSection(int section) { return &m_pCache[section]; }
    static unsigned int getCurrSection() { return m_iCurrSection; }

    static unsigned int m_iCurrSection;

    /* 0x0 */ unsigned int m_uiNumSections;
    /* 0x4 */ cWorldPainterSection* m_pCache;
};

} // namespace ssx::online::ssx3::game

#endif /* WORLDPAINTER_WORLDPAINTERMAN_H */
