#pragma once

#include "ssx/online/loading.h"

#include <memory>
#include <string>
#include <string_view>

namespace ssx::online::ssx1 {

// SSX (2000)'s loading screen before a race, from the install's pictures, letters and texts. This file is ours. Null, saying
// why, if they can't be read.
std::unique_ptr<LoadingScreen> MakeLoadingScreen(const std::string& filesDir, const LoadingEvent& event, std::string* error);

// What CourseFacts::photo has of a course of the game, by its code; empty for any other.
Image PhotoOf(const std::string& filesDir, std::string_view code);

}  // namespace ssx::online::ssx1
