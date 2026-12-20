#pragma once

#include "ssx/online/ssx3/content.h"
#include "ssx/online/hud.h"
#include "ssx/online/style.h"

#include <memory>
#include <string>

namespace ssx::online::ssx3 {

// SSX 3's style of play for SSX Online. Its HUD comes from an install's unpacked files.
std::unique_ptr<online::Style> MakeOnlineStyle(std::string filesDir = {}, OnlineOptions options = {});

// Holds the riding against rides recorded in the game itself (its test option record_ride=<file>) on the same course, and
// logs how far apart the two are. False if the file can't be read.
bool CheckRide(const online::Ground& ground, const std::string& path);

}  // namespace ssx::online::ssx3
