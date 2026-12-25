// Copied from SSX Tricky's decomp (render/valuetimeline.h): changed only to run in SSX Online (// ONLINE:); a rider's trail alone.
#ifndef RIDE_RENDER_VALUETIMELINE_H
#define RIDE_RENDER_VALUETIMELINE_H

#include "riding.h"
#include "render/graphicstypes.h"

namespace ssx::online::tricky::ride {
// Descriptive name: a matrix kept as four vectors.
struct tBoarderRenderMatrix {
    /* 0x00 */ t4Vector Row0;
    /* 0x10 */ t4Vector Row1;
    /* 0x20 */ t4Vector Row2;
    /* 0x30 */ t4Vector Row3;
};

// Descriptive name.
#define TRAIL_LENGTH 7

// Descriptive name: the trail behind a rider, a ring of the last seven places.
struct tBoarderRenderRecord {
    tBoarderRenderRecord()
    {
        Count = 0;
        NextSlot = 0;
    }
    void clear()
    {
        Count = 0;
        NextSlot = 0;
    }
    // Descriptive name: draws the trail as two strips.
    void draw(tBoarderRenderMatrix* newest, const t4Vector& moved); // ONLINE: how far the newest came in the last step
    bool isDrawable() const { return Count >= 2; } // descriptive name
    tBoarderRenderMatrix* next() { return &Matrices[NextSlot]; }
    void add()
    {
        NextSlot = (NextSlot + 1) % TRAIL_LENGTH;
        if (Count < TRAIL_LENGTH) {
            Count++;
        }
    }
    void remove()
    {
        if (Count > 0) {
            Count--;
        }
    }

    /* 0x000 */ tBoarderRenderMatrix Matrices[TRAIL_LENGTH];
    /* 0x1C0 */ int NextSlot; // the slot the next matrix goes to
    /* 0x1C4 */ int Count; // the number of matrices in use
    /* 0x1C8 */ tARGB Colour; // alpha first
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_RENDER_VALUETIMELINE_H */
