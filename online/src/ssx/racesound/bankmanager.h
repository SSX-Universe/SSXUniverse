#pragma once

// The banks and their loading (SSX (2000)'s sound/bankmanager.h and sound/asyncsys.h, which are one above the other there), over a
// sound library that reads a bank by its name on a thread of its own. This file is ours but for the copied cCircBuffer.
#include "bankmonitor.h"

namespace ssx::online::ssx1::sound {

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

enum eBankStatus { EMPTY = 0, USED = 1, LOADING = 2 };

struct cBankInstance {
    int mBankStatus = EMPTY;
    int mBankHandle = -1;
};

class cBankManager : public cBankMonitor {
public:
    cBankManager(int MaxBanks);
    ~cBankManager();
    void BANK_Load(int Bank, const char* Filename); // in the time it takes
    void BANK_FillFrom(int Bank, const char* Filename) { SNDbankfillfrom(mBank[Bank].mBankHandle, Filename); } // ONLINE: what it has nothing for
    void BANK_SyncLoad(int Bank, const char* Filename, int) { BANK_Load(Bank, Filename); } // it is there soon, and nothing plays before
    void BANK_UnLoad(int Bank);
    void BANK_Validate() {}
    int BANK_Status(int Bank) { return BANK_Is(Bank) ? mBank[Bank].mBankStatus : EMPTY; }
    int BANK_Used(int Bank) { return BANK_Status(Bank) == USED; }
    int BANK_InUse(int Bank) { return BANK_Used(Bank) && SNDbankinuse(BANK_Handle(Bank)) == 1; }
    // The bank's handle, or -1 while it isn't loaded.
    int BANK_Handle(int Bank) { return BANK_Used(Bank) ? mBank[Bank].mBankHandle : -1; }
    bool BANK_Is(int Bank) const { return Bank >= 0 && Bank < mMaxBanks; }

    int mMaxBanks;
    cBankInstance* mBank;
};

} // namespace ssx::online::ssx1::sound
