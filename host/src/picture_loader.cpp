#include "picture_loader.h"

#include "ssx/core/image.h"
#include "ssx/core/log.h"
#include "ssx/core/packed_image.h"
#include "ssx/platform/file_part.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/png.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace ssx::host {
namespace {

constexpr u32 kLongestPicture = 4096;
constexpr u32 kLongestTexture = 8192;  // on the oldest machines that can run this
constexpr u64 kShare = 32;             // each may take one part in so many of the memory that is left

}  // namespace

PictureLoader::PictureLoader(u64 memory, bool packed) : left_(memory), packed_(packed) {
  const u32 count = std::clamp(std::thread::hardware_concurrency() / 2, 1u, 4u);
  for (u32 i = 0; i < count; ++i) threads_.emplace_back([this] { Work(); });
}

PictureLoader::~PictureLoader() {
  {
    const std::lock_guard lock(mutex_);
    stop_ = true;
  }
  work_.notify_all();
  for (std::thread& t : threads_) t.join();
}

void PictureLoader::Ask(PictureRequest request) {
  {
    const std::lock_guard lock(mutex_);
    asked_.push_back(std::move(request));
  }
  work_.notify_one();
}

void PictureLoader::Forget(u64 ticket, u64 bytes) {
  {
    const std::lock_guard lock(mutex_);
    if (bytes > 0) {
      left_ += bytes;
    } else if (busy_.contains(ticket)) {
      dropped_.insert(ticket);
    } else if (const auto it = std::find_if(read_.begin(), read_.end(), [&](const LoadedPicture& p) { return p.ticket == ticket; }); it != read_.end()) {
      left_ += it->Memory();
      waiting_ -= it->pixels.size();
      read_.erase(it);
    } else {
      std::erase_if(asked_, [&](const PictureRequest& r) { return r.ticket == ticket; });
    }
  }
  work_.notify_all();
  done_.notify_all();
}

void PictureLoader::Wait(int milliseconds) {
  std::unique_lock lock(mutex_);
  done_.wait_for(lock, std::chrono::milliseconds(milliseconds), [&] { return (asked_.empty() && busy_.empty()) || waiting_ >= kMostWaiting; });
}

bool PictureLoader::Take(LoadedPicture& out) {
  {
    const std::lock_guard lock(mutex_);
    if (read_.empty()) return false;
    out = std::move(read_.front());
    read_.pop_front();
    waiting_ -= out.pixels.size();
  }
  work_.notify_all();
  return true;
}

void PictureLoader::Work() {
  platform::PartReader file;  // often of the same zip as the last one
  std::unique_lock lock(mutex_);
  for (;;) {
    work_.wait(lock, [&] { return stop_ || (!asked_.empty() && waiting_ < kMostWaiting); });
    if (stop_) return;
    PictureRequest request = std::move(asked_.front());
    asked_.pop_front();
    busy_.insert(request.ticket);
    lock.unlock();
    LoadedPicture picture;
    picture.ticket = request.ticket;
    if (!Read(file, request, picture)) {
      log::Warn("A mod's picture can't be read: {}", request.path);
      picture = {request.ticket, 0, 0, 0, {}};
    }
    lock.lock();
    if (asked_.empty()) {  // the player may replace or remove the mod meanwhile
      lock.unlock();
      file.Close();
      lock.lock();
    }
    busy_.erase(request.ticket);
    if (dropped_.erase(request.ticket) > 0) {
      left_ += picture.Memory();
    } else {
      waiting_ += picture.pixels.size();
      read_.push_back(std::move(picture));
    }
    done_.notify_all();
  }
}

bool PictureLoader::Read(platform::PartReader& file, PictureRequest& request, LoadedPicture& out) {
  Image image;
  std::vector<u8> bytes;
  float solid = request.alpha;
  PackedInfo info;
  const bool own = request.path.empty();
  if (!own && !file.Open(request.path)) return false;
  bytes.resize(own ? 0 : static_cast<size_t>(std::min<u64>(file.Size(), kPackedHeader)));
  if (own) {
    image = std::move(request.own);
    if (image.Empty()) return false;
    solid = 1;
  } else if (!bytes.empty() && file.ReadAt(0, bytes.data(), bytes.size()) && ReadPackedInfo(bytes, file.Size(), info)) {
    // As the graphics card takes it: from the largest level there is room for.
    const bool whole = packed_ && request.across >= 1 && request.down >= 1 && request.layers.empty();
    u32 level = 0;
    {
      const std::lock_guard lock(mutex_);
      const u64 most = left_ / kShare / (whole ? 1 : 4);  // unpacked it is four times as much
      while (level + 1 < info.levels && Bytes(info.width >> level, info.height >> level, true) > most && (std::max(info.width, info.height) >> (level + 1)) >= std::max(request.least, 1u)) ++level;
      if (whole) left_ -= std::min(Bytes(info.width >> level, info.height >> level, true), left_);
    }
    const u64 from = PackedOffset(info, level);
    bytes.resize(static_cast<size_t>(PackedOffset(info, whole ? info.levels : level + 1) - from));
    out.width = info.width >> level;
    out.height = info.height >> level;
    if (whole) out.packedLevels = info.levels - level;
    if (!file.ReadAt(from, bytes.data(), bytes.size())) {
      const std::lock_guard lock(mutex_);
      if (whole) left_ += out.Memory();
      return false;
    }
    if (whole) {
      out.pixels = std::move(bytes);
      return true;
    }
    UnpackImage(bytes, out.width, out.height, image);
    solid = 1;  // that is in it already
  } else {
    bytes.resize(static_cast<size_t>(file.Size()));
    if (bytes.empty() || !file.ReadAt(0, bytes.data(), bytes.size()) || !platform::DecodePng(bytes, kLongestPicture, image) || image.Empty()) return false;
  }
  const auto scale = [](float share) { return static_cast<u32>(std::lround(std::clamp(share, 0.0f, 1.0f) * 255.0f)); };
  if (const u32 alpha = scale(solid); alpha != 255) {
    for (size_t i = 3; i < image.rgba.size(); i += 4) image.rgba[i] = static_cast<u8>((image.rgba[i] * alpha + 127) / 255);
  }
  if (request.brightness != 1.0f) {
    for (size_t i = 0; i < image.rgba.size(); ++i) {
      if (i % 4 != 3) image.rgba[i] = static_cast<u8>(std::clamp(std::lround(static_cast<float>(image.rgba[i]) * request.brightness), 0l, 255l));
    }
  }
  for (const PictureLayer& layer : request.layers) {
    Image over;
    if (file.Open(layer.path)) bytes.resize(static_cast<size_t>(file.Size()));
    else bytes.clear();
    if (bytes.empty() || !file.ReadAt(0, bytes.data(), bytes.size()) || !platform::DecodePng(bytes, kLongestPicture, over)) {
      log::Warn("A mod's picture can't be read: {}", layer.path);
      continue;
    }
    LayOver(image, over, layer.whole, static_cast<u8>(scale(request.alpha)));
  }
  const float across = std::clamp(request.across, 0.01f, 1.0f), down = std::clamp(request.down, 0.01f, 1.0f);
  const auto whole = [](u32 part, float share) { return std::max(static_cast<u32>(std::lround(static_cast<float>(part) / share)), part); };
  for (;;) {
    out.width = whole(image.width, across);
    out.height = whole(image.height, down);
    const u32 longest = std::max(out.width, out.height);
    const u64 memory = Bytes(out.width, out.height);
    if (longest <= kLongestTexture) {
      const std::lock_guard lock(mutex_);
      if (memory <= left_ / kShare || longest / 2 < std::max(request.least, 1u)) {
        left_ -= std::min(memory, left_);
        break;
      }
    }
    HalveImage(image);
  }
  if (out.width == image.width && out.height == image.height) {
    out.pixels = std::move(image.rgba);
    return true;
  }
  out.pixels.resize(size_t{out.width} * out.height * 4);
  for (u32 y = 0; y < out.height; ++y) {
    const u8* const from = &image.rgba[size_t{std::min(y, image.height - 1)} * image.width * 4];
    u8* const to = &out.pixels[size_t{y} * out.width * 4];
    std::memcpy(to, from, size_t{image.width} * 4);
    for (u32 x = image.width; x < out.width; ++x) std::memcpy(to + size_t{x} * 4, from + size_t{image.width - 1} * 4, 4);
  }
  return true;
}

}  // namespace ssx::host
