// The part of SSX Tricky's world/coursedata.cpp that SSX Online has.
#ifndef WORLD_COURSEDATA_H
#define WORLD_COURSEDATA_H

#include "object/objunknown346488.h"
#include "object/scriptnode.h"

namespace ssx::online::tricky::game {

bool loadCourseScripts(cCourseData* obj, void* file);
void freeCourseScripts(cCourseData* obj);

} // namespace ssx::online::tricky::game

#endif /* WORLD_COURSEDATA_H */
