// Copied from SSX 3 (the decomp's src/object/debouncenode.cpp).
#include "common.h"
#include "object/worldrecords.h"
#include "ai/rider.h"
#include "outside.h"
#include "object/debouncenode.h"

namespace ssx::online::ssx3::game {

cDebounceNode::cDebounceNode(const int id, tInstanceRecord* instance, const tMakeDebounceData* data,
                             cInstanceNode* oldNode)
    : cMoveNode(id, ATYPE_DEBOUNCE, instance)
{
    Life = static_cast<int>(data->Time * SSXApp->getTimerHz());
    Type = data->Type;
    transferFromOld(oldNode);
    // The instance's low four flag bits, by what the debounced instance should still do.
    if (data->Visible == 0) {
        Instance->m_iFlags &= ~0xFu;
    } else if (data->Visible == 1) {
        Instance->m_iFlags |= 1;
        Instance->m_iFlags = (Instance->m_iFlags & ~2u) | 4;
    } else if ((Instance->m_iFlags & 3) == 3) {
        Instance->m_iFlags = (Instance->m_iFlags & ~2u) | 4;
    }
}

// Expires the node once its time has run out.
bool cDebounceNode::updateNode()
{
    if (Life > 0 && --Life == 0) {
        expire(true);
        return false;
    }
    return true;
}

// Once its time is up, a type-0 node leaves a dead node behind; any other type is just destroyed.
void cDebounceNode::loseFocus()
{
    if (Life < 0) {
        return;
    }
    if (Type == 0) {
        tInstanceRecord* instance = Instance;
        delete this;
        new cDeadNode(instance);
    } else {
        delete this;
    }
}

void cDebounceNode::signal(int signal, float value)
{
    cMoveNode::signal(signal, value);
}

// Unless the expire script takes over: type 0 leaves a dead node behind, type 3 a restore node.
void cDebounceNode::expire(const bool runScript)
{
    if (runScript && runExpireScript()) {
        return;
    }
    if (Life < 0) {
        return;
    }
    if (Type == 0) {
        tInstanceRecord* instance = Instance;
        delete this;
        new cDeadNode(instance);
    } else if (Type == 3) {
        tInstanceRecord* instance = Instance;
        delete this;
        new cRestoreNode(instance);
    } else {
        delete this;
    }
}

} // namespace ssx::online::ssx3::game
