#include "ssx/launcher/mod_pictures.h"

#include "ssx/core/log.h"
#include "ssx/platform/http.h"
#include "ssx/platform/png.h"

#include <algorithm>
#include <utility>

namespace ssx::launcher {
namespace {

constexpr u64 kLargestFile = 16u << 20;
constexpr u32 kLongestRead = 4096;
constexpr u32 kLongestShown = 640;  // pixels; the page shows them at about half a screen's height at most
constexpr size_t kKept = 60;        // far more than are in view
constexpr int kThreads = 3;         // a page of them comes one after another otherwise, each after a wait

}  // namespace

ModPictures::~ModPictures() {
  {
    const std::lock_guard lock(mutex_);
    quit_ = true;
    *stop_ = true;
  }
  wake_.notify_all();
  for (std::thread& t : threads_) t.join();
}

ModPictures::Picture& ModPictures::Of(const std::string& url) {
  const auto [it, fresh] = pictures_.try_emplace(url);
  it->second.asked = frame_;
  if (!fresh) return it->second;
  it->second.number = ++last_;
  {
    const std::lock_guard lock(mutex_);
    wanted_.push_back({url, last_, stop_});
  }
  while (threads_.size() < kThreads) threads_.emplace_back([this] { Work(); });
  wake_.notify_one();
  return it->second;
}

void ModPictures::Update() {
  ++frame_;
  std::vector<Came> came;
  {
    const std::lock_guard lock(mutex_);
    came.swap(came_);
  }
  for (Came& c : came) {
    const auto it = pictures_.find(c.of.url);
    if (it == pictures_.end() || it->second.number != c.of.number) continue;  // let go of since
    it->second.state = c.image.Empty() ? State::Failed : State::Here;
    it->second.image = std::move(c.image);
  }
  while (pictures_.size() > kKept) {
    const auto oldest = std::min_element(pictures_.begin(), pictures_.end(), [](const auto& a, const auto& b) { return a.second.asked < b.second.asked; });
    if (oldest->second.asked + 2 > frame_) break;  // all are in view
    const u32 number = oldest->second.number;
    {
      const std::lock_guard lock(mutex_);
      std::erase_if(wanted_, [&](const Wanted& w) { return w.number == number; });
    }
    gone_.push_back(number);
    pictures_.erase(oldest);
  }
}

void ModPictures::Clear() {
  for (const auto& [url, p] : pictures_) gone_.push_back(p.number);
  pictures_.clear();
  const std::lock_guard lock(mutex_);
  *stop_ = true;
  stop_ = std::make_shared<std::atomic<bool>>(false);
  wanted_.clear();
  came_.clear();
}

std::vector<u32> ModPictures::TakeGone() { return std::exchange(gone_, {}); }

bool ModPictures::Read(const std::vector<u8>& png, Image& out) {
  if (!platform::DecodePng(png, kLongestRead, out) || out.Empty()) return out = {}, false;
  for (u32 longest = std::max(out.width, out.height); longest > kLongestShown; longest = std::max(out.width, out.height)) {  // by half at most each time, or pixels are left out
    const u32 to = std::max(kLongestShown, (longest + 1) / 2);
    out = Scaled(out, std::max(1u, out.width * to / longest), std::max(1u, out.height * to / longest));
  }
  return true;
}

void ModPictures::Work() {
  std::unique_lock lock(mutex_);
  while (true) {
    wake_.wait(lock, [&] { return quit_ || !wanted_.empty(); });
    if (quit_) return;
    Came came{std::move(wanted_.back()), {}};
    wanted_.pop_back();
    lock.unlock();
    std::vector<u8> bytes;
    std::string error;
    const platform::HttpRules rules{.most = kLargestFile, .thisMachine = thisMachine_, .stop = came.of.stop.get()};
    const bool got = platform::HttpGet(came.of.url, rules, [&](const void* data, size_t size) {
      const u8* const from = static_cast<const u8*>(data);
      return bytes.insert(bytes.end(), from, from + size), true;
    }, error);
    if (!*came.of.stop && (!got || !Read(bytes, came.image))) log::Warn("Mods: no picture from {}: {}", came.of.url, got ? "it isn't a PNG that can be read" : error);
    lock.lock();
    if (!*came.of.stop) came_.push_back(std::move(came));
  }
}

}  // namespace ssx::launcher
