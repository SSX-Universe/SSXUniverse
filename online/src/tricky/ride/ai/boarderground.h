// Copied from SSX Tricky's decomp (ai/boarderground.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_BOARDERGROUND_H
#define RIDE_AI_BOARDERGROUND_H

#include "riding.h"
#include "math/vector.h"

namespace ssx::online::tricky::ride {
// What ai/boarderground gives other files.

// The way down a slope with this normal; other where the ground is level.
t4Vector getDownHill(const t4Vector& normal, const t4Vector& other);

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_BOARDERGROUND_H */
