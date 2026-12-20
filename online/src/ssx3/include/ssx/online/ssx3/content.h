#pragma once

#include "ssx/online/content.h"

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx::online::ssx3 {

// The content id of a course by the game's own code for it ("ARA1" -> "ssx3/course/ARA1").
std::string OnlineCourseId(std::string_view code);
// And of a rider by the key their portrait goes by ("zoe" -> "ssx3/rider/zoe").
std::string OnlineRiderId(std::string_view key);

// The player's settings for SSX 3 (games/ssx3/options.h), by key.
using OnlineOptions = std::vector<std::pair<std::string, std::string>>;

// SSX 3's content for SSX Online, from an install's unpacked files (install::InstallPaths::files).
std::unique_ptr<online::Content> MakeOnlineContent(std::string filesDir, OnlineOptions options = {});

}  // namespace ssx::online::ssx3
