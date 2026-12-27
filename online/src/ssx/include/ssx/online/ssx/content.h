#pragma once

#include "ssx/online/content.h"

#include <memory>
#include <string>
#include <string_view>

// SSX (2000)'s side is called ssx1 in the code: a namespace ssx in ssx would hide the outer one.
namespace ssx::online::ssx1 {

// The content id of a course by its key in the list of events ("snow" -> "ssx/course/snow").
std::string OnlineCourseId(std::string_view code);
// That of a rider ("zoe" -> "ssx/rider/zoe").
std::string OnlineRiderId(std::string_view key);

// SSX (2000)'s content for SSX Online, from an install's unpacked files (install::InstallPaths::files). Its courses so far.
std::unique_ptr<online::Content> MakeOnlineContent(std::string filesDir);

}  // namespace ssx::online::ssx1
