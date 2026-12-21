// Copied from SSX 3 (the decomp's src/world/streamman.h).
#ifndef WORLD_STREAMMAN_H
#define WORLD_STREAMMAN_H

#include "common.h"
#include "outside.h"
#include "wscript/wscriptman.h"

namespace ssx::online::ssx3::game {

class cWorldCache;

// The header in front of each chunk of streamed data (PSP name; the PSP map leaves its first word's bitfields
// unnamed): the data type in the low byte, the data size above it, then the resource.
struct tStreamChunk {
    tStreamChunk() : m_RID(0xFFFFFFFF) {}

    /* 0x0 */ unsigned int Unknown00 : 8; // eBxStreamDataType
    /* 0x0 */ unsigned int Unknown01 : 24; // the size of the data after the header
    /* 0x4 */ tResourceID m_RID;
};

// The kinds of streamed data (PSP names). 0..22 are checked against cPS2ChunkResolve::resolve/unresolve, whose
// handler for each value is the one cPspChunkResolve::resolve calls for the same value.
enum eBxStreamDataType {
    kBxStreamData_Material = 0,
    kBxStreamData_Patch = 1,
    kBxStreamData_Model = 2,
    kBxStreamData_Instance = 3,
    kBxStreamData_ParticleModel = 4,
    kBxStreamData_ParticleInstance = 5,
    kBxStreamData_RealTimeLight = 6,
    kBxStreamData_HaloLight = 7,
    kBxStreamData_Spline = 8,
    kBxStreamData_Image = 9,
    kBxStreamData_LightPage = 10,
    kBxStreamData_VisCurtain = 11,
    kBxStreamData_CollideModel = 12,
    kBxStreamData_IcePick = 13,
    kBxStreamData_AIPath = 14,
    kBxStreamData_WorldPainter = 15,
    kBxStreamData_ColdSpell = 16,
    kBxStreamData_CameraFile = 17,
    kBxStreamData_NISTable = 18,
    kBxStreamData_Mission = 19,
    kBxStreamData_AudioBank = 20,
    kBxStreamData_Radar = 21, // placed by position: PS2 resolve hands it to loadRadarCourse, between AudioBank and Avalanche
    kBxStreamData_Avalanche = 22,
    // 23..27 (PSP ModelBuffer, RGBBuffer, CoordBuffer, NormalBuffer, UVBuffer): no PS2 resolve/unresolve case,
    // so not declared; likely types only another platform's build streams.
    kBxStreamData_Num = 28, // PS2 too: cWorldCacheTable has 28 tables (0xE0 bytes, its constructor loops to 0x1C)
};

// Streams a world's data file in. Same layout as the PSP build up to m_uiBxChunkSizeLeft; the PS2 bools after it
// are 4 bytes each. Only the members used by decompiled
// code are declared.
class cStreamMan {
public:
    cStreamMan();
    ~cStreamMan();
    bool init(const char* fileName, cWorldCache* worldCache);
    void update();
    void purge();
    void reset();
    void cancelStreamRequest(unsigned int hull);
    bool isActive() { return m_bActive; }
    bool addStreamRequest(unsigned int hull, unsigned int numHullChunk, unsigned int offset);
    int decompressChunk(char* dst, int dstSize, const char* src);
    // False when it ran out of memory part way; it carries on from the same place when called again.
    bool processChunk(int& size, char*& data);
    void setBandWidthLimit(int bytesPerSecond);
    void limitBandWidth(bool limit) { m_bLimitBandWidth = limit; }
    // The marker that stands for a resource without data.
    static char* NULLCHUNK() { return reinterpret_cast<char*>(&_NULLCHUNK); }

    static int _NULLCHUNK;

    /* 0x00 */ cWorldCache* mp_WorldCache;
    /* 0x04 */ char m_filename[128];
    /* 0x84 */ char* m_streamBuffer;
    /* 0x88 */ int m_streamHandle;
    /* 0x8C */ char* m_pDecompressBuffer;
    /* 0x90 */ bool m_bActive;
    /* 0x94 */ int m_ActiveHull;
    /* 0x98 */ unsigned int m_uiNumHullChunk;
    /* 0x9C */ int m_streamRequest;
    /* 0xA0 */ int m_iCarrySize;
    /* 0xA4 */ char m_sCarryData[8];
    /* 0xAC */ bool m_bAllocFailed;
    /* 0xB0 */ int m_iDecompressSizeLeft;
    /* 0xB4 */ char* m_pDecompressDataLeft;
    /* 0xB8 */ int m_BxChunkDataType;
    /* 0xBC */ tResourceID m_BxChunkResourceID;
    /* 0xC0 */ unsigned int m_uiBxChunkSizeLeft;
    /* 0xC4 */ bool m_bBxNullChunk;
    /* 0xC8 */ bool m_bBxChunkWriteEnable;
    /* 0xCC */ char* m_pBxChunkMemHandle;
    /* 0xD0 */ char* m_pBxChunkMemPtr;
    /* 0xD4 */ bool m_bLimitBandWidth;
    /* 0xD8 */ int m_iDataRatePerSecond;
    /* 0xDC */ float m_fTicksPerChunk;
    /* 0xE0 */ float m_fTicksLeft;
    /* 0xE4 */ int m_iLastTimerTick;
};

} // namespace ssx::online::ssx3::game

#endif /* WORLD_STREAMMAN_H */
