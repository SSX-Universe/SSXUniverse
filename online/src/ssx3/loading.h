#pragma once

// The game's loading screen before an event (online::LoadingScreen), around its own code for it (game/main/gameloadstate.cpp).
#include "ssx/online/loading.h"

#include <memory>
#include <string>
#include <string_view>

namespace ssx::online::ssx3 {

// Null, with why, if a part of it can't be read.
std::unique_ptr<online::LoadingScreen> MakeLoadingScreen(const std::string& filesDir, const online::LoadingEvent& event, std::string* error);
// What that screen says about a course, by its file's name (such as "ARA1"), about a whole peak ("PEAK1") or the mountain.
online::CourseFacts FactsOf(const std::string& filesDir, std::string_view code);

}  // namespace ssx::online::ssx3
