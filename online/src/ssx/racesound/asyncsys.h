#pragma once

// The loads under way (SSX (2000)'s sound/asyncsys.h): the banks know their own. This file is ours.
#include "banksys.h"

namespace ssx::online::ssx1::sound {

class cAsyncSys : public cBankSys {
public:
    cAsyncSys(int MaxBanks) : cBankSys(MaxBanks) {}
    void ASYNCSYS_QueueLoad(const char* Filename, int Bank, void*, int)
    {
        if (BANK_Status(Bank) != LOADING) {
            BANK_Load(Bank, Filename);
        }
    }
    void ASYNCSYS_Cancel(int Bank);
    void ASYNCSYS_CancelCurrent();
    void ASYNCSYS_Update(); // whatever is there by now can be played
};

} // namespace ssx::online::ssx1::sound
