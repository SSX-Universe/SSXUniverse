// Copied from SSX 3 (the decomp's src/render/bxps2ds.cpp).
#include "common.h"
#include "render/dmautil.h"
#include "outside.h"
#include "render/bxps2ds.h"
#include "render/ps2defermanager.h"
#include "render/ps2graphicsman.h"
#include "render/bxps2tex.h"

namespace ssx::online::ssx3::game {

// Where closeList builds the tags of a list sent as a DMA subroutine (no source name).
extern uint64_t gGSPacketCall[];

static inline const sDrawState* asState(const cDrawStateList* list)
{
    return reinterpret_cast<const sDrawState*>(list);
}

static inline int blendRank(const sDrawState* state)
{
    return static_cast<unsigned int>(state->Unknown0[0] & 0x3C0) >> 6;
}

// A word masked, with the mask given first (retail loads the word before it forms the other operands).
static inline unsigned int maskBits(unsigned int mask, unsigned int word)
{
    return word & mask;
}

extern tDeferSortSlot temparray[]; // the radix sort's second buffer (July 17 assert "dst == temparray")

// Sort key of a draw state list and texture: the draw layer (reversed), the alpha sort reference, the blend mode
// (mapped to a rank) and the texture, inverted so that bigger keys draw first. The list starts with an sDrawState.
int getSortKey(const cDrawStateList* drawStateList, cTexKey texKey)
{
    const sDrawState* state = reinterpret_cast<const sDrawState*>(drawStateList);
    int layer = 31 - state->getDrawLayer();
    unsigned int alphaRef;
    int sortMode = state->Unknown0[1] & 3;
    switch (sortMode) {
    case 0:
        alphaRef = 0x3FF;
        break;
    case 1:
        alphaRef = 0x3FE;
        break;
    case 2:
        alphaRef = static_cast<unsigned int>(state->Unknown8 & 0x1FFFFC00) >> 10;
        break;
    default:
        alphaRef = 0;
        break;
    }
    int rank;
    switch (static_cast<unsigned int>(state->Unknown0[0] & 0x3C0) >> 6) {
    case 5:
        rank = 6;
        break;
    case 2:
        rank = 5;
        break;
    case 1:
        rank = 4;
        break;
    case 3:
        rank = 3;
        break;
    case 6:
    case 7:
        rank = 2;
        break;
    case 4:
    case 8:
        rank = 1;
        break;
    case 0:
    default:
        rank = 0;
        break;
    }
    int low = static_cast<short>(texKey.Value);
    int high = static_cast<int>(texKey.Value) >> 16;
    int tex = 0;
    if (!(low < 0)) {
        tex = low;
    }
    if (high >= 0) {
        tex |= (high & 0xF) << 6;
    }
    tex &= 0x3FF;
    return ~(((layer << 26) | (alphaRef << 16) | (rank << 13)) | (tex << 3));
}

} // namespace ssx::online::ssx3::game
