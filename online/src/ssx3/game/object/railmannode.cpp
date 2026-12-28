// Copied from SSX 3 (the decomp's src/object/railmannode.cpp).
#include "common.h"
#include "object/railmannode.h"
#include "outside.h"
#include "util/objectinterface.h"
#include "world/worldcache.h"
#include "object/spline3d.h"
#include "intersect/bxnash.h"

namespace ssx::online::ssx3::game {

cRailManNode::cRailManNode(const int id) : cSortObjNode(id, ATYPE_RAILMAN)
{
    ActiveNode = this;
    RailInfo.resize(128);
}

// Restores the tracked rails and disables each of them again.
// Enables every tracked rail again.
cRailManNode::~cRailManNode()
{
    for (int i = 0; i < (int)RailInfo.size(); i++) {
        if (RailInfo[i].RailRID.m_ID != 0xFFFFFFFF) {
            enableRail(i);
        }
    }
    ActiveNode = 0;
}

// Calls enableRail on every tracked rail of the section.
void cRailManNode::unloadSection(unsigned int sectionId)
{
    if (ActiveNode) {
        for (int i = 0; i < (int)ActiveNode->RailInfo.size(); i++) {
            if (ActiveNode->RailInfo[i].RailRID != tResourceID::Invalid()) {
                if (ActiveNode->RailInfo[i].RailRID.m_Section == sectionId) {
                    ActiveNode->enableRail(i);
                }
            }
        }
    }
}

// Takes every segment of the rail out of the collision tree.
void cRailManNode::disableRail(int index)
{
    tResourceID railRID = RailInfo[index].RailRID;
    tSplineRecord* spline = cObjectInterface::getWorld()->getSplineResource(railRID);
    cSplineSegment* segment = spline->mpStartSegment;
    for (int i = 0; i < spline->mNumSegments; i++) {
        tBoundBox box;
        box.MinPoint.x = segment->mBoxMin.x;
        box.MinPoint.y = segment->mBoxMin.y;
        box.MinPoint.z = segment->mBoxMin.z;
        box.MinPoint.w = 1.0f;
        box.MaxPoint.x = segment->mBoxMax.x;
        box.MaxPoint.y = segment->mBoxMax.y;
        box.MaxPoint.z = segment->mBoxMax.z;
        box.MaxPoint.w = 1.0f;
        cObjectInterface::getNash()->remnode(nash::kNodeType2, reinterpret_cast<nash::Node*>(segment), box);
        segment = segment->mpNext;
    }
}

// Puts every segment of the rail back into the collision tree and stops tracking it.
void cRailManNode::enableRail(int index)
{
    tResourceID railRID = RailInfo[index].RailRID;
    tSplineRecord* spline = cObjectInterface::getWorld()->getSplineResource(railRID);
    cSplineSegment* segment = spline->mpStartSegment;
    for (int i = 0; i < spline->mNumSegments; i++) {
        tBoundBox box;
        box.MinPoint.x = segment->mBoxMin.x;
        box.MinPoint.y = segment->mBoxMin.y;
        box.MinPoint.z = segment->mBoxMin.z;
        box.MinPoint.w = 1.0f;
        box.MaxPoint.x = segment->mBoxMax.x;
        box.MaxPoint.y = segment->mBoxMax.y;
        box.MaxPoint.z = segment->mBoxMax.z;
        box.MaxPoint.w = 1.0f;
        cObjectInterface::getNash()->addnode(nash::kNodeType2, reinterpret_cast<nash::Node*>(segment), box);
        segment = segment->mpNext;
    }
    RailInfo[index] = tRailInfo();
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
cRailManNode* cRailManNode::ActiveNode = 0;

// Adds a disabled rail to the list, or enables a listed one. The list keeps one slot per disabled rail.
void cRailManNode::addRail(tResourceID railRID, int enable)
{
    if (ActiveNode == 0) {
        new cRailManNode(1);
    }
    int slot = -1;
    for (int i = 0; i < (int)ActiveNode->RailInfo.size(); i++) {
        if (slot == -1) {
            // An empty slot (the value tRailInfo's constructor sets).
            if (ActiveNode->RailInfo[i].RailRID == tRailInfo().RailRID) {
                slot = i;
            }
        }
        if (ActiveNode->RailInfo[i].RailRID == railRID) {
            slot = i;
            break;
        }
    }
    if (slot == -1 && !enable) { // ONLINE
        slot = (int)ActiveNode->RailInfo.size();
        ActiveNode->RailInfo.emplace_back();
    }
    if (slot != -1) {
        if (ActiveNode->RailInfo[slot].RailRID == railRID) {
            if (!enable) {
                return;
            }
        } else {
            if (enable) {
                return;
            }
        }
        ActiveNode->RailInfo[slot].RailRID = railRID;
        if (enable) {
            ActiveNode->enableRail(slot);
        } else {
            ActiveNode->disableRail(slot);
        }
    }
}

} // namespace ssx::online::ssx3::game
