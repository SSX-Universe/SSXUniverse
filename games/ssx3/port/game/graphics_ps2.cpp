// What the still-compiled PS2 render units link against now that render/ps2graphicsman.cpp is left out.
//
// render/bxps2deferman.cpp, render/vifpacket.cpp, render/ps2bezierman.cpp, render/ps2glow.cpp,
// inline/ps2graphicsman_396B40.cpp and visualfx/ps2*.cpp build VIF packets that call VU1 microprograms by their VU
// address (a D_xxx symbol whose address is the program's place in VU1 micro memory, taken >> 3) or chain to the DMA
// lists that upload them (D_0042E590 ...). The programs are not part of the decomp and the native renderer never
// sends these packets, so the labels only need to exist: each is a small block of zeros. Nothing reads through them.
//
// The EE cache operations are no-ops: there is no separate data cache to write back for a DMA engine, and no
// uncached alias of memory. sceGsSyncPath (wait for the GS paths to drain) has nothing to wait for.
#include "common.h"
#include "eekernel.h"
#include "libgraph.h"

// VU1 microprogram addresses (absolute symbols in retail; placeholders natively).
char D_70[16];
char D_80[16];
char D_610_1[16];
char D_648_1[16];
char D_680_1[16];
char D_6B8[16];
char D_700[16];
char D_748[16];
char D_790[16];
char D_7D8[16];
char D_820[16];
char D_868[16];
char D_8A0[16];
char D_8D8[16];
char D_910[16];
char D_930_1[16];
char D_948[16];
char D_980[16];
char D_9A0[16];
char D_A38[16];
char D_B00[16];
char D_B68[16];
char D_C48_1[16];
char D_CF0_1[16];
char D_1150[16];
char D_1460[16];
char D_2270[16];
char D_22C8[16];
char D_2320[16];
char D_2358[16];
char D_2400[16];

// The DMA lists that upload and start the defer manager's VU1 programs, one per draw type
// (cPS2DeferManager::WriteVu1ProgramSetup calls them). Placeholders natively.
char D_0042E590[16]; // type 1
char D_00430A80[16]; // type 2
char D_00435BD0[16]; // type 3
char D_00439A40[16]; // type 4
char D_0043B3F0[16]; // type 5
char D_00434990[16]; // types 6 and 7

extern "C" {

void FlushCache(int operation) {}

void SyncDCache(void* start, void* end) {}

void InvalidDCache(void* start, void* end) {}

int sceGsSyncPath(int mode, unsigned short timeout)
{
    return 0;
}

} // extern "C"
