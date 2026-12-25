#pragma once

#include "ssx/online/content.h"

#include <memory>
#include <string>
#include <string_view>

namespace ssx::online::tricky {

// The content id of a course by what its files are called ("gari" -> "tricky/course/gari").
std::string OnlineCourseId(std::string_view code);

// SSX Tricky's content for SSX Online, from an install's unpacked files (install::InstallPaths::files). Its courses so far:
// it has no riders yet, so somebody else's game has to be played on them.
std::unique_ptr<online::Content> MakeOnlineContent(std::string filesDir);

}  // namespace ssx::online::tricky
