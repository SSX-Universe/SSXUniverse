// Copied from SSX (2000)'s decomp (lib/spch/spchbank.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"
#include "filecheck.h"

namespace ssx::online::ssx1::sound {
// Allocates the bank table once. Returns it.
VOXBANKHDR** SPCH_InitBankMem(int count)
{
    if (gVoxBanks == 0) {
        gNumBanks = count;
        gVoxBanks = static_cast<VOXBANKHDR**>(spchAlloc("spch banks", count * static_cast<int>(sizeof(VOXBANKHDR*))));
        if (gVoxBanks != 0) {
            for (int i = 0; i < gNumBanks; i++) {
                gVoxBanks[i] = 0;
            }
        }
    }
    return gVoxBanks;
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

// The place of the bank with this id, or -1.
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

// Whether a bank has a row with this number.
int iSPCH_TestSubBankBounds(int index, int value)
{
    int result = 0;

    if (gVoxBanks != 0 && index >= 0 && index < gNumBanks && gVoxBanks[index]) { // ONLINE: of those there are
        VOXBANKHDR* bank = gVoxBanks[index];
        if (bank->limit != 0xFFFF && value >= 0) {
            result = value < bank->limit;
        }
    }
    return result;
}

void SPCH_FreeBank(int index)
{
    if (gVoxBanks != 0 && index >= 0 && index < gNumBanks) { // ONLINE: and only one that was taken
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

// How many samples ago this one was played, 1 for the last one, or 0 when the queue doesn't have it.
// Tried break for the return in the loop: much worse.
int iSPCHBank_GetSampleTimeInQueue(VOXBANKHDR* bank, int sample)
{
    int count = bank->count;
    int result = 0;
    int skip;
    int idx;
    unsigned char* data;
    unsigned char* ring;

    if (count > 0) {
        data = bankData(bank);
        skip = 0;
        if (bank->flags & VOXBANK_CYCLED) {
            skip = (bank->width + 7) / 8 + 1;
        }
        ring = data + skip;
        idx = *ring++;
        for (int i = 0; i < count; i++) {
            idx--;
            if (idx < 0) {
                idx = count - 1;
            }
            if (ring[idx] == sample) {
                result = i + 1;
                goto done;
            }
        }
    }
done:
    return result;
}

// Marks this game's share of a cycled bank's samples as usable.
void iSPCH_SetCycleBits(VOXBANKHDR* bank)
{
    unsigned char* data = bankData(bank);
    int n = data[0];

    if (n > 0) {
        int width = bank->width;
        int part = gGameNum % n;
        int first = part * width / n;
        int last = (part + 1) * width / n;
        int count = last - first;
        int byte = first / 8 + 1;
        int bit = first % 8;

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

    if (gVoxBanks != 0 && header && ValidSpeechBank(header, FILE_datasize(header))) { // ONLINE: only a whole one
        VOXBANKHDR* bank = static_cast<VOXBANKHDR*>(header);

        if (bank->count != 0) {
            unsigned char* data = bankData(bank);
            int skip = 0;
            if (bank->flags & VOXBANK_CYCLED) {
                skip = (bank->width + 7) / 8 + 1;
            }
            unsigned char* ring = data + skip;
            if (ring[0] != 0) {
                goto out;
            }
            int count = bank->count;
            for (int i = 0; i < count; i++) {
                if (ring[i + 1] != 0xFF) {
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
out:
    return result;
}

// The unit's small variables.
VOXBANKHDR** gVoxBanks = 0;
int gNumBanks = 0;
int gGameNum = 0;

} // namespace ssx::online::ssx1::sound
