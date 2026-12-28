// Copied from SSX 3 (the decomp's src/world/worldview.h).
#ifndef WORLD_WORLDVIEW_H
#define WORLD_WORLDVIEW_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

struct tBxSection;

// The header of the world's stream data; the sections follow it at 0x50. Size 0x50, same as the PSP build.
struct tStreamDataHeader {
    /* 0x00 */ char m_cCookie[4];
    /* 0x04 */ unsigned int m_uiCheckSum;
    /* 0x08 */ unsigned int m_uiNumSections;
    /* 0x0C */ unsigned int m_uiNumBSPNodes;
    /* 0x10 */ unsigned int m_uiNumBSPHulls;
    /* 0x14 */ ps2::ptr32<tBxSection> m_pSection; // descriptive name; PORT: ptr32 (file record)
    /* 0x18 */ short m_iTable[28]; // the number of resources of each eBxStreamDataType (kBxStreamData_Num)
};

// Size 0x8.
class cWorldCache;
struct tBxBSPHull;

// A node of a section's BSP tree. Size 0x60, same as the PSP build. The links are file indices until
// cWorldView::init turns them into pointers (the PSP debug info leaves them unnamed).
struct tBxBSPNode {
    /* 0x00 */ t4Vector m_v4BoxMin;
    /* 0x10 */ t4Vector m_v4BoxMax;
    /* 0x20 */ t4Vector m_v4SplitPlaneIn;
    /* 0x30 */ t4Vector m_v4SplitPlaneOut;
    /* 0x40 */ t4Vector m_v4SplitPlane;
    // PORT: ptr32s, so that the node keeps its file layout.
    /* 0x50 */ ps2::ptr32<tBxBSPNode> m_pFront;
    /* 0x54 */ ps2::ptr32<tBxBSPNode> m_pBack;
    /* 0x58 */ ps2::ptr32<tBxBSPHull> m_pHull;
    /* 0x5C */ unsigned int pad;
};

struct tSectionState {
    /* 0x0 */ int state; // cWorldView::eSectionState
    /* 0x4 */ float priority;
};

// Same layout as the PSP build so far. Only the members used by decompiled code are declared.
enum eStreamFocusID {
    kStreamFocus_Unknown = -1,
    kStreamFocus_0 = 0,
    kStreamFocus_1 = 1,
    kStreamFocus_2 = 2, // ONLINE: four views
    kStreamFocus_3 = 3,
    kStreamFocus_Num = 4,
};

// One stream focus: where the world is loaded around. Size 0x50 (bool is 4 bytes on PS2).
struct tStreamFocusInfo {
    tStreamFocusInfo() {}

    /* 0x00 */ bool m_bActive;
    /* 0x04 */ bool m_bFocusUpdate;
    /* 0x08 */ int m_iFocusTick;
    /* 0x10 */ t4Vector m_v4LoadPos;
    /* 0x20 */ tBoundBox m_FocusBox;
    /* 0x40 */ float m_fLoadRadius;
    /* 0x44 */ float m_fSafeRadius;
    /* 0x48 */ float m_fSafeTestRadius;
};

// One world section's header in the stream data. Size 0x58.
struct tBxSection {
    /* 0x00 */ char m_sSectionName[16];
    /* 0x10 */ int m_iNumNodes; // tBxBSPHeader m_BSP
    /* 0x14 */ int m_iNumHulls;
    /* 0x18 */ int m_iGlobalHull;
    /* 0x1C */ ps2::ptr32<tBxBSPNode> m_pRootNode; // unnamed in the PSP debug info; PORT: ptr32 (file record)
    /* 0x20 */ short m_iTable[28];
};

// PORT: the stream data's records keep their PS2 sizes (they are read in place from the .sdb).
static_assert(sizeof(tStreamDataHeader) == 0x50, "a stream data record");
static_assert(sizeof(tBxSection) == 0x58, "a stream data record");
static_assert(sizeof(tBxBSPNode) == 0x60, "a stream data record");

class cWorldView {
public:
    enum eSectionState {
        kSection_Empty = 0,
        kSection_LoadQueue = 1,
        kSection_Loading = 2,
        kSection_UnLoadQueue = 3,
        kSection_UnLoading = 4,
        kSection_Loaded = 5,
        kSection_Active = 6,
    };

    bool deactivateSection(unsigned int section);
    const tBoundBox* getWorldBoundBox();
    bool isBoxValid(const tBoundBox& box);
    void recursiveIsValid(tBxBSPNode* node, const tBoundBox& box, bool& valid);
    float getDistanceToBox(const t4Vector& point, const t4Vector& min, const t4Vector& max);
    void recursiveFlushPages(tBxBSPNode* node);
    void recursiveIsEmptyPages(tBxBSPNode* node, bool& isEmpty);
    bool init(tStreamDataHeader* pHeader, cWorldCache* pWorldCache);
    void reset();
    void setFocus(eStreamFocusID id, const t4Vector& pos, float radius);
    void update();
    bool loadSection(unsigned int section, float priority);
    bool unloadSection(unsigned int section);
    bool isSectionLoaded(unsigned int section);
    bool isSectionIDActive(unsigned int section) const { return mp_SectionState[section].state == kSection_Active; }
    unsigned int getNumHull() const;
    const tBxBSPHull* getHull(unsigned int index) const;
    const char* getSectionName(unsigned int id);
    cWorldView();
    ~cWorldView();
    void purge();
    bool isSectionUnLoaded(unsigned int section);
    bool activateSection(unsigned int section);
    unsigned int getNumSections();
    void refreshStreamFocus(eStreamFocusID id);
    void recursiveTreeFocus(tBxBSPNode* node, eStreamFocusID id, const bool active);
    bool getFocus(eStreamFocusID id, t4Vector& pos, float& radius);
    bool getTestFocus(eStreamFocusID id, t4Vector& pos, float& radius);

    /* 0x00 */ cWorldCache* mp_WorldCache;
    /* 0x04 */ tStreamDataHeader* mp_Hdr;
    /* 0x08 */ tBxSection* mp_Section;
    /* 0x0C */ tBxBSPNode* mp_Nodes;
    /* 0x10 */ tBxBSPHull* mp_Hulls;
    /* 0x014 */ tSectionState mp_SectionState[64];
    /* 0x214 */ char Unknown214[0xC];
    /* 0x220 */ tBoundBox m_WorldBoundBox;
    /* 0x240 */ tStreamFocusInfo m_StreamFocus[kStreamFocus_Num];
    /* 0x2E0 */ unsigned int m_uiNumSectionsLoaded;
    /* 0x2E4 */ unsigned int m_uiNumSectionsActive;
    /* 0x2E8 */ char Unknown2E8[0x8]; // size of the class is 0x2F0 (the next member of cWorldCache is at 0x300)
};

} // namespace ssx::online::ssx3::game

#endif /* WORLD_WORLDVIEW_H */
