// Copied from SSX Tricky's decomp (sound/banksys.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_BANKSYS_H
#define TRICKY_SOUND_SOUND_BANKSYS_H

#include "bankmanager.h"

namespace ssx::online::tricky::sound {
// Picks the sound bank and patch per play-options level. Tricky has it between cBankManager and cMidiSys. Only the members
// used by decompiled code are declared.
class cBankSys : public cBankManager {
public:
    cBankSys(int MaxBanks, eSOUNDDEF_MODE audioMode);
    ~cBankSys();
    // Set the current level's bank and patch (SSX 3's names, like SFX_Begin's).
    void SFX_Bank(int Bank) { mBank[mInst] = Bank; }
    void SFX_Patch(int Patch) { mPatch[mInst] = Patch; }
    // Opens a level of play options, for a bank or a bank's patch.
    void SFX_Begin() { OPTS_Open(); }
    void SFX_Begin(int Bank)
    {
        OPTS_Open();
        mBank[mInst] = Bank;
    }
    void SFX_Begin(int Bank, int Patch)
    {
        OPTS_Open();
        mBank[mInst] = Bank;
        mPatch[mInst] = Patch;
    }
    // Slot 12, the one new virtual (SSX 3's name; its body is SFX_Begin then SFX_End): opens a level of play options
    // for the bank's patch and plays it, returning the sound's handle.
    virtual int SFX_Play2D(int Bank, int Patch)
    {
        OPTS_Open();
        mBank[mInst] = Bank;
        mPatch[mInst] = Patch;
        return SFX_End();
    }
    // SFX_Play2D at a volume (SSX 3's name).
    int SFX_Play2DVol(int Bank, int Patch, int Vol)
    {
        SFX_Begin(Bank, Patch);
        OPTS_Vol(Vol);
        return SFX_End();
    }
    // Plays the current play-options level's patch and closes the level (SSX 3's name).
    int SFX_End();
    // The monitor callback of a delayed 2D sound: patch mData2 of bank mData1 at volume mData3 under the volume control
    // in mPtr (SSX 3's name).
    int Play2DCallback(cMonitorInstance* Inst);

    int* mBank; // the bank of each play-options level ("mBank" is its allocation tag)
    int* mPatch; // the patch of each level
};

// The one cBankSys, set by its constructor.
extern cBankSys* gBankSys;

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_BANKSYS_H */
