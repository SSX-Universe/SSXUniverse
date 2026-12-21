// Copied from SSX 3 (the decomp's src/render/ps2defermanager.h).
#ifndef RENDER_PS2DEFERMANAGER_H
#define RENDER_PS2DEFERMANAGER_H

#include "render/graphicsman.h"

namespace ssx::online::ssx3::game {

class cDrawStateList;

class cTexKey {
public:
    /* 0x0 */ unsigned int Value;

    bool operator==(cTexKey other) const { return Value == other.Value; }
};

// The two texture ids packed as a cTexKey's value (the real name isn't known).
union tTexKeyPair {
    unsigned int Value;
    struct {
        short U;
        short V;
    } Ids;
    void set(short u, short v)
    {
        Ids.U = u;
        Ids.V = v;
    }
};

// No source name; one entry of cPS2DeferManager's hash chains.
struct tDeferEntry {
    /* 0x00 */ const cDrawStateList* DrawStateList;
    /* 0x04 */ cTexKey TexKey;
    /* 0x08 */ int ViewState;               // compared with Find's int argument
    /* 0x0C */ unsigned int ChainHead;      // a DMA chain to call after the entry's textures (0: none)
    /* 0x10 */ uint64_t* ChainTail;    // where that chain's return tag goes
    /* 0x14 */ int Unknown14;               // entries with a non-zero value are never found
    /* 0x18 */ tDeferEntry* mImmState; // the next entry of the same sorted slot (BuildChain)
    /* 0x1C */ tDeferEntry* Next;

    tDeferEntry() {}
    bool hasKey(const cDrawStateList* drawStateList, cTexKey texKey, int viewState) const
    {
        return TexKey == texKey && ViewState == viewState && DrawStateList == drawStateList;
    }
    bool isMatch(const cDrawStateList* drawStateList, cTexKey texKey, int viewState) const
    {
        return Unknown14 == 0 && hasKey(drawStateList, texKey, viewState);
    }
};

// One packet queued for drawing (no source name). Size 0x80; cPS2GraphicsMan::AddDMAToWorld fills it.
struct tDeferPacket {
    /* 0x00 */ sDrawState DrawState;
    /* 0x14 */ uint64_t* Start;
    /* 0x18 */ uint64_t* End;
    /* 0x1C */ short ViewState; // cPS2DeferManager::Unknown69CC0
    /* 0x1E */ short Flag;
    /* 0x20 */ char Unknown20[0x60];
};

// A draw state kept for the frame (no source name); size 0x18.
struct tDeferStateSlot {
    /* 0x00 */ sDrawState State;
    /* 0x14 */ int Unknown14;
};

// One draw state of mDrawStateBuckets' chains (no source name; the same entries as StateSlots): the state and the next one
// in its hash chain.
class cDrawStateList {
public:
    /* 0x00 */ sDrawState mDrawState;
    /* 0x14 */ cDrawStateList* mpNext;
};

// One slot of cPS2DeferManager's draw-layer-sorted list (no source name).
struct tDeferSortSlot {
    /* 0x0 */ int Key; // descriptive: the sort key (getSortKey)
    /* 0x4 */ tDeferEntry* Head;
};

// One cached set of view matrices (no source name; DevvyDont uses the PSP tDeferViewState member names). Size 0x180.
// SelectViewState matches a set by its last four members.
struct tDeferViewState {
    /* 0x000 */ t4Matrix World;
    /* 0x040 */ t4Matrix View;
    /* 0x080 */ t4Matrix WorldView;
    /* 0x0C0 */ t4Vector GuardScale;
    /* 0x0D0 */ t4Vector GuardOffset;
    /* 0x0E0 */ t4Matrix ViewProj;
    /* 0x120 */ t4Matrix WorldClip;
    /* 0x160 */ t4Vector ScreenScale;
    /* 0x170 */ t4Vector ScreenOffset;
};

// A scissor rectangle (the real name isn't known): four halfwords set from the viewport window.
// cPS2GraphicsMan::SetScissorFromWindow fits the window to the screen, and cPS2DeferManager::SetScissor finds or
// adds them in its table.
struct tScissorRect {
    /* 0x0 */ unsigned short X;
    /* 0x2 */ unsigned short Y;
    /* 0x4 */ unsigned short W;
    /* 0x6 */ unsigned short H;
};

class cPS2DeferManager {
public:
    /* 0x00000 */ int mNumSubmitDMA; // the queued packets (July 17 asserts: mNumSubmitDMA < kMaxSubmitDMA, mActivePortIndex >= 0)
    /* 0x00004 */ char Unknown00004[0x7C];
    /* 0x00080 */ tDeferPacket Packets[0xA28];
    // July 17 name (assert "mUsedDrawStates < kMaxDrawStates" on a 0x400-entry table of 0x18-byte states): the used
    // entries of StateSlots. Clear resets it to mNumInitDrawStates.
    /* 0x51480 */ int mUsedDrawStates;
    /* 0x51484 */ tDeferStateSlot StateSlots[0x400]; // the draw states Init sets up
    /* 0x57484 */ int mNumInitDrawStates; // descriptive: the states Init saved
    /* 0x57488 */ tDeferStateSlot* Unknown57488; // the first state Init saved
    /* 0x5748C */ tDeferStateSlot* Unknown5748C; // the second
    /* 0x57490 */ tDeferStateSlot* Unknown57490; // the third
    // July 17 name (assert "mUsedStates < kMaxStates", a limit of 0x800): the used entries of mStates.
    /* 0x57494 */ int mUsedStates;
    // Descriptive names from here on (no PSP or prototype names), except Buckets, NumSortSlots, SortSlots and
    // ViewStates, and mActivePortIndex (July 17).
    /* 0x57498 */ tDeferEntry mStates[0x800]; // the hash chain entries (DrawPatches adds them)
    char Unknown67498[0x674A0 - 0x67498];
    /* 0x674A0 */ cDrawStateList* mDrawStateBuckets[256]; // Find's hash chains of draw state lists
    /* 0x678A0 */ tDeferEntry* Buckets[256];
    /* 0x67CA0 */ tDeferEntry* mLastEntry; // the last entry SortPackets added
    /* 0x67CA4 */ int NumSortSlots;                     // used slots of SortSlots, in draw layer order
    /* 0x67CA8 */ tDeferSortSlot SortSlots[0x400];
    /* 0x69CA8 */ sDrawState mCurDrawState;              // the draw state the chain was last set to
    /* 0x69CBC */ unsigned int mCurProgramAddr; // the VU1 program address the chain was last set to (SetupDrawState)
    /* 0x69CC0 */ int mCurViewState; // the current entry of ViewStates (SelectViewState)
    /* 0x69CC4 */ int mActivePortIndex; // the current scissor's index in mPorts; -1 for none (SetScissor)
    /* 0x69CC8 */ int mNumViewStates;     // used entries of ViewStates
    char Unknown69CCC[0x4];
    /* 0x69CD0 */ tDeferViewState ViewStates[12];
    /* 0x6AED0 */ int mNumPorts;
    /* 0x6AED4 */ tScissorRect mPorts[32]; // the scissor table (SetScissor's)
    /* 0x6AFD4 */ char Unknown6AFD4[0x12C]; // size 0x6B100 (cPS2GraphicsMan::Init's new)

    cPS2DeferManager(); // inline/ps2defermanager_394D50
    tDeferEntry* Find(const cDrawStateList* drawStateList, cTexKey texKey, unsigned char hash,
                             int unknown);
    // Unnamed: finds the scissor in its table or adds it, and makes it current (mActivePortIndex).
    void SetScissor(const tScissorRect& scissor); // descriptive name
    void SetDrawState(const sDrawState& state); // unnamed: sets mCurDrawState
    // Takes the graphics manager's view matrices (from cPS2GraphicsMan::ViewMatrix; it compares 0xE0 bytes in).
    void SelectViewState(const t4Matrix* matrices);
    // Unnamed: builds the frame's DMA chain from the sorted entries, layer by layer (cPS2GraphicsMan::DrawFrame).
    void BuildChain(uint64_t** chain, unsigned int* head, char** upload, char** uploadHead); // descriptive name
    // Unnamed: resets the queue (Clear), then saves three draw states in StateSlots, each built from the
    // default state with the pixel test, alpha sort, blend and clamp settings of a pass.
    void Init(); // descriptive name
    void Clear(); // unnamed: clears the packet queue and invalidates the hash tables (start of a frame)
    // Unnamed: goes through the queued packets (copied in through the scratchpad ring) and adds each one to
    // the hash tables and the sorted slots.
    void SortPackets();
    void SetupDrawState(const cDrawStateList* drawStateList, int unknown, uint64_t** chain); // unnamed
    void RadixSortSlots();                                                     // descriptive name
    void WriteDrawState(uint64_t** chain);                                     // unnamed
    // Unnamed: writes the blend mode's part of the packet (a VU program call) at the chain for a context.
    void WriteVu1ProgramSetup(int type, int mode, unsigned int call, uint64_t** chain); // writes the VU1 program set-up of a draw type
    // Unnamed: finds the draw state list for the state in Unknown674A0[hash], or adds it.
    const cDrawStateList* Find(const sDrawState* state, unsigned char hash);
};

// Unnamed (render/bxps2ds): the key an entry is sorted by, from its draw state list's layer and settings.
int getSortKey(const cDrawStateList* drawStateList, cTexKey texKey);

// Find's body (walk the bucket, move the match to the front) is out of line in retail: DrawPatches, RenderModel
// and SortPackets all call it. Its copy sits with the header's inline copies (inline/ps2defermanager_394D50),
// so EA likely wrote it inline in this header and GCC chose not to inline it; the body is kept in that unit
// until the final inline pass decides how to write it.

} // namespace ssx::online::ssx3::game

#endif
