// Copied from SSX 3 (the decomp's src/path/aipath.cpp).
#include "common.h"
#include "path/pathsys.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

void cAIPath::populateDataWithDefaults()
{
    PathAttributes = 0x2E;
    IsResetPath = 1;
}

void cAIPath::populateData(char* data, int type, int size)
{
    if (type == 100) {
        pathREAD_tInt32(&PathAttributes, data);
    } else if (type == 101) {
        pathREAD_tInt32(&IsResetPath, data);
    }
}

// Where a rider who falls at dist is put back: past any jump that covers dist, or to the reset zone around it.
t4Vector cAIPath::getResetPos(float& dist) const
{
    float pastJump = dist + 50.0f;
    float reset = pastJump;
    for (int i = 0; i < NumEvents; i++) {
        tPathEventNode* event = &Events[i];
        if (dist < event->ParamStart || event->ParamEnd < dist) {
            continue;
        }
        if (event->Type == PE_Jump) {
            pastJump = ps2_max(event->ParamEnd, pastJump); // g++ max/min operators; fMax/fMin don't match
        } else if (event->Type == PE_ResetZoneStart) {
            reset = ps2_min(event->ParamStart, reset);
        } else if (event->Type == PE_ResetZoneEnd) {
            reset = ps2_max(event->ParamEnd, reset);
        }
    }
    if (reset != dist) {
        dist = reset;
    } else {
        dist = pastJump;
    }
    return getPathPos(dist, 0);
}

// False when a PE_DisableReset event covers dist, so a rider can't be reset there.
bool cAIPath::isResetPermitted(float dist) const
{
    for (int i = 0; i < NumEvents; i++) {
        tPathEventNode* event = &Events[i];
        if (dist < event->ParamStart || event->ParamEnd < dist) {
            continue;
        }
        if (event->Type == PE_DisableReset) {
            return false;
        }
    }
    return true;
}

} // namespace ssx::online::ssx3::game
