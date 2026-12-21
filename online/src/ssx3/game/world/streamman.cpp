// Copied from SSX 3 (the decomp's src/world/streamman.cpp).
#include "common.h"
#include "outside.h"
#include "world/streamman.h"
#include "world/worldcache.h"
#include <stdio.h>

namespace ssx::online::ssx3::game {

// This unit's .sdata string literals (global char arrays in retail; decompiled code refers to some by their D_
// names, so they stay defined).
char D_004A47D8[] = "|%s%s";
char D_004A47E0[] = ".ssb";

cStreamMan::cStreamMan()
{
    m_BxChunkResourceID.m_ID = 0xFFFFFFFF;
    int needed = STREAM_overhead(2, 1, 1) + 0x18000;
    needed += 0x50000;
    int size = ps2_min(needed, 0x80000);
    m_streamBuffer = new char[size];
    m_streamHandle = STREAM_create(2, 1, 1, m_streamBuffer, size);
    m_streamRequest = 0;
    m_pDecompressBuffer = new char[0x14000];
    reset();
}

cStreamMan::~cStreamMan()
{
    // A half-read chunk of the shared section (0xFF) is freed here.
    if (m_pBxChunkMemHandle && m_uiBxChunkSizeLeft && m_BxChunkResourceID.m_Section == 0xFF) {
        onlineDelete(m_pBxChunkMemHandle);
    }
    reset();
    purge();
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
int cStreamMan::_NULLCHUNK = -1;

bool cStreamMan::init(const char* fileName, cWorldCache* worldCache)
{
    mp_WorldCache = worldCache;
    sprintf(m_filename, "|%s%s", fileName, ".ssb");
    return true;
}

void cStreamMan::reset()
{
    m_ActiveHull = -1;
    m_uiNumHullChunk = 0;
    m_filename[0] = 0;
    m_bActive = false;
    m_uiBxChunkSizeLeft = 0;
    m_pBxChunkMemHandle = 0;
    m_pBxChunkMemPtr = 0;
    m_bBxChunkWriteEnable = false;
    m_bBxNullChunk = false;
    m_bAllocFailed = false;
    m_iDecompressSizeLeft = 0;
    m_pDecompressDataLeft = 0;
    limitBandWidth(true);
    setBandWidthLimit(0x19000);
}

void cStreamMan::purge()
{
    STREAM_destroy(m_streamHandle);
    if (m_streamBuffer)
    {
        delete[] m_streamBuffer;
    }
    if (m_pDecompressBuffer)
    {
        delete[] m_pDecompressBuffer;
    }
}

// Queues a hull's chunks to be streamed in, unless a request is already running.
bool cStreamMan::addStreamRequest(unsigned int hull, unsigned int numHullChunk, unsigned int offset)
{
    if (m_bActive) {
        return false;
    }
    m_streamRequest = STREAM_queuefile(m_streamHandle, m_filename, offset, 'DNEC');
    if (m_streamRequest == 0) {
        return false;
    }
    m_bActive = true;
    m_ActiveHull = hull;
    m_uiNumHullChunk = numHullChunk;
    m_iCarrySize = 0;
    m_bBxNullChunk = false;
    m_iLastTimerTick = 0;
    m_fTicksLeft = 0.0f;
    return true;
}

void cStreamMan::cancelStreamRequest(unsigned int hull)
{
    if (m_bActive)
    {
        STREAM_cancelrequest(m_streamHandle, m_streamRequest);
        m_bActive = false;
        m_ActiveHull = -1;
    }
}

void cStreamMan::setBandWidthLimit(int bytesPerSecond)
{
    // At least 0x8000 bytes per second.
    int rate = bytesPerSecond < 0x8000 ? 0x8000 : bytesPerSecond;
    m_iDataRatePerSecond = rate;
    // Timer ticks to spend on each 32 KB chunk.
    m_fTicksPerChunk = (float)cAppMan::TheAppMan->TimerHz / ((float)rate * (1.0f / 32768.0f));
}

// Unpacks and processes the chunks that have arrived: one per time slice while the bandwidth is limited.
void cStreamMan::update()
{
    if (!m_bActive) {
        return;
    }
    if (m_bAllocFailed) {
        if (!processChunk(m_iDecompressSizeLeft, m_pDecompressDataLeft)) {
            return;
        }
    }
    if (m_bLimitBandWidth) {
        int tick = cAppMan::TheAppMan->TimerTick;
        if (m_iLastTimerTick != tick) {
            m_fTicksLeft -= tick - m_iLastTimerTick;
            m_iLastTimerTick = tick;
        }
        if (m_fTicksLeft > 0.0f) {
            return;
        }
    }
    unsigned char* chunk = STREAM_get(m_streamHandle);
    while (chunk) {
        m_fTicksLeft = m_fTicksPerChunk;
        // The little-endian size after the chunk's tag counts the 8-byte header.
        int size = (chunk[7] << 24) | (chunk[6] << 16) | (chunk[5] << 8) | chunk[4];
        m_iDecompressSizeLeft =
            decompressChunk(m_pDecompressBuffer, size - 8, reinterpret_cast<const char*>(chunk + 8));
        STREAM_release(m_streamHandle, chunk);
        m_pDecompressDataLeft = m_pDecompressBuffer;
        if (!processChunk(m_iDecompressSizeLeft, m_pDecompressDataLeft)) {
            m_bAllocFailed = true;
            return;
        }
        if (m_bLimitBandWidth) {
            break;
        }
        chunk = STREAM_get(m_streamHandle);
    }
    if (STREAM_isendofstream(m_streamHandle)) {
        mp_WorldCache->signalPageLoadComplete(m_ActiveHull);
        m_bActive = false;
        m_ActiveHull = -1;
    }
}

// Unpacks a compressed chunk and returns its unpacked size.
int cStreamMan::decompressChunk(char* dst, int dstSize, const char* src)
{
    return onlineUnpack(src, dstSize, dst, 0x14000); // ONLINE: dstSize is how much there is of src; the buffer is 0x14000
}

// Feeds size bytes of decompressed stream data at data through the chunk parser: each chunk header asks the world
// cache for memory, then the chunk's data is copied into it and submitted once complete. A header split across
// calls is carried over. False when the cache is out of memory; the next call retries the same chunk.
bool cStreamMan::processChunk(int& size, char*& data)
{
    while (size >= 8 || (size > 0 && m_uiBxChunkSizeLeft != 0) || m_bAllocFailed) {
        if (m_bAllocFailed) {
        m_pBxChunkMemHandle = mp_WorldCache->addBxStreamDataTest(m_ActiveHull,
                                                                 static_cast<eBxStreamDataType>(m_BxChunkDataType),
                                                                 m_BxChunkResourceID, m_uiBxChunkSizeLeft);
        if (m_pBxChunkMemHandle == ps2_ptr_cast<char*>(-1)) {
            return false;
        }
            m_bAllocFailed = false;
        if (m_pBxChunkMemHandle != 0) {
            m_pBxChunkMemPtr = m_pBxChunkMemHandle;
            m_bBxChunkWriteEnable = true;
        } else {
            m_bBxChunkWriteEnable = false;
            if (m_uiBxChunkSizeLeft == 0) {
                m_bBxNullChunk = true;
            }
        }
        } else if (m_uiBxChunkSizeLeft == 0) {
            if (m_iCarrySize != 0) {
                tStreamChunk chunk;
                char* dst = reinterpret_cast<char*>(&chunk);
                int i;
                for (i = 0; i < m_iCarrySize; i++) {
                    dst[i] = m_sCarryData[i];
                }
                for (i = m_iCarrySize; i < 8; i++) {
                    dst[i] = *data++;
                    size--;
                }
                m_BxChunkDataType = chunk.Unknown00;
                m_BxChunkResourceID = chunk.m_RID;
                m_uiBxChunkSizeLeft = chunk.Unknown01;
                m_iCarrySize = 0;
            } else {
                tStreamChunk chunk;
                char* dst = reinterpret_cast<char*>(&chunk);
                for (int i = 7; i >= 0; i--) {
                    *dst++ = *data++;
                    size--;
                }
                m_BxChunkDataType = chunk.Unknown00;
                m_BxChunkResourceID = chunk.m_RID;
                m_uiBxChunkSizeLeft = chunk.Unknown01;
            }
        m_pBxChunkMemHandle = mp_WorldCache->addBxStreamDataTest(m_ActiveHull,
                                                                 static_cast<eBxStreamDataType>(m_BxChunkDataType),
                                                                 m_BxChunkResourceID, m_uiBxChunkSizeLeft);
        if (m_pBxChunkMemHandle == ps2_ptr_cast<char*>(-1)) {
            return false;
        }
        if (m_pBxChunkMemHandle != 0) {
            m_pBxChunkMemPtr = m_pBxChunkMemHandle;
            m_bBxChunkWriteEnable = true;
        } else {
            m_bBxChunkWriteEnable = false;
            if (m_uiBxChunkSizeLeft == 0) {
                m_bBxNullChunk = true;
            }
        }
        }

        if (size != 0) {
            int count = size;
            if (static_cast<int>(m_uiBxChunkSizeLeft) < count) {
                count = m_uiBxChunkSizeLeft;
            }
            m_uiBxChunkSizeLeft -= count;
            if (m_bBxChunkWriteEnable) {
                MEM_copy(m_pBxChunkMemPtr, data, count);
                m_pBxChunkMemPtr += count;
                if (m_uiBxChunkSizeLeft == 0) {
                    mp_WorldCache->addBxStreamDataSubmit(m_ActiveHull,
                                                         static_cast<eBxStreamDataType>(m_BxChunkDataType),
                                                         m_BxChunkResourceID, m_pBxChunkMemHandle);
                    m_pBxChunkMemHandle = 0;
                    m_uiNumHullChunk--;
                }
            } else if (m_uiBxChunkSizeLeft == 0) {
                m_uiNumHullChunk--;
                if (m_bBxNullChunk) {
                    mp_WorldCache->addBxStreamDataSubmit(m_ActiveHull,
                                                         static_cast<eBxStreamDataType>(m_BxChunkDataType),
                                                         m_BxChunkResourceID, NULLCHUNK());
                    m_bBxNullChunk = false;
                }
            }
            data += count;
            size -= count;
        }

        if (m_uiNumHullChunk == 0) {
            size = 0;
            break;
        }
    }

    if (size != 0) {
        m_iCarrySize = size;
        for (int i = 0; i < size; i++) {
            m_sCarryData[i] = *data++;
        }
    }
    return true;
}

} // namespace ssx::online::ssx3::game
