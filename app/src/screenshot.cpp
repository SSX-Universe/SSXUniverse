#include "screenshot.h"

#include "ssx/platform/filesystem.h"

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

}  // namespace ssx::app
