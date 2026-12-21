// Copied from SSX 3 (the decomp's src/lib/spch/spchinit.c).
#include "lib/spch/spchpriv.h"

void* SPCH_GetExtVecs(void) {
    return &gExtVecs; /* PORT: a struct now (spchpriv.h) */
}

int SPCH_GetSampleDataRate(int width, int height, unsigned int mode) {
    int size = (width * height) / 8;

    switch (mode) {
    case 0:
        break;
    case 1:
        size = size / 10;
        break;
    case 2:
        size = size * 2 / 7;
        break;
    }
    return size;
}

void SPCH_Deinit(void) {
    if (gSPCH_Initialized == SN114LIB_INIT_MAGIC) {
        gSPCH_Initialized = 0;
        gCallbacks[0] = 0;
        gCallbacks[1] = 0;
        gCallbacks[2] = 0;
        iSPCH_DisposeBanks();
        iSPCH_InitEventDat();
    }
}

extern int gFilterSetting[];

int SPCH_Init(SPCHCallback a, int b, int c) { /* PORT: a (the sample request callback) was an int */
    int i;
    int64_t j;

    gCallbacks[0] = a;
    gDataRate = c;
    gCallbacks[1] = 0;
    gCallbacks[2] = 0;
    gExtVecs.spchAbortMessage = 0; /* PORT: fields of the struct (were [0] to [2]) */
    gExtVecs.spchPrint = 0;
    gExtVecs.spchGetTick = 0;
    gSPCH_AddEvent = SPCH_AddEventV;
    gGameNum = b;
    iSPCH_InitRandom(b);
    iSPCH_InitSentenceChoice();
    SPCH_SetPreLoadTicks(0);
    for (i = 7; i >= 0; i--) {
        gFilterSetting[i] = 0;
    }
    iSPCH_InitEventDat();
    for (j = 0; j < 8; j++) {
        gVoxInGame[(int)j].id = 0xFFFF;
        gVoxInGame[(int)j].value = 0;
    }
    iSPCH_InitBanks();
    iSPCH_InitEventQueue();
    gSPCH_Initialized = SN114LIB_INIT_MAGIC;
    return 1;
}

void SPCH_InitRuleCallbacks(SPCHCallback a, SPCHCallback b) { /* PORT: were ints */
    if (gSPCH_Initialized == SN114LIB_INIT_MAGIC) {
        gCallbacks[1] = a;
        gCallbacks[2] = b;
    }
}

void SPCH_InitReparmCallback(SPCHCallback a) { /* PORT: was an int */
    if (gSPCH_Initialized == SN114LIB_INIT_MAGIC) {
        gCallbacks[4] = a;
    }
}

void SPCH_InitEventRuleCallback(SPCHCallback a) { /* PORT: was an int */
    if (gSPCH_Initialized == SN114LIB_INIT_MAGIC) {
        gCallbacks[3] = a;
    }
}

void iSPCH_InitInGame(void) {
    int64_t i;

    for (i = 0; i < 8; i++) {
        gVoxInGame[(int)i].id = 0xFFFF;
        gVoxInGame[(int)i].value = 0;
    }
}
