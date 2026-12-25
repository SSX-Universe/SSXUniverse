#pragma once

#include "ssx/install/importer.h"

#include <string>

namespace ssx::games::tricky {

// Writes the menus' sounds and music, from the disc, into the launcher style's folder. Returns the lines of the style that
// name them; what can't be read is left out.
std::string ExtractStyleSounds(install::ImportContext& ctx, const std::string& dir);

}  // namespace ssx::games::tricky
