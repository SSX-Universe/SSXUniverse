#include "ssx/games/common/art.h"

#include <algorithm>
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

}  // namespace ssx::games::common
