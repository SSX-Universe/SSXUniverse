// The loading of banks (SSX Tricky's sound/asyncsys.cpp and sound/bankmanager.cpp), over a sound library that reads a bank by its
// name on a thread of its own: what a bank does for those who play from it is as in the game. This file is ours.
#include "bankmanager.h"

namespace ssx::online::tricky::sound {

cAsyncSys* gpAsyncSys = 0;
cBankManager* gpBankManager = 0;

cAsyncSys::cAsyncSys(eSOUNDDEF_MODE audioMode) : cBankMonitor(audioMode), mBusy(0), mUserHandle(-1)
{
    gpAsyncSys = this;
}
cAsyncSys::~cAsyncSys()
{
    gpAsyncSys = 0;
}
// As the last of the game's updates of it: whatever is there by now can be played.
void cAsyncSys::ASYNCSYS_Update()
{
    mBusy = 0;
    for (int bank = 0; bank < gpBankManager->mMaxBanks; bank++) {
        cBankInstance& instance = gpBankManager->mBank[bank];
        if (instance.mBankStatus == LOADING) {
            instance.CheckLoad();
            if (instance.mBankStatus == LOADING) {
                mBusy = 1;
                mUserHandle = bank;
            }
        }
    }
}
void cAsyncSys::ASYNCSYS_Cancel(int bank)
{
    if (gpBankManager->mBank[bank].mBankStatus == LOADING) {
        gpBankManager->mBank[bank].Unload();
    }
}
void cAsyncSys::ASYNCSYS_CancelAll()
{
    for (int bank = 0; bank < gpBankManager->mMaxBanks; bank++) {
        ASYNCSYS_Cancel(bank);
    }
    mBusy = 0;
}

cBankInstance::~cBankInstance()
{
    Unload();
    UnshareBank();
}
int cBankInstance::IsBankLoaded(const char* pFilename)
{
    return mBankStatus == USED && strcmp(pFilename, mBankFilename) == 0;
}
void cBankInstance::Load(const char* pFilename)
{
    Unload();
    SharedUnload();
    snprintf(mBankFilename, sizeof(mBankFilename), "%s", pFilename);
    mBankHandle = SNDbankload(pFilename);
    mBankStatus = LOADING;
}
void cBankInstance::CheckLoad()
{
    const int ready = SNDbankready(mBankHandle);
    if (ready > 0) {
        mBankStatus = USED;
    } else if (ready < 0) {
        Unload();
    }
}
void cBankInstance::Unload()
{
    if (mBankStatus != EMPTY) {
        SNDbankremove(mBankHandle);
    }
    mBankStatus = EMPTY;
    mBankHandle = -1;
}
// Unloads every other instance in this bank's share ring.
void cBankInstance::SharedUnload()
{
    if (mpNext != 0) {
        for (cBankInstance* instance = mpNext; instance != this; instance = instance->mpNext) {
            instance->Unload();
        }
    }
}
void cBankInstance::ShareBank(cBankInstance* other)
{
    if (other->mpNext != 0) {
        mpNext = other;
        mpPrev = other->mpPrev;
        other->mpPrev = this;
        mpPrev->mpNext = this;
    } else {
        other->mpNext = this;
        other->mpPrev = this;
        mpNext = other;
        mpPrev = other;
    }
}
void cBankInstance::UnshareBank()
{
    if (mpNext == 0) {
        return;
    }
    if (mpNext == mpPrev) {
        mpNext->mpNext = 0;
        mpNext->mpPrev = 0;
    } else {
        mpNext->mpPrev = mpPrev;
        mpPrev->mpNext = mpNext;
    }
    mpPrev = 0;
    mpNext = 0;
}

cBankManager::cBankManager(int MaxBanks, eSOUNDDEF_MODE audioMode) : cAsyncSys(audioMode)
{
    mMaxBanks = MaxBanks;
    mBank = new cBankInstance[MaxBanks];
    gpBankManager = this;
}
cBankManager::~cBankManager()
{
    delete[] mBank;
    gpBankManager = 0;
}
void cBankManager::BANK_SyncLoad(int Bank, const char* Filename, int)
{
    BANK_AsyncLoad(Bank, Filename, 0); // it is there soon, and nothing plays before
}
void cBankManager::BANK_AsyncLoad(int Bank, const char* pFilename, int)
{
    if (!mBank[Bank].IsBankLoaded(pFilename) && !(BANK_Loading(Bank) && !strcmp(pFilename, mBank[Bank].mBankFilename))) {
        mBank[Bank].Load(pFilename);
    }
}
void cBankManager::BANK_UnLoad(int Bank) { mBank[Bank].Unload(); }
void cBankManager::BANK_ShareBank(int Bank, int otherBank) { mBank[Bank].ShareBank(&mBank[otherBank]); }
void cBankManager::BANK_UnshareBank(int Bank) { mBank[Bank].UnshareBank(); }

} // namespace ssx::online::tricky::sound
