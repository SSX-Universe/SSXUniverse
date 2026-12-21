// Copied from SSX 3 (the decomp's src/ai/focusbox.cpp).
#include "common.h"
#include "ai/focusbox.h"
#include "outside.h"
#include "intersect/nash.h"
#include "wscript/wscriptman.h"
#include "intersect/bxnash.h"
#include "util/mergesort.h"

namespace ssx::online::ssx3::game {

void FocusQuery::addcell(const nash::Cell* cell, bool recurse)
{
    for (nash::Node* node = cell->nodesinside[0].head; node; node = node->next) {
        tInstanceRecord* instance = reinterpret_cast<tInstanceRecord*>(node);
        if (cWScriptMan::TheWScriptMan->isFocusInstance(instance)) {
            instances[numinstances++] = instance;
        }
    }
    if (!recurse) {
        return;
    }
    if (cell->children[0][0][0]) {
        addcell(cell->children[0][0][0], true);
    }
    if (cell->children[0][0][1]) {
        addcell(cell->children[0][0][1], true);
    }
    if (cell->children[0][1][0]) {
        addcell(cell->children[0][1][0], true);
    }
    if (cell->children[0][1][1]) {
        addcell(cell->children[0][1][1], true);
    }
    if (cell->children[1][0][0]) {
        addcell(cell->children[1][0][0], true);
    }
    if (cell->children[1][0][1]) {
        addcell(cell->children[1][0][1], true);
    }
    if (cell->children[1][1][0]) {
        addcell(cell->children[1][1][0], true);
    }
    if (cell->children[1][1][1]) {
        addcell(cell->children[1][1][1], true);
    }
}

// FocusCallback::operator() as cFocusMan::update inlines it (no PSP counterpart; the PSP calls it out of line). The
// walk below the cell goes to the out-of-line copy.
static inline void focusVisitCell(const FocusCallback& callback, const nash::Cell& cell, const nash::CellKey& key)
{
    const tBoundBox* boxes = callback.boxes;
    int i = 0;
    for (;;) {
        if (i == callback.numboxes) {
            return;
        }
        float size = ipow2f(key.level);
        bool near = false;
        if ((key.x - 0.2f) * size <= boxes[i].MaxPoint.x && (key.y - 0.2f) * size <= boxes[i].MaxPoint.y
            && (key.z - 0.2f) * size <= boxes[i].MaxPoint.z && boxes[i].MinPoint.x <= (key.x + 1 + 0.2f) * size
            && boxes[i].MinPoint.y <= (key.y + 1 + 0.2f) * size && boxes[i].MinPoint.z <= (key.z + 1 + 0.2f) * size) {
            near = true;
        }
        if (near) {
            goto found;
        }
        i++;
    }
found:
    {
        bool recurse = key.level < 14;
        callback.query.addcell(&cell, recurse);
        if (recurse) {
            return;
        }
        cell.traverse(callback, key);
    }
}

// Nash::traverse with the focus callback inlined (no PSP counterpart).
static inline void focusVisitOctant(const FocusCallback& callback, const nash::Octant& octant)
{
    if (octant.rootcell) {
        focusVisitCell(callback, *octant.rootcell, octant.rootkey);
    }
}

// Updates which world instances are in focus around the focus boxes, then runs their focus scripts. Nothing
// happens unless a box moved 2000 or more, 20 AI ticks passed or there was no update yet. Instances newly in
// focus get flag 0x100, and flag 0x200 follows the update parity (IsEven); those of the last update that weren't
// seen again lose 0x100. The instances that left focus get their down-focus scripts, in resource ID order, then
// those that entered get their up-focus scripts.
void cFocusMan::update()
{
    FocusQuery query;
    query.numinstances = 0;
    bool moved = false;
    tBoundBox boxes[PORT_MAX_RIDERS];
    for (int i = 0; i < NumBoxes; i++) {
        t4Vector position = Boxes[i].Box->getPosition();
        boxes[i].MinPoint = position - kRiderBoxOffset;
        boxes[i].MaxPoint = position + kRiderBoxOffset;
        if (~(Boxes[i].Position - position) >= 2000.0f) {
            moved = true;
        }
    }
    if (!moved && LastUpdateTick >= 0 && AITick() - LastUpdateTick < 20) {
        return;
    }
    if (NumBoxes != 0) {
        nash::Nash* nash = SSXApp->getGame()->getNash();
        FocusCallback callback(query, boxes, NumBoxes);
        focusVisitOctant(callback, nash->octant[0][0][0]);
        focusVisitOctant(callback, nash->octant[0][0][1]);
        focusVisitOctant(callback, nash->octant[0][1][0]);
        focusVisitOctant(callback, nash->octant[0][1][1]);
        focusVisitOctant(callback, nash->octant[1][0][0]);
        focusVisitOctant(callback, nash->octant[1][0][1]);
        focusVisitOctant(callback, nash->octant[1][1][0]);
        focusVisitOctant(callback, nash->octant[1][1][1]);
    }
    LastUpdateTick = AITick();
    for (int i = 0; i < NumBoxes; i++) {
        t4Vector position = Boxes[i].Box->getPosition();
        Boxes[i].Position = position;
    }

    tInstanceRecord* focusinstances[256];
    tInstanceRecord* unfocusinstances[256];
    int numfocusinstances = 0;
    int numunfocusinstances = 0;
    IsEven = !IsEven;
    for (int i = 0; i < query.numinstances; i++) {
        tInstanceRecord* instance = query.instances[i];
        if (!(instance->m_iFlags & 0x100)) {
            focusinstances[numfocusinstances++] = instance;
            instance->m_iFlags |= 0x100;
        }
        if (IsEven) {
            instance->m_iFlags &= ~0x200U;
        } else {
            instance->m_iFlags |= 0x200;
        }
    }
    for (int i = 0; i < NumFocusInstances; i++) {
        tInstanceRecord* instance = FocusInstances[i];
        if (((instance->m_iFlags & 0x200) == 0) != IsEven) {
            unfocusinstances[numunfocusinstances++] = instance;
            instance->m_iFlags &= ~0x100U;
        }
    }
    NumFocusInstances = query.numinstances;
    MEM_copy(FocusInstances, query.instances, query.numinstances * sizeof(tInstanceRecord*));
    tInstanceRecord* sorted[256];
    if (numunfocusinstances) {
        mergesort(unfocusinstances, unfocusinstances + numunfocusinstances, sorted, InstanceCompare());
        for (int i = 0; i < numunfocusinstances; i++) {
            cWScriptMan::TheWScriptMan->downFocusScript(sorted[i]);
        }
    }
    if (numfocusinstances) {
        mergesort(focusinstances, focusinstances + numfocusinstances, sorted, InstanceCompare());
        for (int i = 0; i < numfocusinstances; i++) {
            cWScriptMan::TheWScriptMan->upFocusScript(sorted[i]);
        }
    }
}

// Marks the instance as a focus instance (0x100); 0x200 is cleared on even updates and set otherwise.
void cFocusMan::addfocusinstance(tInstanceRecord* instance)
{
    instance->m_iFlags |= 0x100;
    if (IsEven) {
        instance->m_iFlags &= ~0x200u;
    } else {
        instance->m_iFlags |= 0x200;
    }
    FocusInstances[NumFocusInstances++] = instance;
}

// Drops the focus instances that belong to a section being unloaded, compacting the list in place.
void cFocusMan::purgesection(unsigned int section)
{
    int kept = 0;
    for (int i = 0; i < NumFocusInstances; i++) {
        tInstanceRecord* instance = FocusInstances[i];
        if (instance->m_RID.m_Section != section) {
            FocusInstances[kept] = instance;
            kept++;
        }
    }
    NumFocusInstances = kept;
}

// Empties the focus list, clearing the focus mark (0x100) that adding an instance set in its flags.
void cFocusMan::reset()
{
    for (int i = 0; i < NumFocusInstances; i++) {
        FocusInstances[i]->m_iFlags &= 0xFFFFFEFF;
    }
    NumFocusInstances = 0;
    LastUpdateTick = -1;
}

void cFocusMan::addbox(cFocusBox* box)
{
    forceupdate();
    Boxes[NumBoxes].Box = box;
    Boxes[NumBoxes].Position = box->getPosition();
    NumBoxes++;
}

// Removes the box's record and moves the later records down.
void cFocusMan::removebox(cFocusBox* box)
{
    forceupdate();
    for (int i = 0; i < NumBoxes; i++) {
        if (Boxes[i].Box == box) {
            for (i++; i < NumBoxes; i++) {
                Boxes[i - 1] = Boxes[i];
            }
            NumBoxes--;
            return;
        }
    }
}

// The box count isn't saved, only each box's position.
// Restores what writeToReplayFrame saved and marks the focus instances again (as reset, 0x100; 0x200 is
// cleared).

} // namespace ssx::online::ssx3::game
