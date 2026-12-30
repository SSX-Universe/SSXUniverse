#pragma once

// Textures for pictures that a texture pack has in more detail (Image::detail).
#include "ssx/core/image.h"
#include "ssx/core/packed_image.h"
#include "ssx/platform/system_info.h"
#include "ssx/rhi/device.h"

#include <algorithm>
#include <bit>

namespace ssx::online {

// The graphics memory there is for them: each takes a small part of what is left at most, and loses its largest levels until it
// does, so there is always room for more.
class DetailRoom {
public:
  explicit DetailRoom(rhi::Device& device) : device_(device) {}
  void Empty() { left_ = 0, known_ = false; }

  // With all its smaller levels, but for those of RGBA: `needsMipmaps` says whether they are still to be made. `solid`: whatever
  // its alpha is, it is to be opaque. No texture if there is no more in it than in the picture itself.
  rhi::TextureHandle Make(const Image& image, bool solid, const char* name, bool& needsMipmaps) {
    if (!known_) {
      const u64 memory = platform::GraphicsMemory(device_.GetAdapterName());
      left_ = (memory > 0 ? memory : u64{2} << 30) / 3, known_ = true;  // the rest is the course's own, the screen's and other programs'
    }
    const DetailedPicture& d = *image.detail;
    const auto longest = [&](u32 level) { return std::max(d.info.width, d.info.height) >> level; };
    const u32 own = std::max(image.width, image.height);
    if (d.info.levels > 0 && device_.SupportsFormat(rhi::Format::BC7_Unorm)) {
      u32 level = 0;
      while (level + 1 < d.info.levels && PackedBytes(d.info.width >> level, d.info.height >> level) * 4 / 3 > left_ / kShare) ++level;
      if (longest(level) < own) return {};
      const u64 from = PackedOffset(d.info, level) - kPackedHeader, end = PackedOffset(d.info, d.info.levels) - kPackedHeader;
      std::vector<u8> changed;
      if (solid) changed.assign(d.bytes.begin() + static_cast<std::ptrdiff_t>(from), d.bytes.begin() + static_cast<std::ptrdiff_t>(end)), SolidPackedAlpha(changed);
      const u8* at = solid ? changed.data() : d.bytes.data() + from;
      const rhi::TextureHandle texture = device_.CreateTexture({.width = d.info.width >> level, .height = d.info.height >> level, .format = rhi::Format::BC7_Unorm,
                                                                .mipLevels = d.info.levels - level, .debugName = name});
      if (!texture) return {};
      for (u32 l = level; l < d.info.levels; ++l) {
        const u32 w = d.info.width >> l, h = d.info.height >> l;
        const size_t bytes = static_cast<size_t>(PackedBytes(w, h));
        device_.UpdateTexture(texture, {0, 0, w, h, l - level}, at, bytes);
        at += bytes;
      }
      left_ -= std::min(left_, end - from);
      needsMipmaps = false;
      return texture;
    }
    Image pixels = DetailPixels(d);
    while (u64{pixels.width} * pixels.height * 16 / 3 > left_ / kShare && std::min(pixels.width, pixels.height) > 1) HalveImage(pixels);
    if (std::max(pixels.width, pixels.height) < own) return {};
    for (size_t i = 3; solid && i < pixels.rgba.size(); i += 4) pixels.rgba[i] = 255;
    const u32 levels = static_cast<u32>(std::bit_width(std::max(pixels.width, pixels.height)));
    const rhi::TextureHandle texture = device_.CreateTexture({.width = pixels.width, .height = pixels.height, .usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::ColorTarget,
                                                              .mipLevels = levels, .debugName = name});
    if (!texture) return {};
    device_.UpdateTexture(texture, {0, 0, pixels.width, pixels.height}, pixels.rgba.data(), pixels.rgba.size());
    left_ -= std::min(left_, u64{pixels.width} * pixels.height * 16 / 3);
    needsMipmaps = levels > 1;
    return texture;
  }

private:
  static constexpr u64 kShare = 64;
  rhi::Device& device_;
  u64 left_ = 0;
  bool known_ = false;
};

}  // namespace ssx::online
