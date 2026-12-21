// Copied from SSX 3 (the decomp's src/include/snd.h).
#ifndef LIB_SPCH_SPCH_H
#define LIB_SPCH_SPCH_H

namespace ssx::online::ssx3::game {

// The speech library's (lib/spch, which is C).
extern "C" {
struct SPCHType_ExtVecs {
    /* 0x00 */ void (*spchAbortMessage)(const char*, ...);
    /* 0x04 */ int (*spchPrint)(const char*, ...);
    /* 0x08 */ int (*spchGetTick)();
};
int SPCH_MakeEventSpec(int type, int unknown, int id);
extern void (*gSPCH_AddEvent)(int header, int numArgs, ...);
void SPCH_FreeBank(int bankHandle);
int SPCH_Choose(int inChannel);
int SPCH_Play(int inChannel);
int SPCH_AddBank(void* bankHdr); // takes a loaded .hdr file; returns the bank handle, or -1
void SPCH_AddEventDB(void* dataFile, int channel);
SPCHType_ExtVecs* SPCH_GetExtVecs(void);
int SPCH_GetSampleDataRate(int sampleRate, int sampleBits, int type);
void SPCH_Deinit(void);
void SPCH_Init(int (*sampleRequest)(const void*), int gameSeed, int sampleDataRate); // PORT: the request is a pointer
int SPCH_GetBankPtrMemSize(int numBanks);
void SPCH_InitBankMem(int numBanks, void* bankMem);
void SPCH_ClearEventQueue(void);
}

} // namespace ssx::online::ssx3::game

#endif /* LIB_SPCH_SPCH_H */
