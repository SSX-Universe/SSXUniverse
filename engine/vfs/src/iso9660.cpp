#include "ssx/vfs/iso9660.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <format>

namespace ssx::vfs {
namespace {

constexpr int kMaxDepth = 16;
constexpr size_t kMaxEntries = 200000;
constexpr u32 kMaxDirectoryBytes = 16u << 20;

// ISO 9660 stores multi-byte numbers in both byte orders; read the little-endian half.
u32 U32(const u8* p) { return u32(p[0]) | (u32(p[1]) << 8) | (u32(p[2]) << 16) | (u32(p[3]) << 24); }
u16 U16(const u8* p) { return static_cast<u16>(p[0] | (p[1] << 8)); }

std::string TrimmedAscii(const u8* p, size_t n) {
  std::string s(reinterpret_cast<const char*>(p), n);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\0')) s.pop_back();
  return s;
}

std::string Normalise(std::string_view path) {
  std::string out;
  for (char c : path) out.push_back(c == '\\' ? '/' : static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
  while (!out.empty() && out.front() == '/') out.erase(out.begin());
  if (const size_t semi = out.rfind(';'); semi != std::string::npos) out.resize(semi);
  if (!out.empty() && out.back() == '.') out.pop_back();
  return out;
}

void SetError(std::string* error, std::string message) {
  if (error) *error = std::move(message);
}

}  // namespace

bool IsoImage::Open(const std::string& path, std::string* error) {
  auto reader = std::make_unique<platform::FileReader>();
  if (!reader->Open(path)) {
    SetError(error, "The file could not be opened.");
    return false;
  }
  return Open(std::move(reader), error);
}

bool IsoImage::Open(std::unique_ptr<platform::FileReader> reader, std::string* error) {
  reader_ = std::move(reader);
  entries_.clear();
  visitedDirs_.clear();
  totalFileBytes_ = 0;
  systemId_.clear();
  volumeId_.clear();
  if (!Parse(error)) {
    reader_.reset();
    entries_.clear();
    return false;
  }
  return true;
}

bool IsoImage::Parse(std::string* error) {
  if (!reader_ || reader_->Size() < 17ull * kSectorSize) {
    SetError(error, "The file is too small to be a disc image.");
    return false;
  }

  // Volume descriptors start at sector 16; find the primary one (type 1).
  u8 pvd[kSectorSize];
  bool found = false;
  for (u32 sector = 16; sector < 64; ++sector) {
    u8 vd[kSectorSize];
    if (!reader_->ReadAt(u64(sector) * kSectorSize, vd, kSectorSize) || std::memcmp(vd + 1, "CD001", 5) != 0) break;
    if (vd[0] == 1) {
      std::memcpy(pvd, vd, kSectorSize);
      found = true;
      break;
    }
    if (vd[0] == 255) break;
  }
  if (!found) {
    SetError(error, "This is not an ISO 9660 disc image.");
    return false;
  }
  if (U16(pvd + 128) != kSectorSize) {
    SetError(error, "Unsupported disc image (logical block size is not 2048).");
    return false;
  }

  systemId_ = TrimmedAscii(pvd + 8, 32);
  volumeId_ = TrimmedAscii(pvd + 40, 32);
  const u8* root = pvd + 156;
  return Walk(U32(root + 2), U32(root + 10), "", 0, error);
}

bool IsoImage::Walk(u32 lba, u32 size, const std::string& prefix, int depth, std::string* error) {
  if (depth > kMaxDepth) {
    SetError(error, "The disc image's folders are nested too deeply.");
    return false;
  }
  if (std::find(visitedDirs_.begin(), visitedDirs_.end(), lba) != visitedDirs_.end()) return true;  // loop guard
  visitedDirs_.push_back(lba);
  if (size > kMaxDirectoryBytes || u64(lba) * kSectorSize + size > reader_->Size()) {
    SetError(error, "The disc image is damaged (a folder points outside the image).");
    return false;
  }

  std::vector<u8> data(size);
  if (!reader_->ReadAt(u64(lba) * kSectorSize, data.data(), size)) {
    SetError(error, "The disc image could not be read.");
    return false;
  }

  size_t i = 0;
  while (i < data.size()) {
    const u8 len = data[i];
    if (len == 0) {  // records never cross a sector; zero means "skip to the next sector"
      i = (i / kSectorSize + 1) * kSectorSize;
      continue;
    }
    if (len < 34 || i + len > data.size()) {
      SetError(error, "The disc image is damaged (bad directory record).");
      return false;
    }
    const u8* rec = data.data() + i;
    const u32 extent = U32(rec + 2);
    const u32 length = U32(rec + 10);
    const bool isDir = (rec[25] & 2) != 0;
    const u8 nameLen = rec[32];
    if (33u + nameLen > len) {
      SetError(error, "The disc image is damaged (bad file name).");
      return false;
    }
    i += len;

    const std::string_view rawName(reinterpret_cast<const char*>(rec + 33), nameLen);
    if (nameLen == 1 && (rawName[0] == '\0' || rawName[0] == '\1')) continue;  // "." and ".."

    if (entries_.size() >= kMaxEntries) {
      SetError(error, "The disc image has too many files.");
      return false;
    }
    std::string name(rawName);
    if (const size_t semi = name.rfind(';'); semi != std::string::npos) name.resize(semi);
    if (!isDir && !name.empty() && name.back() == '.') name.pop_back();
    if (name.empty() || name.find('/') != std::string::npos || name == "." || name == "..") {
      SetError(error, "The disc image contains an invalid file name.");
      return false;
    }

    IsoEntry entry{prefix.empty() ? name : prefix + "/" + name, extent, length, isDir};
    if (!isDir) {
      if (u64(extent) * kSectorSize + length > reader_->Size()) {
        SetError(error, std::format("The disc image is damaged or truncated ({} points past its end).", entry.path));
        return false;
      }
      totalFileBytes_ += length;
      entries_.push_back(std::move(entry));
    } else {
      const std::string childPrefix = entry.path;
      entries_.push_back(std::move(entry));
      if (!Walk(extent, length, childPrefix, depth + 1, error)) return false;
    }
  }
  return true;
}

const IsoEntry* IsoImage::Find(std::string_view path) const {
  const std::string want = Normalise(path);
  for (const IsoEntry& e : entries_) {
    if (Normalise(e.path) == want) return &e;
  }
  return nullptr;
}

bool IsoImage::ReadFile(const IsoEntry& entry, std::vector<u8>& out) {
  out.resize(entry.size);
  return ReadFileRange(entry, 0, out.data(), out.size());
}

bool IsoImage::ReadFileRange(const IsoEntry& entry, u64 offset, void* dst, size_t size) {
  if (!reader_ || entry.isDirectory || offset + size > entry.size) return false;
  return reader_->ReadAt(u64(entry.lba) * kSectorSize + offset, dst, size);
}

}  // namespace ssx::vfs
