// Copied from SSX 3 (the decomp's src/object/animdelta.cpp).
#include "common.h"
#include "object/animdelta.h"
#include "wscript/wscriptargs.h"
#include "outside.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

cAnimDeltaNode::cAnimDeltaNode(const int id, tInstanceRecord* instance, const tMakeAnimDeltaData* data)
    : cAnimObjectNode(id, ATYPE_ANIMDELTA, instance, reinterpret_cast<const tMakeAnimObjectData*>(data))
{
    Delta = 0.0f;
    AnimActive = false;
}

// While there's delta left to apply, plays the animation and uses it up. After that, waits out the delay
// and ends the node.
bool cAnimDeltaNode::updateNode()
{
    clearFrameEvent();
    if (!AnimComplete) {
        if (Delta > 0.0f) {
            if (Delay >= 0) {
                if (Delay == 0 && Delta > 0.0f) {
                    Delta -= EA::Math::fAbs(AnimSpeed);
                    if (Delta < 0.0f) {
                        Delta = 0.0f;
                    }
                }
                cAnimObjectNode::updateNode();
                if (Delta > 0.0f) {
                    AnimActive = true;
                } else {
                    AnimActive = false;
                }
            } else {
                Flags |= 1;
            }
        } else {
            if (Delay > 0) {
                Delay--;
            }
            if (AnimComplete) {
                expire(true);
                return false;
            }
            Flags |= 1;
        }
    }
    return true;
}

// Signal 0x8C advances the delta by a number of frames (30 a second).
void cAnimDeltaNode::signal(int signal, float value)
{
    if (signal == 0x8C) {
        Delta += value * (1.0f / 30.0f);
    } else {
        cAnimObjectNode::signal(signal, value);
    }
}

} // namespace ssx::online::ssx3::game
