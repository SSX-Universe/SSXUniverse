// Copied from SSX (2000)'s decomp (lib/spch/spchinit.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::ssx1::sound {
void SPCH_Deinit(void)
{
    if (gSPCH_Initialized == SN114LIB_INIT_MAGIC) {
        gSPCH_Initialized = 0;
        gSampleRequestCallback = 0;
        gGetRuleCallback = 0;
        gSetRuleCallback = 0;
        gEventRuleCallback = 0;
        SPCH_FreeBankTable();
        iSPCH_InitEventDat();
    }
}

void iSPCH_InitInGame(void)
{
    for (long long i = 0; i < SPCH_MAXCHANNELS; i++) {
        gVoxInGame[(int)i].id = -1;
        gVoxInGame[(int)i].repeats = 0;
    }
}

// The bytes that a second of samples takes, by the way they are packed.
int SPCH_GetSampleDataRate(int sampleRate, int sampleBits, unsigned int mode)
{
    int size = (sampleRate * sampleBits) / 8;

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

void SPCH_InitRuleCallbacks(int (*a)(int, int, int), void (*b)(int, int, int))
{
    if (gSPCH_Initialized == SN114LIB_INIT_MAGIC) {
        gGetRuleCallback = a;
        gSetRuleCallback = b;
    }
}

void SPCH_InitReparmCallback(int (*callback)(int, int*))
{
    if (gSPCH_Initialized == SN114LIB_INIT_MAGIC) {
        gReparmCallback = callback;
    }
}

void SPCH_InitEventRuleCallback(int (*callback)(int))
{
    if (gSPCH_Initialized == SN114LIB_INIT_MAGIC) {
        gEventRuleCallback = callback;
    }
}

int SPCH_InitBankTable(int count)
{
    long long result = 0;

    if (gSPCH_Initialized == SN114LIB_INIT_MAGIC) {
        if (SPCH_InitBankMem(count)) {
            result = 1;
        }
    }
    return result;
}

int SPCH_Init(int (*sampleRequest)(SamplePlayInfo*), int gameSeed, int sampleDataRate)
{
    gSampleRequestCallback = sampleRequest;
    gDataRate = sampleDataRate;
    gGameNum = gameSeed;
    gGetRuleCallback = 0;
    gSetRuleCallback = 0;
    gEventRuleCallback = 0;
    iSPCH_InitRandom(gameSeed);
    iSPCH_InitSentenceChoice();
    SPCH_SetPreLoadTicks(0);
    gFilterSetting = SPCHFILTER_NONE;
    iSPCH_InitEventDat();
    iSPCH_InitInGame();
    SPCH_ResetBankTable();
    iSPCH_InitEventQueue();
    gSPCH_Initialized = SN114LIB_INIT_MAGIC;
    return 1;
}

void SPCH_ResetBankTable(void)
{
    gVoxBanks = 0;
    gNumBanks = 0;
}

void SPCH_FreeBankTable(void)
{
    if (gVoxBanks) {
        spchFree(gVoxBanks);
    }
    gVoxBanks = 0;
    gNumBanks = 0;
}

// The unit's small variables.
int (*gSampleRequestCallback)(SamplePlayInfo* info) = 0;
int (*gGetRuleCallback)(int event, int rule, int value) = 0;
void (*gSetRuleCallback)(int event, int rule, int value) = 0;
int (*gReparmCallback)(int attempt, int* data) = 0;
int (*gEventRuleCallback)(int key) = 0;
int gSPCH_Initialized = 0;
int gDataRate = 0;

} // namespace ssx::online::ssx1::sound
