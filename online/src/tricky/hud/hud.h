#pragma once

#include "ssx/online/hud.h"

#include <memory>
#include <string>

namespace ssx::online::tricky {

// SSX Tricky's race display, countdown, finish and results, drawn by the game's own code (this folder) from the install's
// pictures, letters and texts. This file is ours. Null, saying why, if they can't be read.
std::unique_ptr<online::Hud> MakeHud(const std::string& filesDir, std::string* error);

}  // namespace ssx::online::tricky
