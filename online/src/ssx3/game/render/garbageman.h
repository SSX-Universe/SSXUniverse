// Copied from SSX 3 (the decomp's src/render/garbageman.h).
#ifndef RENDER_GARBAGEMAN_H
#define RENDER_GARBAGEMAN_H

#include "common.h"

namespace ssx::online::ssx3::game {

// Objects that are deleted a few frames after they are thrown away (PSP name and members): Trash puts one in the
// current can, Update moves on to the next of the four cans and deletes what was in it. Size 0x8, vtable pointer
// at 0x4 (cGridMesh derives from it).
class cGarbageMan {
public:
    virtual ~cGarbageMan() {}
    void Trash();
    static void Update();
    static void Purge();

    /* 0x0 */ cGarbageMan* mNext;

    static int mCurCan;
    static cGarbageMan* mCan[4];
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_GARBAGEMAN_H */
