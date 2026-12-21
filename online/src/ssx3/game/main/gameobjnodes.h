// Copied from SSX 3 (the decomp's src/main/gameobjnodes.h).
#ifndef MAIN_GAMEOBJNODES_H
#define MAIN_GAMEOBJNODES_H

#include "common.h"
#include "object/objnode.h"
#include "visualfx/aivisualeffectsman.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// The object nodes that update and render cGame's effect and stats managers (PSP names). cGame::load makes
// each with its manager; their methods are in main/gamerender.

// Updates and renders the AI visual effects. Size 0x14.
class cAIVisualEffectsObjNode : public cObjNode {
public:
    cAIVisualEffectsObjNode() : cObjNode(6) { aivisualEffectsMan = cAIVisualEffectsMan::construct(); }
    ~cAIVisualEffectsObjNode();
    void update();
    void render();

    /* 0x10 */ cAIVisualEffectsMan* aivisualEffectsMan;
};

// Out-of-line copies in inline/game_244240 (#pragma implementation).

inline cAIVisualEffectsObjNode::~cAIVisualEffectsObjNode()
{
    delete aivisualEffectsMan;
}

inline void cAIVisualEffectsObjNode::update()
{
    aivisualEffectsMan->update(); // descriptive name
}

inline void cAIVisualEffectsObjNode::render()
{
    aivisualEffectsMan->render(); // descriptive name
}

} // namespace ssx::online::ssx3::game

#endif /* MAIN_GAMEOBJNODES_H */
