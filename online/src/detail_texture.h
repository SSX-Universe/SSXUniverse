#pragma once

// Textures for pictures that a texture pack has in more detail (Image::detail).
#include "ssx/core/image.h"
#include "ssx/core/packed_image.h"
#include "ssx/platform/system_info.h"
#include "ssx/rhi/device.h"

#include <algorithm>
#include <bit>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

namespace ssx::online {

// A texture of a picture with all its smaller levels, made here and not by the graphics card (CommandList::GenerateMipmaps):
// a board was once seen with noise in them, where only its flat parts were right, which is what a card's way of packing what
// is drawn into looks like when it goes wrong.
inline rhi::TextureHandle MakeWithLevels(rhi::Device& device, Image image, const char* name) {
  const u32 levels = static_cast<u32>(std::bit_width(std::max(image.width, image.height)));
  const rhi::TextureHandle texture = device.CreateTexture({.width = image.width, .height = image.height, .mipLevels = levels, .debugName = name});
  if (!texture) return texture;
  for (u32 level = 0; level < levels; ++level) {
    if (level > 0) HalveImage(image);
    device.UpdateTexture(texture, {0, 0, image.width, image.height, level}, image.rgba.data(), image.rgba.size());
  }
  return texture;
}

// The graphics memory there is for them: each takes a small part of what is left at most, and loses its largest levels until it
// does, so there is always room for more.
class DetailRoom {
public:
  explicit DetailRoom(rhi::Device& device) : device_(device) {}
  void Empty() { left_ = 0, known_ = false; }

  // With all its smaller levels. `solid`: whatever its alpha is, it is to be opaque. No texture if there is no more in it than in the picture itself, whose longer side is `own`.
  rhi::TextureHandle Make(const DetailedPicture& d, u32 own, bool solid, const char* name) {
    if (!known_) {
      const u64 memory = platform::GraphicsMemory(device_.GetAdapterName());
      left_ = (memory > 0 ? memory : u64{2} << 30) / 3, known_ = true;  // the rest is the course's own, the screen's and other programs'
    }
    const auto longest = [&](u32 level) { return std::max(d.info.width, d.info.height) >> level; };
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
      return texture;
    }
    Image pixels = DetailPixels(d);
    while (u64{pixels.width} * pixels.height * 16 / 3 > left_ / kShare && std::min(pixels.width, pixels.height) > 1) HalveImage(pixels);
    if (std::max(pixels.width, pixels.height) < own) return {};
    for (size_t i = 3; solid && i < pixels.rgba.size(); i += 4) pixels.rgba[i] = 255;
    left_ -= std::min(left_, u64{pixels.width} * pixels.height * 16 / 3);
    return MakeWithLevels(device_, std::move(pixels), name);
  }

private:
  static constexpr u64 kShare = 64;
  rhi::Device& device_;
  u64 left_ = 0;
  bool known_ = false;
};

// Reads such pictures on a thread of its own, one after another: a whole course's are more than a disk brings in a moment.
class DetailAhead {
public:
  struct Picture {
    size_t texture = 0;  // whose it is, as whoever asked counts them
    u32 own = 0;         // the longer side of the game's
    const char* name = "";
    std::shared_ptr<const DetailedPicture> detail;  // as it was asked for; then what was read, or null
  };
  DetailAhead() : thread_([this] { Work(); }) {}
  ~DetailAhead() {
    {
      const std::lock_guard lock(mutex_);
      stop_ = true;
    }
    wake_.notify_all();
    thread_.join();
  }
  DetailAhead(const DetailAhead&) = delete;
  DetailAhead& operator=(const DetailAhead&) = delete;

  void Ask(Picture picture) {
    {
      const std::lock_guard lock(mutex_);
      asked_.push_back(std::move(picture));
      ++left_;
    }
    wake_.notify_all();
  }
  bool Take(Picture& out) {
    {
      const std::lock_guard lock(mutex_);
      if (read_.empty()) return false;
      out = std::move(read_.front());
      read_.pop_front();
      --left_;
    }
    wake_.notify_all();
    return true;
  }
  bool Done() const {
    const std::lock_guard lock(mutex_);
    return left_ == 0;
  }

private:
  static constexpr size_t kMostWaiting = 16;  // of those read and not yet taken
  void Work() {
    std::unique_lock lock(mutex_);
    for (;;) {
      wake_.wait(lock, [&] { return stop_ || (!asked_.empty() && read_.size() < kMostWaiting); });
      if (stop_) return;
      Picture picture = std::move(asked_.front());
      asked_.pop_front();
      lock.unlock();
      picture.detail = picture.detail->later ? picture.detail->later() : picture.detail;
      lock.lock();
      read_.push_back(std::move(picture));
    }
  }
  mutable std::mutex mutex_;
  std::condition_variable wake_;
  std::deque<Picture> asked_, read_;
  size_t left_ = 0;
  bool stop_ = false;
  std::thread thread_;  // the last: it uses the others
};

}  // namespace ssx::online
