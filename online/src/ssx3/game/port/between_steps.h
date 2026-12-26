// SSX Online's own: where the course's things that move are between two steps of the race.
//
// The game drew a picture for every step. Here pictures come as often as the display wants them and lie between two steps,
// from a camera that is between them too, so a gate or a lift drawn where its last step left it shook against the snow.
// Only where they are drawn is changed: the game's own nodes keep what the step gave them.
#pragma once

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game::port {

// The world has gone on by a step.
void world_stepped();

// `count` matrices the thing `of` is to be drawn with, as `now` has them after the last step, at `gBoardTrailBetween` of the
// way there from the step before. Gives `now` itself when it wasn't drawn then, or has been put somewhere else since; what it
// gives is good until the next call.
const t4Matrix* between_steps(const void* of, const t4Matrix* now, int count);

} // namespace ssx::online::ssx3::game::port
