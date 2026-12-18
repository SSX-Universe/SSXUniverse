// The rest of the PS2 SDK the game calls, done natively or answered as "not there":
// - the clock and system configuration (libscf, sceCdReadClock): the platform's clock, English, 24-hour time;
// - libmpeg (the movies): PORT TODO, a native MPEG-2 decoder; until then each movie ends at once;
// - the USB keyboard driver (libusbkb): no keyboards; the game's keyboard library (lib/usbkbd) sees none;
// - SIF RPC and DirtySock's IOP link (dirtysock/rpc-e, left out): there is no IOP and no network adapter, so
//   online play reports the network as down;
// - the DNAS overlay's import table;
// - the hand-written copy routine the sound library uses, and libc's _exit.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <chrono>

#include "../core/log.h"
#include "libmpeg.h"
#include "libmrpc.h"
#include "libscf.h"
#include "sifrpc.h"

namespace {

unsigned char bcd(int v)
{
    return (unsigned char)(((v / 10) << 4) | (v % 10));
}

void clock_now(sceCdCLOCK* clock, bool local)
{
    time_t t = time(nullptr);
    struct tm tmv;
#ifdef _WIN32
    local ? localtime_s(&tmv, &t) : gmtime_s(&tmv, &t);
#else
    local ? localtime_r(&t, &tmv) : gmtime_r(&t, &tmv);
#endif
    clock->stat = 0;
    clock->second = bcd(tmv.tm_sec);
    clock->minute = bcd(tmv.tm_min);
    clock->hour = bcd(tmv.tm_hour);
    clock->pad = 0;
    clock->day = bcd(tmv.tm_mday);
    clock->month = bcd(tmv.tm_mon + 1);
    clock->year = bcd(tmv.tm_year % 100);
}

const auto g_start = std::chrono::steady_clock::now();

} // namespace

extern "C" {

// ---- clock and system configuration --------------------------------------------------------------------------

// The drive's clock (Japan time on a PS2; the game converts it with sceScfGetLocalTimefromRTC): here UTC, which
// the two conversions below turn into local time and back.
int sceCdReadClock(sceCdCLOCK* clock)
{
    clock_now(clock, false);
    return 1;
}

void sceScfGetLocalTimefromRTC(sceCdCLOCK* clock)
{
    clock_now(clock, true);
}

void sceScfGetGMTfromRTC(sceCdCLOCK* clock)
{
    clock_now(clock, false);
}

// The console's settings: digital audio out off, English (1), date as YYYY/MM/DD (0), 24-hour clock (0).
int sceScfGetSpdif(void) { return 0; }
int sceScfGetLanguage(void) { return 1; }
int sceScfGetDateNotation(void) { return 0; }
int sceScfGetTimeNotation(void) { return 0; }

// ---- libmpeg ------------------------------------------------------------------------------------------------

// PORT TODO: decode the movies natively. For now the decoder reports the end of the stream straight away, so
// each movie (the EA logo, the intro, the sponsor reels) is skipped.
void sceMpegInit(void) {}
void sceMpegCreate(void* mpeg, void* work, int size)
{
    (void)mpeg;
    (void)work;
    (void)size;
    PORT_LOGW("movies are skipped (no MPEG decoder yet)");
}
void func_00402C08(void* mpeg, int type, int (*callback)(void*, void*, void*), void* arg)
{
    (void)mpeg;
    (void)type;
    (void)callback;
    (void)arg;
}
void sceMpegAddBs(void* mpeg, void* data, int size)
{
    (void)mpeg;
    (void)data;
    (void)size;
}
void sceMpegGetPicture(void* mpeg, void* data, int macroblocks)
{
    (void)mpeg;
    (void)data;
    (void)macroblocks;
}
int sceMpegIsEnd(void* mpeg)
{
    (void)mpeg;
    return 1;
}

// ---- the USB keyboard driver (libusbkb) ------------------------------------------------------------------------

// sceUsbKbInit: fails, so the keyboard library has no keyboards. PORT TODO: map the PC keyboard for chat.
int func_0040C028(int* count)
{
    if (count) {
        *count = 0;
    }
    return -1;
}
void func_0040C220() {}
int func_0040C2E8(void* buffer) { (void)buffer; return -1; }
int func_0040C390(int keyboard, struct tKbRead* read) { (void)keyboard; (void)read; return -1; }
int func_0040C550(int keyboard, int mode) { (void)keyboard; (void)mode; return -1; }
int func_0040C628(int keyboard, int mode) { (void)keyboard; (void)mode; return -1; }
int func_0040C728(int keyboard, int unknown1, int unknown2) { (void)keyboard; (void)unknown1; (void)unknown2; return -1; }
int func_0040C770(int keyboard, int unknown) { (void)keyboard; (void)unknown; return -1; }
int func_0040C7C0(int keyboard, int mode) { (void)keyboard; (void)mode; return -1; }
int func_0040C810(int mode, int* result)
{
    (void)mode;
    if (result) {
        *result = -1;
    }
    return -1;
}
int func_0040D268(int shift, int modifiers, int led, int key)
{
    (void)shift;
    (void)modifiers;
    (void)led;
    (void)key;
    return 0;
}
int func_0040D430(int keyboard, int mode) { (void)keyboard; (void)mode; return -1; }
int func_0040D4A0(int keyboard) { (void)keyboard; return -1; }

// ---- SIF RPC --------------------------------------------------------------------------------------------------

// sceSifBindRpc and friends: no IOP server answers. The only users are the voice-chat RPC (lib/ioprpc) and the
// online modules, which start only with a network adapter.
int func_00426B48(struct sceSifClientData* client, unsigned int id, unsigned int mode)
{
    (void)client;
    (void)id;
    (void)mode;
    return -1;
}
int sceSifCallRpc(struct sceSifClientData* client, unsigned int number, unsigned int mode, void* send, int sendSize,
                  void* receive, int receiveSize, void (*end)(void*), void* endArg)
{
    (void)client;
    (void)number;
    (void)mode;
    (void)send;
    (void)sendSize;
    if (receive && receiveSize > 0) {
        memset(receive, 0, (size_t)receiveSize);
    }
    if (end) {
        end(endArg);
    }
    return 0;
}
int sceSifCheckStatRpc(struct sceSifClientData* client)
{
    (void)client;
    return 0;
}
void sceSifMInitRpc(unsigned int mode) { (void)mode; }
void sceSifMExitRpc(void) {}
int sceSifRebootIop(const char* image)
{
    (void)image;
    return 1;
}
int sceSifSyncIop(void) { return 1; }

// ---- DirtySock's IOP link (replaces dirtysock/rpc-e.c) -----------------------------------------------------------

// The network stack ran on the IOP. With no network adapter (the PS2's needed one too) DirtySock's calls fail and
// the game reports the network as unavailable. PORT TODO: a native network layer, if online play comes back.
typedef struct RpcCallT RpcCallT;
void RpcStartEE(int arg) { (void)arg; }
int RpcAliveEE(void) { return 0; }
int RpcBind(RpcCallT* pCall, int iModule, int iCommand)
{
    (void)pCall;
    (void)iModule;
    (void)iCommand;
    return -1;
}
int RpcCall(RpcCallT* pCall, int iFlags, int iArg0, int iArg1, int iArg2, int iArg3, int iArg4, int iArg5, int iArg6,
            int* pResult)
{
    (void)pCall;
    (void)iFlags;
    (void)iArg0;
    (void)iArg1;
    (void)iArg2;
    (void)iArg3;
    (void)iArg4;
    (void)iArg5;
    (void)iArg6;
    if (pResult) {
        *pResult = -1;
    }
    return -1;
}
int RpcDone(void) { return 1; }
int RpcSync(void) { return 0; }
int RpcPeek(void* buffer, int* size)
{
    (void)buffer;
    if (size) {
        *size = 0;
    }
    return 0;
}
void RpcBuffer(void* buffer, int length)
{
    (void)buffer;
    (void)length;
}
// Milliseconds since start.
unsigned int RpcElapsed()
{
    return (unsigned int)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - g_start)
        .count();
}

// ---- DNAS ------------------------------------------------------------------------------------------------------

// The DNAS overlay's import table and its end marker (dirtydnas.c takes the table's size as their distance). DNAS
// authenticated the disc to Sony's servers for online play, which no longer exist; the table is left empty.
char _dnasimports[16] = {0};
void _dnasimportsend__Fv(void) {}

// ---- small routines ---------------------------------------------------------------------------------------------

// The sound library's copy routine (hand-written asm at 0x3C51E8 in retail): a plain copy.
void SNDI_memcpy(void* dest, const void* source, int size)
{
    if (size > 0) {
        memmove(dest, source, (size_t)size);
    }
}

// libc's _exit, which PATH's fatal error path ends in.
void func_00411310(int unknown)
{
    PORT_LOGE("PATH: fatal error (exit %d)", unknown);
    abort();
}

} // extern "C"
