// Copied from SSX Tricky's decomp (path/aipath.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "path/pathsys.h"

namespace ssx::online::tricky::game {
// Descriptive names: the extra blocks that a rider's path has in the path data.
enum tAIPathBlock {
    kAIPathBlock_Attributes = 100,
    kAIPathBlock_IsResetPath = 101,
};

void cAIPath::populateDataWithDefaults()
{
    PathAttributes = 50;
    IsResetPath = true;
}

void cAIPath::populateData(char* data, int type, int size)
{
    if (type == kAIPathBlock_Attributes) {
        pathREAD_tInt32(&PathAttributes, data);
        return;
    }
    if (type == kAIPathBlock_IsResetPath) {
        pathREAD_tInt32(&IsResetPath, data);
    }
}

// Where a rider who falls at dist is put back: past any jump that covers dist, or to the reset zone around it.
t4Vector cAIPath::getResetPos(float& dist) const
{
    float start = dist;
    float pastJump = start;
    float reset = start;
    for (int i = 0; i < NumEvents; i++) {
        if (start < Events[i].ParamStart || Events[i].ParamEnd < start) {
            continue;
        }
        if (Events[i].Type == PE_Jump) {
            pastJump = Events[i].ParamEnd < pastJump ? pastJump : Events[i].ParamEnd;
        } else if (Events[i].Type == PE_ResetZoneStart) {
            reset = reset < Events[i].ParamStart ? reset : Events[i].ParamStart;
        } else if (Events[i].Type == PE_ResetZoneEnd) {
            reset = Events[i].ParamEnd < reset ? reset : Events[i].ParamEnd;
        }
    }
    if (reset != start) {
        dist = reset;
    } else {
        dist = pastJump;
    }
    return getPathPos(dist, 0);
}

bool isResetPermitted(cAIPath* path, float dist)
{
    for (int i = 0; i < path->NumEvents; i++) {
        if (dist < path->Events[i].ParamStart || path->Events[i].ParamEnd < dist) {
            continue;
        }
        if (path->Events[i].Type == PE_DisableReset) {
            return false;
        }
    }
    return true;
}

// Descriptive names: colours that the file makes and doesn't use.
static const t3Vector AIPathMagenta = t3Vector(1.0f, 0.0f, 1.0f);
static const t3Vector AIPathPurple = t3Vector(0.5f, 0.0f, 0.5f);
static const t3Vector AIPathBlue = t3Vector(0.0f, 0.0f, 1.0f);
static const t3Vector AIPathDarkBlue = t3Vector(0.0f, 0.0f, 0.5f);

} // namespace ssx::online::tricky::game
