#include "ssx/install/xbox_image.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <set>

namespace ssx::install {
namespace {

constexpr u64 kSector = 2048;
constexpr u32 kLargestFolder = 1u << 20;  // far more than any disc has
constexpr size_t kMostFiles = 1u << 16;
constexpr int kDeepest = 16;

u32 Little(const u8* b) { return b[0] | b[1] << 8 | b[2] << 16 | static_cast<u32>(b[3]) << 24; }

}  // namespace

bool XboxImage::Open(const std::string& path) { return own_.Open(path) && Open(own_); }

bool XboxImage::Open(platform::FileReader& image) {
  constexpr std::string_view kMagic = "MICROSOFT*XBOX*MEDIA";
  files_.clear();
  image_ = &image;
  // The game's part of the disc starts at its beginning in an image of that alone, else after the part that a DVD player shows.
  for (const u64 start : {u64{0}, u64{0x18300000}}) {
    std::array<u8, 0x1C> head;
    if (!image.ReadAt(start + 32 * kSector, head.data(), head.size()) || !std::equal(kMagic.begin(), kMagic.end(), head.begin())) continue;
    AddFolder(start, Little(&head[0x14]), Little(&head[0x18]), "", 0);
    return true;
  }
  return false;
}

void XboxImage::AddFolder(u64 start, u32 sector, u32 size, const std::string& within, int depth) {
  constexpr size_t kHead = 14;
  constexpr u8 kFolder = 0x10;
  std::vector<u8> folder(size <= kLargestFolder && depth < kDeepest ? size : 0);
  if (folder.empty() || !image_->ReadAt(start + sector * kSector, folder.data(), folder.size())) return;
  std::vector<size_t> next{0};
  std::set<size_t> seen;
  while (!next.empty() && files_.size() < kMostFiles) {
    const size_t at = next.back();
    next.pop_back();
    if (at + kHead > folder.size() || !seen.insert(at).second) continue;
    const size_t length = folder[at + 13];
    if (at + kHead + length > folder.size()) continue;
    for (const size_t side : {at, at + 2}) {
      const size_t words = folder[side] | folder[side + 1] << 8;
      if (words != 0 && words != 0xFFFF) next.push_back(words * 4);
    }
    const std::string name(folder.begin() + static_cast<std::ptrdiff_t>(at + kHead), folder.begin() + static_cast<std::ptrdiff_t>(at + kHead + length));
    if (name.empty() || name == "." || name == ".." || name.find_first_of("/\\") != std::string::npos) continue;
    const u32 where = Little(&folder[at + 4]), bytes = Little(&folder[at + 8]);
    if (folder[at + 12] & kFolder) AddFolder(start, where, bytes, within + name + "/", depth + 1);
    else files_.push_back({within + name, start + where * kSector, bytes});
  }
}

const XboxImage::File* XboxImage::Find(std::string_view path) const {
  const auto file = std::find_if(files_.begin(), files_.end(), [&](const File& f) {
    return f.path.size() == path.size() && std::equal(path.begin(), path.end(), f.path.begin(), [](char a, char b) { return std::tolower(static_cast<u8>(a)) == std::tolower(static_cast<u8>(b)); });
  });
  return file == files_.end() ? nullptr : &*file;
}

bool XboxImage::Read(const File& file, std::vector<u8>& out) {
  if (!image_ || file.offset > image_->Size() || file.size > image_->Size() - file.offset) return false;
  out.resize(file.size);
  return image_->ReadAt(file.offset, out.data(), out.size());
}

}  // namespace ssx::install
