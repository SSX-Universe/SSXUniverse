#pragma once

#include "ssx/install/importer.h"

namespace ssx::games::tricky {

// Install-time logic: identifies the disc, unpacks it, and cuts the launcher's logos and style from it. How the game
// will be hosted is not decided yet (AGENTS.md: decided per title in an ADR).
const install::GameImporter& Importer();

}  // namespace ssx::games::tricky
