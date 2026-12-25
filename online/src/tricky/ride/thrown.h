// What riders throw up and trail, from the game's drawing (render/graphicsman.h) to what the engine draws.
#pragma once

#include "render/graphicsman.h"
#include "ssx/online/course_effects.h"

#include <memory>

namespace ssx::online::tricky {

// Null for nothing. What isn't a number is left out.
std::shared_ptr<const RiderSpray> SprayOf(const ride::tThrown& thrown);

}  // namespace ssx::online::tricky
