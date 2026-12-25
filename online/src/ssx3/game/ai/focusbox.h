// Copied from SSX 3 (the decomp's src/ai/focusbox.h).
#ifndef AI_FOCUSBOX_H
#define AI_FOCUSBOX_H

#include "common.h"
#include "object/instancenode.h"
#include "vector.h"

#include <vector>

namespace ssx::online::ssx3::game {

class cReplayFramePtr;

// A box the AI keeps in focus; one per rider.
class cFocusBox {
public:
    t4Vector getPosition() const { return Position; }
    void setPosition(const t4Vector& position) { Position = position; }

    /* 0x00 */ t4Vector Position;
};

// One registered focus box and the position it had when added. Size 0x20.
struct FocusRecord {
    FocusRecord() {}

    /* 0x00 */ cFocusBox* Box;
    /* 0x10 */ t4Vector Position;
};

namespace nash {
class Cell;
struct CellKey;
}

// Gathers the focus instances in a cell and (optionally) the cells below it (PSP name and layout). Size 0x804.
class FocusQuery {
public:
    void addcell(const nash::Cell* cell, bool recurse);

    // ONLINE: as many as there are (512 on the PS2, for six riders at most).
    /* 0x004 */ std::vector<tInstanceRecord*> instances;
};

// Adds the cells near any of the boxes to a focus query (PSP name and layout). Size 0xC.
struct FocusCallback {
    FocusCallback(FocusQuery& query, const tBoundBox* boxes, int numboxes)
        : query(query), boxes(boxes), numboxes(numboxes)
    {
    }
    void operator()(const nash::Cell& cell, const nash::CellKey& key) const;

    /* 0x0 */ FocusQuery& query;
    /* 0x4 */ const tBoundBox* boxes;
    /* 0x8 */ int numboxes;
};

// Half the size of the box kept in focus around each focus box.
extern const t4Vector kRiderBoxOffset;

// The instances the AI keeps in focus. Only the members used by decompiled code are declared (PS2 offsets).
class cFocusMan {
public:
    cFocusMan() : NumBoxes(0)
    {
        LastUpdateTick = -1;
        IsEven = true;
    }
    void update(); // PSP name
    void reset();
    void addbox(cFocusBox* box);
    void removebox(cFocusBox* box);
    void purgesection(unsigned int section);
    void addfocusinstance(tInstanceRecord* instance);
    void forceupdate() { LastUpdateTick = -1; }

    /* 0x000 */ int NumBoxes;
    /* 0x010 */ FocusRecord Boxes[PORT_MAX_RIDERS];
    /* 0x0D0 */ int LastUpdateTick;
    /* 0x0D4 */ bool IsEven;
    /* 0x0DC */ std::vector<tInstanceRecord*> FocusInstances; // ONLINE: as FocusQuery's
};

} // namespace ssx::online::ssx3::game

#endif /* AI_FOCUSBOX_H */
