// Copied from SSX 3 (the decomp's src/object/railmannode.h).
#ifndef OBJECT_RAILMANNODE_H
#define OBJECT_RAILMANNODE_H

#include "common.h"
#include "object/objnode.h"
#include "wscript/wscriptman.h"
#include <vector>

namespace ssx::online::ssx3::game {

// One rail the rail manager tracks (PSP layout). Size 0x4.
struct tRailInfo {
    tRailInfo() { RailRID.m_ID = 0xFFFFFFFF; }

    /* 0x0 */ tResourceID RailRID;
};

// Keeps the rails of the loaded sections (PSP layout, 4 bytes later on the PS2 because of cSortObjNode).
// Only what decompiled code uses is declared.
class cRailManNode : public cSortObjNode {
public:
    cRailManNode(const int id);
    virtual ~cRailManNode();
    virtual unsigned int getSectionId();
    void enableRail(int index);
    void disableRail(int index);
    static void addRail(tResourceID railRID, int enable);
    static void unloadSection(unsigned int sectionId);

    /* 0x18 */ std::vector<tRailInfo> RailInfo; // ONLINE: grows past retail's 128, for as many sections as are loaded

    static cRailManNode* ActiveNode;
};

// Inline bodies (their out-of-line copies are in inline/railmannode_361D78).
inline unsigned int cRailManNode::getSectionId()
{
    return 0xFFFFFFFF;
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_RAILMANNODE_H */
