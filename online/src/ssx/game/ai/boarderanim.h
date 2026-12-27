// What of SSX (2000)'s ai/boarderanim is here (boarderanim.cpp).
#ifndef AI_BOARDERANIM_H
#define AI_BOARDERANIM_H

#include "animation/animbank.h"
#include "animation/animblend.h"

namespace ssx::online::ssx1::game {

// Poses the parts of a rider from a sequence: `poses` has one for each tModelPartId, or none for a part that he doesn't have.
void setupAnimation(cBoarderSequence* state, tBlendedPose* const (&poses)[17]);

} // namespace ssx::online::ssx1::game

#endif
