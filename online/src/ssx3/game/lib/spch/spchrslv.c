// Copied from SSX 3 (the decomp's src/lib/spch/spchrslv.c).
#include "lib/spch/spchpriv.h"

void SPCH_GetEventDatInfo(VoxDat* bank, int* b8, int* b9);

/* SPCH_ClearMatchParmSettings, inlined. */
static __inline void UnkBank_setFlags(uint64_t key) {
    int i;

    for (i = 0; i < 8; i++) {
        VoxDat* bank = gEventDats[i].bank;
        if (bank != 0 && (unsigned int)gEventDats[i].value == key) {
            unsigned char* flags = (unsigned char*)bank + (((bank->count * 2 + 3) & 0xFFFFFFFC) + 0x18);
            int j;
            for (j = 0; j < gEventDats[i].bank->b12; j++) {
                flags[j] = 0xFF;
            }
        }
    }
}

int iSPCH_BindData(VoxDat* bank, unsigned int key) {
    int b8;
    int b9;
    int i;
    int ok = 0;

    if (*(unsigned short*)bank == 0xC03) { /* bank format id */
        SPCH_GetEventDatInfo(bank, &b8, &b9);
        for (i = 0; i < 8; i++) {
            if (gEventDats[i].bank != 0 && gEventDats[i].bank->b9 == b9 && gEventDats[i].bank->b8 == b8) {
                goto end;
            }
        }
        for (i = 0; i < 8; i++) {
            if (gEventDats[i].bank == 0) {
                gEventDats[i].bank = bank;
                gEventDats[i].value = key;
                ok = 1;
                break;
            }
        }
        UnkBank_setFlags(key);
    }
end:
    return ok;
}

void SPCH_ClearMatchParmSettings(uint64_t key) {
    int i;

    for (i = 0; i < 8; i++) {
        VoxDat* bank = gEventDats[i].bank;
        if (bank != 0 && (unsigned int)gEventDats[i].value == key) {
            unsigned char* flags = (unsigned char*)bank + (((bank->count * 2 + 3) & 0xFFFFFFFC) + 0x18);
            int j;
            for (j = 0; j < gEventDats[i].bank->b12; j++) {
                flags[j] = 0xFF;
            }
        }
    }
}

int SPCH_AddEventDB(void* a, unsigned int b) { /* PORT: a (the loaded event file) was an int */
    int result = 0;

    if (b < 8) {
        result = iSPCH_BindData((VoxDat*)a, b);
    }
    return result;
}

int SPCH_RemoveEventDB(int key, int value) {
    int i;

    if (key == 0) {
        return 0;
    }
    for (i = 0; i < 8; i++) {
        if (PS2_PTR2INT(gEventDats[i].bank) == key && gEventDats[i].value == value) {
            gEventDats[i].bank = 0;
            return 1;
        }
    }
    return 0;
}

int SPCH_ResolveData(int a) {
    return iSPCH_BindData(PS2_INT2PTR(VoxDat*, a), 0);
}
