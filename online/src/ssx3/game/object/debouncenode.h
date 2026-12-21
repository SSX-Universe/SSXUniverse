// Copied from SSX 3 (the decomp's src/object/debouncenode.h).
#ifndef OBJECT_DEBOUNCENODE_H
#define OBJECT_DEBOUNCENODE_H

#include "common.h"
#include "wscript/wscriptnulltype.h"
#include "object/movenode.h"

namespace ssx::online::ssx3::game {

class cBxReplayFrame;

// What a script asks for to make a debounce node (PSP layout; only the members used so far).
struct tMakeDebounceData {
    tMakeDebounceData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeDebounceData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Time = 1.0f;
        Type = 1;
        Visible = -1;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ float Time;
    /* 0x08 */ int Type;
    /* 0x0C */ int Visible;
    /* 0x10 */ WScriptNullType Null;
};

// A node that ignores further collisions for a while. Retail vtable _vt$13cDebounceNode. Only the members used by
// decompiled code are declared.
class cDebounceNode : public cMoveNode {
public:
    virtual ~cDebounceNode();
    cDebounceNode(const int id, tInstanceRecord* instance, const tMakeDebounceData* data, cInstanceNode* oldNode);

    virtual bool updateNode();
    virtual void loseFocus();
    virtual void signal(int signal, float value);
    virtual void expire(const bool runScript);
    virtual void onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being);

    /* 0x2C */ int Life; // PSP 0x28
    /* 0x30 */ int Type;
};

// Inline bodies (their out-of-line copies are in inline/debouncenode_3614D0).
inline cDebounceNode::~cDebounceNode()
{
}

// Empty on the PS2 (slot name from the PSP vtable).
inline void cDebounceNode::onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being)
{
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_DEBOUNCENODE_H */
