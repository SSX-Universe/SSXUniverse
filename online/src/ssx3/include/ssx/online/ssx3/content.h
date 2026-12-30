#pragma once

#include "ssx/games/common/ea_shape.h"
#include "ssx/online/content.h"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx::online::ssx3 {

// The content id of a course by the game's own code for it ("ARA1" -> "ssx3/course/ARA1").
std::string OnlineCourseId(std::string_view code);
// Of the events down a whole peak (1 to 3; 3 is all of them): a race, or for points its own way (the game's peak races and
// showoffs).
std::string OnlinePeakCourseId(int peak);
// The whole mountain, for a freeride only, with the game's map to go about it by.
std::string OnlineMountainCourseId();
// And of a rider by the key their portrait goes by ("zoe" -> "ssx3/rider/zoe").
std::string OnlineRiderId(std::string_view key);

// SSX 3's content for SSX Online, from an install's unpacked files (install::InstallPaths::files).
std::unique_ptr<online::Content> MakeOnlineContent(std::string filesDir);

// All textures of the mountain by their numbers, for who makes mods; alpha 255 is solid. Nothing where there is no mountain.
void WorldTextures(const std::string& filesDir, const std::function<void(u32 number, Image image)>& with);
// The same as they are stored.
void StoredWorldTextures(const std::string& filesDir, const std::function<void(u32 number, const games::common::RawShape& shape)>& with);

}  // namespace ssx::online::ssx3
