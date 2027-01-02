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

std::shared_ptr<const DetailedPicture> Read(const ShownPicture& picture) {
  platform::PartReader file;
  if (!file.Open(picture.place) || file.Size() < kPackedHeader || file.Size() > (u64{256} << 20)) return nullptr;
  const auto out = std::make_shared<DetailedPicture>();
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
  for (size_t i = 0; picture.white != 255 && i < out->bytes.size(); ++i) {
    if (i % 4 != 3) out->bytes[i] = static_cast<u8>((out->bytes[i] * picture.white + 127) / 255);
  }
  return out;
}

std::shared_ptr<const DetailedPicture> ReadOnce(const ShownPicture& picture) {
  const std::string place = picture.place + "\n" + std::to_string(picture.white);
  {
    const std::lock_guard lock(gMutex);
    if (const auto it = gRead.find(place); it != gRead.end()) {
      if (auto had = it->second.lock()) return had;
    }
  }
  std::shared_ptr<const DetailedPicture> out = Read(picture);
  const std::lock_guard lock(gMutex);
  gRead[place] = out;
  return out;
}

thread_local bool tLater = false;

}  // namespace

DetailLater::DetailLater() : before_(tLater) { tLater = true; }
DetailLater::~DetailLater() { tLater = before_; }

void SetShownPictures(std::shared_future<std::shared_ptr<const ShownPictures>> pictures) {
  const std::lock_guard lock(gMutex);
  gPictures = std::move(pictures);
  gRead.clear();
}

void WaitForShownPictures(double seconds) {
  if (const auto latest = Latest(); latest.valid()) latest.wait_for(std::chrono::duration<double>(seconds));
}

bool HasShownPictures() {
  const auto latest = Latest();
  if (!latest.valid() || latest.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
  const std::shared_ptr<const ShownPictures> pictures = latest.get();
  return pictures && !pictures->empty();
}

ShownPicture ShownPlace(const Image& image, bool storedAlpha) {
  const auto latest = Latest();
  if (!latest.valid() || latest.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return {};
  const std::shared_ptr<const ShownPictures> pictures = latest.get();
  if (!pictures || pictures->empty() || image.Empty()) return {};
  const auto found = pictures->find(PictureKey(image, storedAlpha));
  return found == pictures->end() ? ShownPicture{} : found->second;
}

void ShowDetail(Image& image, bool storedAlpha) {
  if (const auto latest = Latest(); tLater && latest.valid() && latest.wait_for(std::chrono::seconds(0)) != std::future_status::ready && !image.Empty()) {
    image.detail = std::make_shared<DetailedPicture>(DetailedPicture{{}, {}, [latest, key = PictureKey(image, storedAlpha)]() -> std::shared_ptr<const DetailedPicture> {
      const std::shared_ptr<const ShownPictures> pictures = latest.get();
      const auto found = pictures ? pictures->find(key) : ShownPictures::const_iterator{};
      return !pictures || found == pictures->end() ? nullptr : ReadOnce(found->second);
    }});
    return;
  }
  const ShownPicture place = ShownPlace(image, storedAlpha);
  if (place.place.empty()) return;
  if (tLater) image.detail = std::make_shared<DetailedPicture>(DetailedPicture{{}, {}, [place] { return ReadOnce(place); }});
  else image.detail = ReadOnce(place);
}

}  // namespace ssx::games::common
