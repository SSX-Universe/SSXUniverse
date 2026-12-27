// Copied from SSX (2000)'s decomp (ps2/tick.h): changed only to run in SSX Online (// ONLINE:).
#ifndef PS2_TICK_H
#define PS2_TICK_H

#include "common.h"

namespace ssx::online::ssx1::game {
// The port's helpers for more than 60 updates a second. Here a step of the course is a 60th of a second, as in the original.
#define TICK_DT (1.0f / 60.0f)
static constexpr float port_tick_scale = 1.0f;
static inline int tickFrame60() { return 1; }
static inline float tickStep(float x) { return x; }
static inline float tickKeep(float x) { return x; }
static inline float tickPart(float x) { return x; }

} // namespace ssx::online::ssx1::game

#endif /* PS2_TICK_H */
