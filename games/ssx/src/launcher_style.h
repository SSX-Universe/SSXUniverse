#pragma once

#include "ssx/install/importer.h"

namespace ssx::games::ssx {

// The launcher's logos and style for SSX (2000), made from the disc into ctx.artDir. Cosmetic: problems are logged, never
// fatal to the install.
void MakeLauncherArt(install::ImportContext& ctx);

}  // namespace ssx::games::ssx
