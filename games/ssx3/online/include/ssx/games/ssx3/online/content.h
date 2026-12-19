#pragma once

#include "ssx/online/content.h"

#include <memory>
#include <string>
#include <string_view>

namespace ssx::games::ssx3 {

// The content id of a course by the game's own code for it ("ARA1" -> "ssx3/course/ARA1").
std::string OnlineCourseId(std::string_view code);

// SSX 3's content for SSX Online, from an install's unpacked files (install::InstallPaths::files).
std::unique_ptr<online::Content> MakeOnlineContent(std::string filesDir);

}  // namespace ssx::games::ssx3
