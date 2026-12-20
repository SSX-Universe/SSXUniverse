// Copied from SSX 3 (the decomp's src/path/trackpath.cpp).
#include "common.h"
#include "path/pathsys.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

void cTrackPath::populateDataWithDefaults()
{
    BaseDistanceLeft = 0.0f;
}

void cTrackPath::populateData(char* data, int type, int size)
{
    if (type == 0) {
        pathREAD_float(&BaseDistanceLeft, data);
    }
}

// The track path measures distances back from the finish, so they're turned around before the base looks.
int cTrackPath::getEventsInRange(float start, float end, tPathEventNode* events, int maxEvents)
{
    return cPath::getEventsInRange(BaseDistanceLeft - start, BaseDistanceLeft - end, events, maxEvents);
}

bool cTrackPath::isForkInPath(float start, float end)
{
    float from = start >= 0.0f ? BaseDistanceLeft - start : 0.0f;
    float to = end < 0.0f ? getLength() : BaseDistanceLeft - end;
    return cPath::isForkInPath(from, to);
}

float cTrackPath::getFinishLineParam()
{
    for (int i = 0; i < NumEvents; i++) {
        if (Events[i].Type == PE_FinishLine) {
            return Events[i].ParamStart;
        }
    }
    return -1.0f;
}

} // namespace ssx::online::ssx3::game
