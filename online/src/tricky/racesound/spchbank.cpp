// Copied from SSX Tricky's decomp (lib/spch/spchbank.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::tricky::sound {
void iSPCH_InitBanks(void)
{
    gVoxBanks = 0;
    gNumBanks = 0;
}

void iSPCH_DisposeBanks(void)
{
    gVoxBanks = 0;
    gNumBanks = 0;
}

int SPCH_GetBankPtrMemSize(int count)
{
    return count * sizeof(VOXBANKHDR*);
}

void SPCH_InitBankMem(int count, void* bankMem)
{
    VOXBANKHDR** banks = static_cast<VOXBANKHDR**>(bankMem);
    gNumBanks = count;
    gVoxBanks = banks;
    if (banks) {
        for (int i = 0; i < count; i++) {
            banks[i] = 0;
        }
    }
}

VOXBANKHDR* SPCH_GetBankPtr(int index)
{
    VOXBANKHDR* result = 0;

    if (gSPCH_Initialized == SN114LIB_INIT_MAGIC && gVoxBanks != 0 && index >= 0 && index < gNumBanks) { // ONLINE: a bank that was added
        result = gVoxBanks[index];
    }
    return result;
}

// A free place in the bank table, or -1.
int iSPCH_FindInsertPosition(void)
{
    int result = -1;
    int i;

    for (i = 0; i < gNumBanks; i++) {
        if (gVoxBanks[i] == 0) {
            result = i;
            break;
        }
    }
    return result;
}

int iSPCH_FindBank(unsigned short id)
{
    short i;

    if (gVoxBanks != 0) {
        for (i = 0; i < gNumBanks; i++) {
            if (gVoxBanks[i] != 0 && gVoxBanks[i]->id == id) {
                return i;
            }
        }
    }
    return -1;
}

int iSPCH_FindSubBank(unsigned short id, unsigned short subId)
{
    short i;

    if (gVoxBanks != 0) {
        for (i = 0; i < gNumBanks; i++) {
            if (gVoxBanks[i] != 0 && gVoxBanks[i]->id == id && gVoxBanks[i]->subId == subId) {
                return i;
            }
        }
    }
    return -1;
}

// Whether a bank has a row with this number.
int iSPCH_TestSubBankBounds(int bankIndex, unsigned int row)
{
    int result = 0;

    if (gVoxBanks != 0 && bankIndex >= 0) {
        VOXBANKHDR* bank = gVoxBanks[bankIndex];
        if (bank->limit != 0xFFFF) {
            result = row < bank->limit;
        }
    }
    return result;
}

void SPCH_FreeBank(int index)
{
    if (gVoxBanks != 0 && index >= 0 && index < gNumBanks) { // ONLINE
        gVoxBanks[index] = 0;
    }
}

// Notes that a sample has been played.
void iSPCHBank_AddToQueue(VOXBANKHDR* bank, int sample)
{
    unsigned int count = bank->count;
    int skip = 0;
    unsigned char* data;
    unsigned char* ring;
    unsigned char pos;

    if (count != 0) {
        data = bankData(bank);
        if (bank->flags & VOXBANK_CYCLED) {
            skip = (bank->width + 7) / 8 + 1;
        }
        ring = data + skip;
        pos = ring[0];
        if (pos < count) {
            ring[pos + 1] = sample;
        }
        pos++;
        if (!(pos < (unsigned int)bank->count)) {
            pos = 0;
        }
        ring[0] = pos;
    }
}

// How many samples ago a sample was played: 1 for the last one, 0 if it isn't in the queue any more.
int iSPCHBank_GetSampleTimeInQueue(VOXBANKHDR* bank, int sample)
{
    int count = bank->count;
    int result = 0;
    int skip;
    int pos;
    unsigned char* data;
    unsigned char* ring;

    if (count > 0) {
        data = bankData(bank);
        skip = 0;
        if (bank->flags & VOXBANK_CYCLED) {
            skip = (bank->width + 7) / 8 + 1;
        }
        ring = data + skip;
        pos = *ring++;
        for (int i = 0; i < count; i++) {
            pos--;
            if (pos < 0) {
                pos = count - 1;
            }
            if (ring[pos] == sample) {
                result = i + 1;
                return result;
            }
        }
    }
    return result;
}

// Marks this game's share of a cycled bank's samples as usable.
void iSPCH_SetCycleBits(VOXBANKHDR* bank)
{
    unsigned char* data = bankData(bank);
    int numparts = data[0];

    if (numparts > 0) {
        int width = bank->width;
        unsigned int part = static_cast<unsigned int>(gGameNum) % numparts;
        unsigned int first = part * width / numparts;
        unsigned int last = (part + 1) * width / numparts;
        int bit = first & 7;
        unsigned int byte = (first >> 3) + 1;
        int count = last - first;

        for (int i = 0; i < count; i++) {
            data[byte] |= 1 << bit;
            bit++;
            if (bit == 8) {
                bit = 0;
                byte++;
            }
        }
    }
}

// Takes a loaded bank, unless its repeat queue has already been used (its position isn't 0 or an entry isn't 0xFF).
int SPCH_AddBank(void* header)
{
    int result = -1;

    if (gVoxBanks != 0) {
        VOXBANKHDR* bank = static_cast<VOXBANKHDR*>(header);

        if (bank->count != 0) {
            unsigned char* data = bankData(bank);
            int skip = 0;
            if (bank->flags & VOXBANK_CYCLED) {
                skip = (bank->width + 7) / 8 + 1;
            }
            data += skip;
            if (data[0] != 0) {
                return result;
            }
            for (int i = 0; i < bank->count; i++) {
                if (data[i + 1] != 0xFF) {
                    return result;
                }
            }
        }
        result = iSPCH_FindInsertPosition();
        if (result >= 0) {
            if (bank->flags & VOXBANK_CYCLED) {
                iSPCH_SetCycleBits(bank);
            }
            gVoxBanks[result] = bank;
        }
    }
    return result;
}

} // namespace ssx::online::tricky::sound
