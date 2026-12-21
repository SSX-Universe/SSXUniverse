// Copied from SSX 3 (the decomp's src/main/game.h).
#ifndef MAIN_FRUSTUM_H
#define MAIN_FRUSTUM_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

struct tHaloRecord;
struct tParticleInstanceRecord;
struct tInstanceRecord;
struct tPatchRecord;
namespace nash {
class Cell;
struct CellKey;
class Nash;
}
class cWorld;
class cOcclusionMan;
struct tBoundBox;

// A cell the frustum touches and which of its clip planes it crosses (PSP name and layout). Size 0x8.
struct CellClipT {
    /* 0x0 */ const nash::Cell* pCell;
    /* 0x4 */ unsigned int uVisMask;
};

// PORT: the frustum lists. Larger than retail's (512 cells): a wide screen shows more at once, and with the culling off
// for a test (SSX3AR_NO_CULLING) they hold all of a course. frustumPush drops what doesn't fit instead of overrunning
// the next list.
#define SSX3_FRUSTUM_SIZE(retail) ((retail) * 16)
template <class T, int N, class V> inline void frustumPush(T (&list)[N], int& count, V value)
{
    if (count < N) {
        list[count++] = value;
    }
}

class FrustumIntersector;

// Walks the cells of a Nash tree for a FrustumIntersector, sorting them into inside and crossing (PSP name and
// members). Size 0x10.
class FrustumCallback {
public:
    FrustumCallback(FrustumIntersector& fi, cOcclusionMan& om, unsigned int visMask, bool flag)
        : frustumintersector(fi), occlusionman(om), vismask(visMask), unknown(flag)
    {
    }
    void operator()(const nash::Cell& cell, const nash::CellKey& key) const;

    /* 0x0 */ FrustumIntersector& frustumintersector;
    /* 0x4 */ cOcclusionMan& occlusionman;
    /* 0x8 */ unsigned int vismask;
    /* 0xC */ int unknown; // a bool in the PSP build; stored as a word here
};

// What the camera frustum contains (PSP name and members; the PS2 layout is 0x40 shorter before the halo lists).
// Only the fog volume and light halo lists are declared; the cells, instances and patches come before them.
class FrustumIntersector {
public:
    FrustumIntersector(nash::Nash* nash, cOcclusionMan& occlusionMan, const tBoundBox& box,
                       cWorld* world); // PSP name and signature
    // PSP names.
    void crossinginstance(tInstanceRecord* instance, unsigned int visMask);
    inline bool instancetest(tInstanceRecord* instance);                         // defined where used
    inline void insideinstance(tInstanceRecord* instance, unsigned int visMask); // defined where used
    void crossingpatch(tPatchRecord* patch, unsigned int visMask);
    inline void insidepatch(tPatchRecord* patch, unsigned int visMask); // defined where used
    void crossingfogvolume(tParticleInstanceRecord* volume, unsigned int visMask);
    inline void insidefogvolume(tParticleInstanceRecord* volume, unsigned int visMask); // defined where used
    void AddAllInstancesCrossing(CellClipT* cells, int count);
    void AddAllPatchesCrossing(CellClipT* cells, int count);
    void AddAllTypedCrossing(CellClipT* cells, int count);
    void AddAllInstancesInside(CellClipT* cells, int count);
    void AddAllPatchesInside(CellClipT* cells, int count);
    void AddAllTypedInside(CellClipT* cells, int count);

    // PSP names; inline on the PS2.
    // Adds a light halo to the inside list (the PSP asserts there is room for it).
    void crossinglighthalo(tHaloRecord* halo) { frustumPush(lighthalosinside, numlighthalosinside, halo); }
    void insidelighthalo(tHaloRecord* halo) { frustumPush(lighthalosinside, numlighthalosinside, halo); }
    tInstanceRecord* const* getinstancesinside(int& count) const
    {
        count = numinstancesinside;
        return instancesinside;
    }
    tInstanceRecord* const* getinstancescrossing(int& count) const
    {
        count = numinstancescrossing;
        return instancescrossing;
    }
    tPatchRecord* const* getpatchesinside(int& count) const
    {
        count = numpatchesinside;
        return patchesinside;
    }
    tPatchRecord* const* getpatchescrossing(int& count) const
    {
        count = numpatchescrossing;
        return patchescrossing;
    }
    tParticleInstanceRecord* const* getfogvolumesinside(int& count) const
    {
        count = numfogvolumesinside;
        return fogvolumesinside;
    }
    tParticleInstanceRecord* const* getfogvolumescrossing(int& count) const
    {
        count = numfogvolumescrossing;
        return fogvolumescrossing;
    }
    tHaloRecord* const* gethalorecordsinside(int& count) const
    {
        count = numlighthalosinside;
        return lighthalosinside;
    }
    tHaloRecord* const* gethalorecordscrossing(int& count) const
    {
        count = numlighthaloscrossing;
        return lighthaloscrossing;
    }

    /* 0x0000 */ cOcclusionMan& occlusionman; // PSP name
    /* 0x0004 */ const tBoundBox& camerabox;  // PSP name
    /* 0x0008 */ char Unknown0008[0x8];
    // The PS2 keeps two matrices where the PSP has its two PSPFrustumAABBIntersectors (VFIntersect, GFIntersect).
    /* 0x0010 */ t4Matrix clipmatrix;   // the graphics manager's net matrix (PSP local name)
    /* 0x0050 */ t4Matrix guardbandmat; // cPS2GraphicsMan::GuardBandMatrix (PSP local name)
    /* 0x0090 */ cWorld* world;           // PSP 0xD0
    /* 0x0094 */ int numcellsinside;
    /* 0x0098 */ CellClipT cellsinside[SSX3_FRUSTUM_SIZE(512)];
    /* 0x1098 */ int numcellscrossing;
    /* 0x109C */ CellClipT cellscrossing[SSX3_FRUSTUM_SIZE(512)];
    /* 0x209C */ int numinstancesinside;
    /* 0x20A0 */ tInstanceRecord* instancesinside[SSX3_FRUSTUM_SIZE(2048)];
    /* 0x40A0 */ int numinstancescrossing;
    /* 0x40A4 */ tInstanceRecord* instancescrossing[SSX3_FRUSTUM_SIZE(1024)];
    /* 0x50A4 */ tInstanceRecord* lastinstance;
    /* 0x50A8 */ int numpatchesinside;
    /* 0x50AC */ tPatchRecord* patchesinside[SSX3_FRUSTUM_SIZE(2048)];
    /* 0x70AC */ int numpatchescrossing;
    /* 0x70B0 */ tPatchRecord* patchescrossing[SSX3_FRUSTUM_SIZE(512)];
    /* 0x78B0 */ tPatchRecord* lastpatch;
    /* 0x78B4 */ int numfogvolumesinside;
    /* 0x78B8 */ tParticleInstanceRecord* fogvolumesinside[SSX3_FRUSTUM_SIZE(128)];
    /* 0x7AB8 */ tParticleInstanceRecord* lastfogvolume;
    /* 0x7ABC */ int numfogvolumescrossing;
    /* 0x7AC0 */ tParticleInstanceRecord* fogvolumescrossing[SSX3_FRUSTUM_SIZE(64)];
    /* 0x7BC0 */ int numlighthalosinside;
    /* 0x7BC4 */ tHaloRecord* lighthalosinside[SSX3_FRUSTUM_SIZE(256)];
    /* 0x7FC4 */ int numlighthaloscrossing;
    /* 0x7FC8 */ tHaloRecord* lighthaloscrossing[SSX3_FRUSTUM_SIZE(128)];
};

} // namespace ssx::online::ssx3::game

#endif
