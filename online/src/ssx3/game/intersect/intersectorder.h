// Copied from SSX 3 (the decomp's src/intersect/intersectorder.h).
#ifndef INTERSECT_INTERSECTORDER_H
#define INTERSECT_INTERSECTORDER_H

#include "common.h"
#include "intersect/intersectinfo.h"
#include "object/instancenode.h"
#include "world/worldcache.h"

namespace ssx::online::ssx3::game {

// True when hit a should be preferred over hit b at an equal distance: instance hits beat patch hits, then the
// lower resource ID wins (PSP name; inlined on the PS2).
inline bool orderIntersectInfo(const tIntersectInfo& a, const tIntersectInfo& b)
{
    if (a.Inst != 0) {
        if (b.Inst == 0) {
            return true;
        }
        return a.Inst->m_RID.m_ID < b.Inst->m_RID.m_ID;
    }
    if (b.Inst != 0) {
        return false;
    }
    return a.Patch->m_RID.m_ID < b.Patch->m_RID.m_ID;
}

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_INTERSECTORDER_H */
