// Copied from SSX Tricky's decomp (lib/spch/spchdata.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::tricky::sound {
// The speech library's globals, in a file without code (doc/evidence/data_only_units.md).

int gSPCH_Initialized = 0;
VOXBANKHDR** gVoxBanks = 0;
int gNumBanks = 0;
void (*gSPCH_AddEvent)(int first, int count, ...) = 0;
int gClearCycle = 1;
SpchCallbacks gCallbacks = { 0 };
unsigned int (*gExtVecs[3])(void) = { 0 }; // only the last is called, the clock; the type of the others is a guess
EventDat gEventDats[SPCH_MAXEVENTDATS] = { { 0 } };
VoxEvents gVoxEvents = { { 0 } };
VoxInGame gVoxInGame[SPCH_MAXCHANNELS] = { { 0 } };
int gGameNum = 0;
int gDataRate = 0;
int gFilterSetting[SPCH_MAXCHANNELS] = { 0 };
int gPreLoadTicks = 0;
unsigned int gLastTick = 0;
unsigned short gLastSubTick = 0;

} // namespace ssx::online::tricky::sound
