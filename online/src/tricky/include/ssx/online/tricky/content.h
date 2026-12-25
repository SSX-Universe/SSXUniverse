#pragma once

#include "ssx/online/content.h"

#include <memory>
#include <string>
#include <string_view>

namespace ssx::online::tricky {

// The content id of a course by what its files are called ("gari" -> "tricky/course/gari").
std::string OnlineCourseId(std::string_view code);
// That of a rider by what their files are called ("zoe" -> "tricky/rider/zoe").
std::string OnlineRiderId(std::string_view key);

// SSX Tricky's content for SSX Online, from an install's unpacked files (install::InstallPaths::files). Its courses and
// riders: it has no style of play yet, so somebody else's game has to be played with them.
std::unique_ptr<online::Content> MakeOnlineContent(std::string filesDir);

}  // namespace ssx::online::tricky
