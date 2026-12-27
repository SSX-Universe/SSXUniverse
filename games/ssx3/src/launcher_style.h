#pragma once

#include "ssx/install/importer.h"

namespace ssx::games::ssx3 {

// Makes the launcher's SSX 3 style (ssx/launcher/style.h) from the player's disc: the menus' colours, mountain, frame
// and lettering. Cosmetic: problems are logged, never fatal to the install.
void ExtractStyle(install::ImportContext& ctx);

}  // namespace ssx::games::ssx3
