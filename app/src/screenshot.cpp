#include "screenshot.h"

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
  return stbi_write_png(path.c_str(), static_cast<int>(image.width), static_cast<int>(image.height), 4, image.rgba.data(),
                        static_cast<int>(image.width * 4)) != 0;
}

}  // namespace ssx::app
