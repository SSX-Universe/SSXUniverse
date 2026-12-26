#include "screenshot.h"

#include "ssx/core/log.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <ctime>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace ssx::app {

bool WritePng(const std::string& path, const rhi::ImageData& image) {
  if (image.width == 0 || image.height == 0 || image.rgba.empty()) return false;
  // Through our own file writing, as the library's would misread a path with other letters than the computer's own.
  std::string png;
  const auto add = [](void* to, void* data, int size) { static_cast<std::string*>(to)->append(static_cast<const char*>(data), static_cast<size_t>(size)); };
  return stbi_write_png_to_func(add, &png, static_cast<int>(image.width), static_cast<int>(image.height), 4, image.rgba.data(), static_cast<int>(image.width * 4)) != 0 &&
         platform::WriteFile(path, png);
}

std::string SavePicture(const std::string& folder, const std::string& game, const rhi::ImageData& image, const Rect& area) {
  const u32 left = std::min(static_cast<u32>(std::max(area.x, 0.0f)), image.width);
  const u32 top = std::min(static_cast<u32>(std::max(area.y, 0.0f)), image.height);
  rhi::ImageData part;
  part.width = std::min(static_cast<u32>(std::max(area.w, 0.0f)), image.width - left);
  part.height = std::min(static_cast<u32>(std::max(area.h, 0.0f)), image.height - top);
  if (image.rgba.size() < static_cast<size_t>(image.width) * image.height * 4) return {};
  part.rgba.reserve(static_cast<size_t>(part.width) * part.height * 4);
  for (u32 y = 0; y < part.height; ++y) {
    const u8* row = image.rgba.data() + (static_cast<size_t>(top + y) * image.width + left) * 4;
    part.rgba.insert(part.rgba.end(), row, row + static_cast<size_t>(part.width) * 4);
  }
  for (size_t i = 3; i < part.rgba.size(); i += 4) part.rgba[i] = 255;

  const std::time_t now = std::time(nullptr);
  std::tm tm{};
#if defined(_WIN32)
  localtime_s(&tm, &now);
#else
  localtime_r(&now, &tm);
#endif
  char when[32];
  std::strftime(when, sizeof(when), "%Y-%m-%d %H.%M.%S", &tm);
  platform::CreateDirectories(folder);
  const std::string base = game + " " + when;
  std::string name = base + ".png";
  for (int n = 2; platform::PathExists(platform::JoinPath(folder, name)); ++n) name = base + " (" + std::to_string(n) + ").png";
  if (!WritePng(platform::JoinPath(folder, name), part)) {
    log::Error("Could not save the picture {}", platform::JoinPath(folder, name));
    return {};
  }
  log::Info("Saved the picture {} ({}x{})", platform::JoinPath(folder, name), part.width, part.height);
  return name;
}

}  // namespace ssx::app
