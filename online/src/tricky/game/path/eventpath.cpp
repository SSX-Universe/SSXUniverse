// Copied from SSX Tricky's decomp (path/eventpath.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "path/pathsys.h"

namespace ssx::online::tricky::game {
// Descriptive name: the extra block that an event path has in the path data.
enum tEventPathBlock { kEventPathBlock_BaseDistanceLeft = 0 };

void cEventPath::populateDataWithDefaults()
{
    BaseDistanceLeft = 0.0f;
}

void cEventPath::populateData(char* data, int type, int size)
{
    if (type == kEventPathBlock_BaseDistanceLeft) {
        pathREAD_float(&BaseDistanceLeft, data);
    }
}

int cEventPath::getEventsInRange(float start, float end, tPathEventNode*** list, int* typeMask, int index)
{
    return cPath::getEventsInRange(BaseDistanceLeft - start, BaseDistanceLeft - end, list, typeMask, index);
}

// A distance below zero stands for the start or the end of the path.
bool cEventPath::isForkInPath(float start, float end)
{
    float pathStart = start < 0.0f ? 0.0f : BaseDistanceLeft - start;
    float pathEnd = end < 0.0f ? getLength() : BaseDistanceLeft - end;
    return cPath::isForkInPath(pathStart, pathEnd);
}

// Descriptive names: colours that the file makes and doesn't use.
static const t3Vector EventPathMagenta = t3Vector(1.0f, 0.0f, 1.0f);
static const t3Vector EventPathPurple = t3Vector(0.5f, 0.0f, 0.5f);
static const t3Vector EventPathBlue = t3Vector(0.0f, 0.0f, 1.0f);
static const t3Vector EventPathDarkBlue = t3Vector(0.0f, 0.0f, 0.5f);

} // namespace ssx::online::tricky::game
