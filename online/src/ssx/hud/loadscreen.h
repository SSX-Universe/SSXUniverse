#pragma once

#include "ssx/online/loading.h"

#include <memory>
#include <string>

namespace ssx::online::ssx1 {

// SSX (2000)'s loading screen before a race, from the install's pictures, letters and texts. This file is ours. Null, saying
// why, if they can't be read.
std::unique_ptr<LoadingScreen> MakeLoadingScreen(const std::string& filesDir, const LoadingEvent& event, std::string* error);

}  // namespace ssx::online::ssx1
