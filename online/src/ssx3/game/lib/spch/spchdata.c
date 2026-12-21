// Copied from SSX 3 (the decomp's src/lib/spch/spchdata.c).
// The speech library's globals, in a file with no code: FIFA 2005's linker map has them in libspchz.a(spchdata.o),
// in the same order as SSX 3's .data (between the other libraries' data and spchpick's) and .sdata (before
// spchevnt's).
#include "lib/spch/spchpriv.h"

SPCHCallback gCallbacks[5] = {0, 0, 0, 0, 0}; // [3]: the event rule callback, [4]: the reparm callback. PORT: was int[5]
SPCHExtVecs gExtVecs = {0, 0, 0}; // SPCH_GetExtVecs's table; [2] is the tick callback. PORT: was int[3]
UnkBankEntry gEventDats[8] = {{0}};
UnkVoiceState gVoxEvents = {{0}};
UnkEntry_00450660 gVoxInGame[8] = {{0}};
int gFilterSetting[8] = {0, 0, 0, 0, 0, 0, 0, 0};

int gSPCH_Initialized = 0;
VOXBANKHDR** gVoxBanks = 0;
int gNumBanks = 0;
void (*gSPCH_AddEvent)(int first, int count, ...) = 0;
int gClearCycle = 1;
int gGameNum = 0;
int gDataRate = 0;
int gPreLoadTicks = 0;
int gLastTick = 0;
unsigned short gLastSubTick = 0;
