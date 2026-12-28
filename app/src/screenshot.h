#pragma once

#include "ssx/core/math.h"
#include "ssx/rhi/types.h"

#include <deque>
#include <future>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace ssx::app {

// A picture as a PNG file has it; empty on failure.
std::vector<u8> PngOf(const rhi::ImageData& image);

// Writes a captured frame as a PNG. Returns false on failure.
bool WritePng(const std::string& path, const rhi::ImageData& image);

// Keeps the part of a captured frame that shows a game (`area`, in its pixels) as a picture of the player's: a PNG named
// after the game and the time, in `folder`. Returns its file name, or nothing on failure.
std::string SavePicture(const std::string& folder, const std::string& game, const rhi::ImageData& image, const Rect& area);

// SavePicture on a thread of its own, as packing a large picture would hold a race up. Waits for what is left when it goes.
class PictureSaver {
public:
  void Save(std::string folder, std::string game, rhi::ImageData image, const Rect& area);
  // What SavePicture said of one that is done since the last call.
  std::optional<std::string> TakeDone();
  void Finish();  // waits for all of them

private:
  std::mutex one_;  // at a time, so that no two pick the same name
  std::deque<std::future<std::string>> saving_;
};

}  // namespace ssx::app
