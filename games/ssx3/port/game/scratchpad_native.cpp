// The scratchpad (replaces render/ps2scratchpad.cpp, and the scratchpad and GIF parts of render/dmautil.cpp).
//
// The PS2's scratchpad is 16 KB of fast RAM at 0x70000000 that the renderer fills and empties by DMA (toSPR and
// fromSPR), polling the DMA controller's registers until a transfer is done. Natively the scratchpad is an
// ordinary 16 KB buffer, a "transfer" is a copy that has finished when it returns, and there is nothing to wait
// for. tScratchpadRing keeps its exact layout and logic otherwise, so the texture and draw code that hands out and
// flushes its buffers (render/bxps2tex.cpp, bxps2ds.cpp, ...) is unchanged.
#include <string.h>

#include "../core/log.h"
#include "render/ps2scratchpad.h"

namespace {

// The scratchpad itself: 16 KB, quadword aligned (the PS2's is 0x70000000-0x70003FFF).
alignas(64) char g_scratchpad[0x4000];

} // namespace

// The ring (render/vifpacket.cpp defines gScratchpadRing; its constructor calls SetMode(3)).
tScratchpadRing* SPRMan = &gScratchpadRing;

// Switches the ring to a mode (its buffer count and size, in quadwords) and lays the buffers out in the scratchpad;
// what is left over after them is the work area loadScratchpad/storeScratchpad copy through.
void tScratchpadRing::SetMode(int mode)
{
    if (Unknown00 == mode) {
        return;
    }
    Unknown00 = mode;
    switch (mode) {
    case 1: BufferCount = 1; break;
    case 2:
    case 3:
    case 4:
    case 5: BufferCount = 2; break;
    case 6:
    case 7: BufferCount = 3; break;
    }
    Unknown08 = 0;
    mDMABlock = 0;
    switch (mode) {
    case 1: mBlockSize = 0x400; break;
    case 2: mBlockSize = 0x200; break;
    case 3: mBlockSize = 0x1C0; break;
    case 4: mBlockSize = 0x180; break;
    case 6: mBlockSize = 0x140; break;
    case 5:
    case 7: mBlockSize = 0x100; break;
    }
    for (int i = 0; i < BufferCount; i++) {
        mBlockAddr[i] = g_scratchpad + mBlockSize * i * 16;
        DestAddrs[i] = 0;
        Sizes[i] = 0;
    }
    int total = mBlockSize * BufferCount;
    gpScratchpadWork = total < 0x400 ? g_scratchpad + total * 16 : nullptr;
}

char* tScratchpadRing::GetBuffer(char* dest, int size, int flags)
{
    (void)flags; // bit 2 waited for the previous copy out; copies finish at once here
    if (size < 0) {
        size = mBlockSize;
    } else {
        size >>= 4;
    }
    int slot = Unknown08++;
    Unknown08 %= BufferCount;
    DestAddrs[slot] = dest;
    Sizes[slot] = size;
    return mBlockAddr[slot];
}

char* tScratchpadRing::Load(char* source, int size, int flags)
{
    char* buffer = GetBuffer(source, size, 0);
    dmaToScratchpad(source, buffer, size >> 4, flags);
    return buffer;
}

char* tScratchpadRing::FlushAll(int flags)
{
    return Flush(Sizes[mDMABlock] << 4, flags);
}

char* tScratchpadRing::Flush(int size, int flags)
{
    if (size == 0) {
        char* dest = DestAddrs[mDMABlock];
        Next();
        return dest;
    }
    size >>= 4;
    dmaFromScratchpad(mBlockAddr[mDMABlock], DestAddrs[mDMABlock], size, flags);
    char* end = DestAddrs[mDMABlock] + (size << 4);
    mDMABlock = (mDMABlock + 1) % BufferCount;
    return end;
}

char* tScratchpadRing::FlushTo(char* end, int flags)
{
    int size = (int)(end - mBlockAddr[mDMABlock]);
    return Flush(size + (-size & 0xF), flags);
}

void tScratchpadRing::Next()
{
    mDMABlock = (mDMABlock + 1) % BufferCount;
}

char* tScratchpadRing::GetDestEnd(char* end)
{
    int size = (int)(end - mBlockAddr[mDMABlock]);
    return DestAddrs[mDMABlock] + ((size + (-size & 0xF)) >> 4 << 4);
}

void* loadScratchpad(void* ptr, int size, int mode)
{
    dmaToScratchpad(ptr, gpScratchpadWork, size >> 4, mode);
    return gpScratchpadWork;
}

void storeScratchpad(void* ptr, int size, int mode)
{
    dmaFromScratchpad(gpScratchpadWork, ptr, size >> 4, mode);
}

// The toSPR and fromSPR "DMA": copies of qwc quadwords, finished on return.
void dmaToScratchpad(void* madr, void* sadr, int qwc, int flags)
{
    (void)flags;
    if (qwc > 0 && madr && sadr) {
        memmove(sadr, madr, (size_t)qwc * 16);
    }
}

void dmaFromScratchpad(void* sadr, void* madr, int qwc, int flags)
{
    (void)flags;
    if (qwc > 0 && madr && sadr) {
        memmove(madr, sadr, (size_t)qwc * 16);
    }
}

// Nothing is ever in flight.
void waitFromScratchpad() {}
void waitToScratchpad() {}

// A GIF DMA sent GS packets to the GS. There is no GS: the native renderer draws through GL
// (port/game/graphics_*.cpp), so a packet sent this way is dropped. Its only remaining caller is the lens-flare
// z-buffer sampler (visualfx/ps2lensfx.cpp), whose callback the native renderer never calls.
void sendGifDma(void* data, int qwc, int flags)
{
    (void)data;
    (void)qwc;
    (void)flags;
    static bool warned = false;
    if (!warned) {
        warned = true;
        PORT_LOGW("sendGifDma: GS packets aren't drawn natively (dropped)");
    }
}
