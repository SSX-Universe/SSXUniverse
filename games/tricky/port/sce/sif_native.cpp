// The EE's link to the I/O processor (SIF), for EA's sound driver (snd/ps2/snddrv.cpp), which still talks to its
// IOP half through it. Natively there is no IOP: every call succeeds and nothing is on the other end, so the driver
// keeps its own state and plays nothing. TODO(step 3): the driver's IOP half natively, after SSX 3's port
// (games/ssx3/port/game/sound_*.cpp).
#include <string.h>

#include "../core/arena.h"

extern "C" {

// As the game's snddrv.h has them.
struct sceSifClientData {
    void* paddr;
    unsigned int pid;
    int tid;
    unsigned int mode;
    unsigned int command;
    void* buff;
    void* cbuff;
    void (*func)(void* arg);
    void* para;
    void* serve;
};
struct sceSifDmaData;

void sceSifSetCmdBuffer(void* buffer, int count) // sceSifSetCmdBuffer
{
    (void)buffer;
    (void)count;
}

void sceSifInitRpc(int mode) // sceSifInitRpc
{
    (void)mode;
}

// sceSifBindRpc: bound at once (serve set, which the driver waits for).
int sceSifBindRpc(sceSifClientData* client, unsigned int id, int mode)
{
    (void)mode;
    static int server;
    client->command = id;
    client->serve = &server;
    return 0;
}

void sceSifAddCmdHandler(int command, void (*handler)(void* packet, void* data), void* data)
{
    (void)command;
    (void)handler;
    (void)data;
}

// sceSifCallRpc: the IOP's reply is zeros.
int sceSifCallRpc(sceSifClientData* client, unsigned int number, unsigned int mode, void* send, int sendSize,
                  void* receive, int receiveSize, void (*endFunction)(void*), void* endParameter)
{
    (void)client;
    (void)number;
    (void)mode;
    (void)send;
    (void)sendSize;
    if (receive && receiveSize > 0) memset(receive, 0, (size_t)receiveSize);
    if (endFunction) endFunction(endParameter);
    return 0;
}

unsigned int sceSifSendCmd(int command, void* packet, int packetSize, void* src, void* dst, int size)
{
    (void)command;
    (void)packet;
    (void)packetSize;
    (void)src;
    (void)dst;
    (void)size;
    return 1;
}
unsigned int isceSifSendCmd(int command, void* packet, int packetSize, void* src, void* dst, int size)
{
    return sceSifSendCmd(command, packet, packetSize, src, dst, size);
}

// DMA to the IOP: done at once.
unsigned int sceSifSetDma(sceSifDmaData* transfer, int count)
{
    (void)transfer;
    (void)count;
    return 1;
}
unsigned int isceSifSetDma(sceSifDmaData* transfer, int count)
{
    return sceSifSetDma(transfer, count);
}
int sceSifDmaStat(unsigned int id)
{
    (void)id;
    return -1; // finished
}
int isceSifDmaStat(unsigned int id)
{
    return sceSifDmaStat(id);
}

int iFlushCache(int mode)
{
    (void)mode;
    return 0;
}

// IOP memory: stands in as the game's own.
void sceSifInitIopHeap(void) {}
void* sceSifAllocIopHeap(int size)
{
    return port::arena_alloc((size_t)size, 64);
}
int sceSifFreeSysMemory(void* mem)
{
    port::arena_free(mem);
    return 0;
}

int ps2sdk__sceSifLoadModule(const char* path, int argc, const char* argv)
{
    (void)path;
    (void)argc;
    (void)argv;
    return 1;
}

// The DTS encoder is left out (its unit isn't built): the port's output is plain PCM.
void SNDSYS_linkdtsencoder(void) {}

} // extern "C"
