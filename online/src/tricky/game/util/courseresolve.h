// Copied from SSX Tricky's decomp (util/courseresolve.h): changed only to run in SSX Online (// ONLINE:); the resolver only.
#ifndef UTIL_COURSERESOLVE_H
#define UTIL_COURSERESOLVE_H

#include "main/courseresolve_ps2.h"

namespace ssx::online::tricky::game {
// The course data resolver the game uses (RTTI: cCourseResolve : cCourseResolve_PS2 : cCourseResolve_Common).
class cCourseResolve : public cCourseResolve_PS2 {
public:
    cCourseResolve() {}

    // Names unknown.
    void unknownInit() { InitCopy_(); }
    void unknownPurge() { InitCopy2_(); }
};

} // namespace ssx::online::tricky::game

#endif /* UTIL_COURSERESOLVE_H */
