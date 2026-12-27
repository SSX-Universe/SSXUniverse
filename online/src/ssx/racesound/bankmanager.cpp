// The banks and their loading (SSX (2000)'s sound/bankmanager.cpp and sound/asyncsys.cpp): what a bank does for those who play from
// it is as in the game. This file is ours.
#include "asyncsys.h"

namespace ssx::online::ssx1::sound {

cBankManager::cBankManager(int MaxBanks)
{
    mMaxBanks = MaxBanks;
    mBank = new cBankInstance[MaxBanks];
}
cBankManager::~cBankManager()
{
    for (int i = 0; i < mMaxBanks; i++) {
        BANK_UnLoad(i);
    }
    delete[] mBank;
}
void cBankManager::BANK_Load(int Bank, const char* Filename)
{
    if (BANK_Is(Bank)) {
        BANK_UnLoad(Bank);
        mBank[Bank].mBankHandle = SNDbankload(Filename);
        mBank[Bank].mBankStatus = LOADING;
    }
}
void cBankManager::BANK_UnLoad(int Bank)
{
    if (BANK_Status(Bank) != EMPTY) {
        SNDbankremove(mBank[Bank].mBankHandle);
        mBank[Bank] = cBankInstance();
    }
}

void cAsyncSys::ASYNCSYS_Cancel(int Bank)
{
    if (BANK_Status(Bank) == LOADING) {
        BANK_UnLoad(Bank);
    }
}
void cAsyncSys::ASYNCSYS_CancelCurrent()
{
    for (int i = 0; i < mMaxBanks; i++) {
        ASYNCSYS_Cancel(i);
    }
}
void cAsyncSys::ASYNCSYS_Update()
{
    for (int i = 0; i < mMaxBanks; i++) {
        if (BANK_Status(i) == LOADING) {
            const int ready = SNDbankready(cBankManager::mBank[i].mBankHandle);
            if (ready > 0) {
                cBankManager::mBank[i].mBankStatus = USED;
            } else if (ready < 0) {
                BANK_UnLoad(i);
            }
        }
    }
}

} // namespace ssx::online::ssx1::sound
