// Copied from SSX 3 (the decomp's src/main/occlude.h).
#ifndef MAIN_OCCLUDE_H
#define MAIN_OCCLUDE_H

#include "common.h"
#include "vu0micro.h"

namespace ssx::online::ssx3::game {

// A vis curtain in the occlusion manager's list. The PSP record holds geometry in front of these.
struct tVisCurtainRecord {
    /* 0x00 */ char Unknown00[0x10];
    /* 0x10 */ t4Vector Unknown10[4]; // the curtain's corners
    /* 0x50 */ t4Vector Unknown50[5]; // the planes the VU0 sphere test (micro subroutine 0x828) reads
    /* 0xA0 */ char UnknownA0[0x1C];
    // PORT: ptr32s (the record is read in place from the world stream).
    /* 0xBC */ ps2::ptr32<tVisCurtainRecord> m_pNext;
    /* 0xC0 */ ps2::ptr32<tVisCurtainRecord> m_pPrev;
};

// A curtain in view and its distance (PSP name and layout). Size 0x8.
struct tVisInView {
    /* 0x0 */ tVisCurtainRecord* pVis;
    /* 0x4 */ float fDist;
};

// Occlusion by vis curtains. Only the members used by decompiled code are declared.
class cOcclusionMan {
public:
    cOcclusionMan();
    ~cOcclusionMan();

    void addVisCurtain(tVisCurtainRecord* pRecord);
    void removeVisCurtain(tVisCurtainRecord* pRecord);

    // PSP names; inline on the PS2.
    unsigned int getVisMask() { return m_uiVisMask; }
    void updateView(const tBoundBox& box); // PSP name: sets up the curtains in view of the camera box
    static int _VisSortFunc(const void* a, const void* b); // PSP name: qsort order of m_InView, nearest first
    void updateVisPlane(const t4Vector& eye, tVisCurtainRecord* pVis); // PSP name: the planes from the eye
    // Whether the vis curtain hides the sphere (VU0 micro subroutine 0x828).
    bool isSphereOccluded(const t4Vector& sphere, tVisCurtainRecord* pVis)
    {
        return vu0Micro828(pVis->Unknown50, sphere) == 1;
    }
    // Whether any active curtain in visMask hides the sphere.
    bool isSphereOccluded(const t4Vector& sphere, unsigned int visMask)
    {
        for (int i = 0; i < m_iNumActive; i++) {
            if ((visMask & (1 << i)) && isSphereOccluded(sphere, m_InView[i].pVis)) {
                return true;
            }
        }
        return false;
    }

    /* 0x000 */ tVisCurtainRecord* m_pPlanes;
    /* 0x004 */ int m_iNumPlanes;
    /* 0x008 */ tVisInView m_InView[32];
    /* 0x108 */ int m_iNumInView;
    /* 0x10C */ int m_iNumActive;
    /* 0x110 */ unsigned int m_uiVisMask; // size 0x114 (cGame::load allocates it)
};

} // namespace ssx::online::ssx3::game

#endif /* MAIN_OCCLUDE_H */
