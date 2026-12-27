#pragma once

#include "ssx/install/importer.h"

namespace ssx::games::ssx {

// The pictures of riders and courses for SSX Online's lobby, cut from the disc's loading screens into ctx.artDir. Cosmetic:
// the lobby shows initials for whatever isn't there.
void MakeLobbyPictures(install::ImportContext& ctx);

}  // namespace ssx::games::ssx
