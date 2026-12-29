#include "ssx/games/common/art.h"

#include <algorithm>
#include <cmath>
#include <climits>

namespace ssx::games::common {

Image CropVisible(const Image& image, const Rect& region, float margin) {
  const Rect bounds = VisibleBounds(image, region);
  if (bounds.Empty()) return {};
  const Rect padded = bounds.Inflated(margin).Intersected(Rect(0, 0, static_cast<float>(image.width), static_cast<float>(image.height)));
  return Crop(image, static_cast<u32>(padded.x), static_cast<u32>(padded.y), static_cast<u32>(padded.w), static_cast<u32>(padded.h));
}

void WidenStoredAlpha(Image& image) {
  for (size_t a = 3; a < image.rgba.size(); a += 4) image.rgba[a] = static_cast<u8>(std::min(255, image.rgba[a] * 2));
}

bool TakeAlpha(std::vector<u8>& rgba, u32 width, u32 height, std::span<const u8> from, u32 fromWidth, u32 fromHeight) {
  if (rgba.size() < size_t{width} * height * 4 || from.empty() || from.size() < size_t{fromWidth} * fromHeight * 4) return false;
  for (size_t i = 3; i < rgba.size(); i += 4) {
    if (rgba[i] != 255) return false;
  }
  for (u32 y = 0; y < height; ++y) {
    for (u32 x = 0; x < width; ++x) {
      const size_t at = u64{y} * fromHeight / height * fromWidth + u64{x} * fromWidth / width;
      rgba[(size_t{y} * width + x) * 4 + 3] = from[at * 4 + 3];
    }
  }
  return true;
}

void MakeOpaque(Image& image) {
  for (size_t a = 3; a < image.rgba.size(); a += 4) image.rgba[a] = 255;
}

Image JoinPictures(std::span<const PlacedPicture> pieces) {
  int left = INT_MAX, top = INT_MAX, right = INT_MIN, bottom = INT_MIN;
  for (const PlacedPicture& p : pieces) {
    if (!p.image || p.image->Empty()) continue;
    left = std::min(left, p.x);
    top = std::min(top, p.y);
    right = std::max(right, p.x + static_cast<int>(p.image->width));
    bottom = std::max(bottom, p.y + static_cast<int>(p.image->height));
  }
  Image out;
  if (left >= right || top >= bottom) return out;
  out.width = static_cast<u32>(right - left);
  out.height = static_cast<u32>(bottom - top);
  out.rgba.assign(static_cast<size_t>(out.width) * out.height * 4, 0);
  for (const PlacedPicture& p : pieces) {
    if (!p.image || p.image->Empty()) continue;
    for (u32 y = 0; y < p.image->height; ++y) {
      for (u32 x = 0; x < p.image->width; ++x) {
        const u8* s = &p.image->rgba[(static_cast<size_t>(y) * p.image->width + x) * 4];
        u8* d = &out.rgba[(static_cast<size_t>(y + p.y - top) * out.width + (x + p.x - left)) * 4];
        const int a = s[3], keep = 255 - a;
        const int outA = a + d[3] * keep / 255;
        for (int c = 0; c < 3; ++c) {
          d[c] = outA ? static_cast<u8>((s[c] * a + d[c] * d[3] * keep / 255) / outA) : 0;
        }
        d[3] = static_cast<u8>(outA);
      }
    }
  }
  return out;
}

Image StretchAcross(const Image& image, u32 width) {
  Image out{width, image.height, std::vector<u8>(static_cast<size_t>(width) * image.height * 4)};
  for (u32 x = 0; x < width; ++x) {
    const float at = std::max(0.0f, (static_cast<float>(x) + 0.5f) * static_cast<float>(image.width) / static_cast<float>(width) - 0.5f);
    const u32 left = static_cast<u32>(at), right = std::min(left + 1, image.width - 1);
    const float share = at - static_cast<float>(left);
    for (u32 y = 0; y < image.height; ++y) {
      const u8* const row = &image.rgba[static_cast<size_t>(y) * image.width * 4];
      for (u32 c = 0; c < 4; ++c) {
        const float value = static_cast<float>(row[left * 4 + c]) * (1.0f - share) + static_cast<float>(row[right * 4 + c]) * share;
        out.rgba[(static_cast<size_t>(y) * width + x) * 4 + c] = static_cast<u8>(std::lround(value));
      }
    }
  }
  return out;
}

}  // namespace ssx::games::common
