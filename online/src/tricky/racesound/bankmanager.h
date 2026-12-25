// The loading of banks (SSX Tricky's sound/asyncsys.h and sound/bankmanager.h), for bankmanager.cpp. This file is ours but for the
// copied cCircBuffer.
#ifndef TRICKY_SOUND_BANKMANAGER_H
#define TRICKY_SOUND_BANKMANAGER_H

#include "bankmonitor.h"

namespace ssx::online::tricky::sound {

// A circular FIFO of ints (SSX 3's cCircBuffer). Size 0x10.
class cCircBuffer {
public:
    cCircBuffer(int Size)
    {
        ArraySize = Size;
        Head = 0;
        Tail = 0;
        Array = new int[ArraySize];
    }
    ~cCircBuffer() { delete[] Array; }
    bool Empty() const { return Head == Tail; }
    bool Full() const { return (Head + 1) % ArraySize == Tail; }
    int Used() const { return (Head - Tail + ArraySize) % ArraySize; }
    void Push(int value)
    {
        if (!Full()) {
            Array[Head] = value;
            if (++Head >= ArraySize) {
                Head = 0;
            }
        }
    }
    int Peek() const
    {
        if (Empty()) {
            return -1;
        }
        return Array[Tail];
    }
    int Peek(int index) const
    {
        if (Empty()) {
            return -1;
        }
        if (index >= Used()) {
            return -1;
        }
        return Array[(Tail + index) % ArraySize];
    }
    int Pop()
    {
        if (Empty()) {
            return -1;
        }
        int oldest = Array[Tail];
        if (++Tail >= ArraySize) {
            Tail = 0;
        }
        return oldest;
    }

    void Clear() { Tail = Head; }

    int ArraySize;
    int* Array;
    int Head;
    int Tail;
};

// The loads under way: ONLINE, the bank manager's banks know their own.
class cAsyncSys : public cBankMonitor {
public:
    cAsyncSys(eSOUNDDEF_MODE audioMode);
    ~cAsyncSys();
    void ASYNCSYS_Init(unsigned int, int) {}
    void ASYNCSYS_DeInit() { ASYNCSYS_CancelAll(); }
    void ASYNCSYS_Update();
    void ASYNCSYS_Cancel(int bank);
    void ASYNCSYS_CancelAll();
    int ASYNCSYS_Busy() { return mBusy; }
    // The bank of the load in progress, or -1.
    int ASYNCSYS_GetCurrOperationUserHandle() { return mBusy ? mUserHandle : -1; }

    int mBusy;
    int mUserHandle;
};
extern cAsyncSys* gpAsyncSys;

enum eBankStatus { EMPTY = 0, USED = 1, LOADING = 2 };

class cBankInstance {
public:
    ~cBankInstance();
    int IsBankLoaded(const char* pFilename);
    void Load(const char* pFilename);
    void CheckLoad();
    void Unload();
    void SharedUnload();
    void UnshareBank();
    void ShareBank(cBankInstance* other);
    int GetStatus() { return mBankStatus; }
    int Handle() { return mBankHandle; }

    int mBankStatus = EMPTY;
    int mBankHandle = -1;
    cBankInstance* mpNext = 0; // the ring of those that share its memory, of which only one can be there
    cBankInstance* mpPrev = 0;
    char mBankFilename[0x100] = {};
};

class cBankManager : public cAsyncSys {
public:
    cBankManager(int MaxBanks, eSOUNDDEF_MODE audioMode);
    ~cBankManager();
    void BANK_ShareBank(int Bank, int otherBank);
    void BANK_UnshareBank(int Bank);
    void BANK_AllocMem(int, int, int, int) {}
    void BANK_DeallocMem(int Bank) { BANK_UnLoad(Bank); }
    void BANK_UnLoad(int Bank);
    void BANK_SyncLoad(int Bank, const char* Filename, int);
    void BANK_AsyncLoad(int Bank, const char* pFilename, int);
    int BANK_Status(int Bank) { return mBank[Bank].mBankStatus; }
    int BANK_Used(int Bank) { return mBank[Bank].GetStatus() == USED; }
    int BANK_Loading(int Bank) { return mBank[Bank].mBankStatus == LOADING; }
    int BANK_InUse(int Bank) { return BANK_Used(Bank) && SNDbankinuse(BANK_Handle(Bank)) == 1; }
    // The bank's handle, or -1 while it isn't loaded.
    int BANK_Handle(int Bank) { return BANK_Used(Bank) ? mBank[Bank].Handle() : -1; }

    int mMaxBanks;
    cBankInstance* mBank;
};
extern cBankManager* gpBankManager;

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_BANKMANAGER_H */
