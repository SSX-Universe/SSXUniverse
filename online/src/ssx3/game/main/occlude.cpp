// Copied from SSX 3 (the decomp's src/main/occlude.cpp).
#include "common.h"
#include "main/occlude.h"
#include "render/graphicsman.h"
#include <stdlib.h>

namespace ssx::online::ssx3::game {

void loadOcclusionSlot(int index, const t4Vector& plane, const t4Matrix& matrix);

cOcclusionMan::cOcclusionMan()
{
    m_iNumPlanes = 0;
    m_iNumInView = 0;
    m_iNumActive = 0;
    m_pPlanes = 0;
}

cOcclusionMan::~cOcclusionMan()
{
}

void cOcclusionMan::addVisCurtain(tVisCurtainRecord* pRecord)
{
    pRecord->m_pNext = m_pPlanes;
    pRecord->m_pPrev = 0;
    if (m_pPlanes) {
        m_pPlanes->m_pPrev = pRecord;
    }
    m_pPlanes = pRecord;
    m_iNumPlanes++;
}

void cOcclusionMan::removeVisCurtain(tVisCurtainRecord* pRecord)
{
    if (pRecord->m_pPrev) {
        pRecord->m_pPrev->m_pNext = pRecord->m_pNext;
    }
    if (pRecord->m_pNext) {
        pRecord->m_pNext->m_pPrev = pRecord->m_pPrev;
    }
    if (pRecord == m_pPlanes) {
        m_pPlanes = pRecord->m_pNext;
    }
    m_iNumPlanes--;
}

// The view matrix's translation row, by value.
static inline t4Vector viewPosition()
{
    return static_cast<const t4Vector&>(cGraphicsMan::TheGraphicsMan->GetView().Rows.Offset);
}

// The squared 3D distance between two points: x, y and z only (w is ignored).
static inline float distanceSquared(const t4Vector& a, const t4Vector& b)
{
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    float dz = a.z - b.z;
    return (dx * dx + dy * dy) + dz * dz;
}

// Sets up the (at most two) nearest vis curtains in view of the camera box: those whose bounds overlap the box and
// are not clipped by the net matrix, with the camera in front of the curtain's plane.
void cOcclusionMan::updateView(const tBoundBox& box)
{
    m_iNumActive = 0;
    m_uiVisMask = 0;
    if (m_iNumPlanes == 0) {
        return;
    }
    cGraphicsMan* graphics = cGraphicsMan::TheGraphicsMan;
    t4Matrix net = graphics->GetNetMatrix();
    t4Vector eye = viewPosition() * -1.0f;
    const float* m = reinterpret_cast<const float*>(&cGraphicsMan::TheGraphicsMan->GetView());
    eye = t4Vector(eye.x * m[0] + eye.y * m[1] + eye.z * m[2] + eye.w * m[3],
                   eye.x * m[4] + eye.y * m[5] + eye.z * m[6] + eye.w * m[7],
                   eye.x * m[8] + eye.y * m[9] + eye.z * m[10] + eye.w * m[11],
                   eye.x * m[12] + eye.y * m[13] + eye.z * m[14] + eye.w * m[15]);
    m_iNumInView = 0;
    eye.w = 1.0f;
    tVisCurtainRecord* rec = m_pPlanes;
    while (rec != 0) {
        tVisCurtainRecord* pVis = rec;
        rec = rec->m_pNext;
        const float* bounds = reinterpret_cast<const float*>(pVis->UnknownA0);
        tBoundBox bb;
        bb.MinPoint.x = bounds[0];
        bb.MinPoint.y = bounds[1];
        bb.MinPoint.z = bounds[2];
        bb.MinPoint.w = 1.0f;
        bb.MaxPoint.x = bounds[3];
        bb.MaxPoint.y = bounds[4];
        bb.MaxPoint.z = bounds[5];
        bb.MaxPoint.w = 1.0f;
        int overlap = box.MinPoint.x <= bb.MaxPoint.x && bb.MinPoint.x <= box.MaxPoint.x
                   && box.MinPoint.y <= bb.MaxPoint.y && bb.MinPoint.y <= box.MaxPoint.y
                   && box.MinPoint.z <= bb.MaxPoint.z && bb.MinPoint.z <= box.MaxPoint.z;
        if (overlap) {
            bool visible = cGraphicsMan::TheGraphicsMan->ClipBoundBox(bb.MinPoint, bb.MaxPoint, net) ^ 1;
            if (visible) {
                if (!(0.0f < eye * pVis->Unknown50[0])) {
                    float dist = distanceSquared(eye, *reinterpret_cast<const t4Vector*>(pVis));
                    m_InView[m_iNumInView].pVis = pVis;
                    m_InView[m_iNumInView].fDist = dist;
                    m_iNumInView++;
                }
            }
        }
    }
    if (m_iNumInView == 0) {
        return;
    }
    qsort(m_InView, m_iNumInView, sizeof(tVisInView), _VisSortFunc); // PORT: retail's literal 8 is the PS2 size
    int n = m_iNumInView;
    if (n > 2) {
        n = 2;
    }
    m_iNumActive = n;
    for (int i = 0; i < m_iNumActive; i++) {
        m_uiVisMask |= 1 << i;
        updateVisPlane(eye, m_InView[i].pVis);
        loadOcclusionSlot(i, m_InView[i].pVis->Unknown50[0],
                          *reinterpret_cast<const t4Matrix*>(&m_InView[i].pVis->Unknown50[1]));
    }
}

int cOcclusionMan::_VisSortFunc(const void* a, const void* b)
{
    const tVisInView* inViewA = static_cast<const tVisInView*>(a);
    const tVisInView* inViewB = static_cast<const tVisInView*>(b);
    if (inViewA->fDist < inViewB->fDist) {
        return -1;
    }
    if (inViewB->fDist < inViewA->fDist) {
        return 1;
    }
    return 0;
}

// The plane through the eye and one edge of a curtain: its unit normal, and in w its offset.
static inline void func_unknownEdgePlane(t4Vector& plane, const t4Vector& eye, const t4Vector& from,
                                         const t4Vector& to)
{
    t4Vector a;
    t4Vector b;
    t4Vector normal;
    a = from - eye;
    b = to - eye;
    normal = !(a % b);
    normal.w = -(eye * normal);
    plane.x = normal.x;
    plane.y = normal.y;
    plane.z = normal.z;
    plane.w = normal.w;
}

// The four planes through the eye and the curtain's edges (Unknown50[1] to [4]).
void cOcclusionMan::updateVisPlane(const t4Vector& eye, tVisCurtainRecord* pVis)
{
    func_unknownEdgePlane(pVis->Unknown50[1], eye, pVis->Unknown10[1], pVis->Unknown10[0]);
    func_unknownEdgePlane(pVis->Unknown50[2], eye, pVis->Unknown10[2], pVis->Unknown10[1]);
    func_unknownEdgePlane(pVis->Unknown50[3], eye, pVis->Unknown10[3], pVis->Unknown10[2]);
    func_unknownEdgePlane(pVis->Unknown50[4], eye, pVis->Unknown10[0], pVis->Unknown10[3]);
}

} // namespace ssx::online::ssx3::game
