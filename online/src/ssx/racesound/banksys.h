// Copied from SSX (2000)'s decomp (sound/banksys.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp's header (GlitcherOG/SSXTrickyDecomp, commit 14b0829, 2026-12-24) and
// rewritten for this game from sound/banksys (0x1F6140-0x1F7358): the layout and the members are this game's.
#pragma once

#include "bankmanager.h"

namespace ssx::online::ssx1::sound {
// The inline functions have out-of-line copies in sound/banksys (#pragma implementation in the .cpp).

// Picks the sound bank and patch per play-options level. In this game the two arrays are part of the object
// (Tricky allocates them) and the class sits between cBankManager and cAsyncSys.
class cBankSys : public cBankManager {
public:
    cBankSys(int MaxBanks);
    ~cBankSys();
    // SSX 3's name; opens a level of play options for the bank's patch and plays it, returning the sound's
    // handle. Slot 7 of this game's vtables; cBXAudio overrides it.
    virtual int SFX_Play2D(int Bank, int Patch);
    int SFX_Play2DVol(int Bank, int Patch, int Vol); // SFX_Play2D at a volume (SSX 3's name)
    // Set the current level's bank and patch (SSX 3's names, like SFX_Begin's).
    void SFX_Bank(int Bank) { mBank[mInst] = Bank; }
    void SFX_Patch(int Patch) { mPatch[mInst] = Patch; }
    // Opens a level of play options, for a bank or a bank's patch.
    void SFX_Begin();
    void SFX_Begin(int Bank);
    void SFX_Begin(int Bank, int Patch);
    // Plays the current play-options level's patch and closes the level (SSX 3's name).
    int SFX_End();
    // The monitor callback of a delayed 2D sound: patch mData2 of bank mData1 at volume mData3 under the volume control
    // in mPtr (SSX 3's name).
    int Play2DCallback(cMonitorInstance* Inst);

    // (cBankManager ends at 0x351C8; the instances' vectors align every class of the chain to 16 bytes.)
    /* 0x351D0 */ int mBank[4];  // the bank of each play-options level
    /* 0x351E0 */ int mPatch[4]; // the patch of each level
};

inline void cBankSys::SFX_Begin()
{
    OPTS_Open();
}

inline void cBankSys::SFX_Begin(int Bank)
{
    OPTS_Open();
    mBank[mInst] = Bank;
}

inline void cBankSys::SFX_Begin(int Bank, int Patch)
{
    OPTS_Open();
    mBank[mInst] = Bank;
    mPatch[mInst] = Patch;
}

// The one cBankSys, set by its constructor.
extern cBankSys* gBankSys;

} // namespace ssx::online::ssx1::sound
