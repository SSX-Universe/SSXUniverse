#include "ssx/games/common/shown_pictures.h"

#include "ssx/core/packed_image.h"
#include "ssx/games/common/texture_index.h"
#include "ssx/platform/file_part.h"
#include "ssx/platform/png.h"

#include <chrono>
#include <mutex>

namespace ssx::games::common {
namespace {

std::mutex gMutex;
std::shared_future<std::shared_ptr<const ShownPictures>> gPictures;
// Those in use, so that several riders in the same clothes have them once.
std::unordered_map<std::string, std::weak_ptr<const DetailedPicture>> gRead;

std::shared_future<std::shared_ptr<const ShownPictures>> Latest() {
  const std::lock_guard lock(gMutex);
  return gPictures;
}

std::shared_ptr<const DetailedPicture> Read(const std::string& place) {
  platform::PartReader file;
  if (!file.Open(place) || file.Size() < kPackedHeader || file.Size() > (u64{256} << 20)) return nullptr;
  auto out = std::make_shared<DetailedPicture>();
  std::vector<u8> bytes(kPackedHeader);
  if (!file.ReadAt(0, bytes.data(), bytes.size())) return nullptr;
  if (ReadPackedInfo(bytes, file.Size(), out->info)) {
    out->bytes.resize(static_cast<size_t>(PackedOffset(out->info, out->info.levels) - kPackedHeader));
    if (!file.ReadAt(kPackedHeader, out->bytes.data(), out->bytes.size())) return nullptr;
    WidenPackedAlpha(out->bytes);
    return out;
  }
  bytes.resize(static_cast<size_t>(file.Size()));
  Image image;
  if (!file.ReadAt(0, bytes.data(), bytes.size()) || !platform::DecodePng(bytes, 4096, image) || image.Empty()) return nullptr;
  out->info = {image.width, image.height, 0};
  out->bytes = std::move(image.rgba);
  return out;
}

}  // namespace

void SetShownPictures(std::shared_future<std::shared_ptr<const ShownPictures>> pictures) {
  const std::lock_guard lock(gMutex);
  gPictures = std::move(pictures);
  gRead.clear();
}

void WaitForShownPictures() {
  if (const auto latest = Latest(); latest.valid()) latest.wait();
}

bool HasShownPictures() {
  const auto latest = Latest();
  if (!latest.valid() || latest.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
  const std::shared_ptr<const ShownPictures> pictures = latest.get();
  return pictures && !pictures->empty();
}

std::string ShownPlace(const Image& image, bool storedAlpha) {
  const auto latest = Latest();
  if (!latest.valid() || latest.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return {};
  const std::shared_ptr<const ShownPictures> pictures = latest.get();
  if (!pictures || pictures->empty() || image.Empty()) return {};
  const auto found = pictures->find(PictureKey(image, storedAlpha));
  return found == pictures->end() ? std::string() : found->second;
}

void ShowDetail(Image& image, bool storedAlpha) {
  const std::string place = ShownPlace(image, storedAlpha);
  if (place.empty()) return;
  {
    const std::lock_guard lock(gMutex);
    if (const auto it = gRead.find(place); it != gRead.end()) image.detail = it->second.lock();
  }
  if (image.detail) return;
  image.detail = Read(place);
  const std::lock_guard lock(gMutex);
  gRead[place] = image.detail;
}

}  // namespace ssx::games::common
