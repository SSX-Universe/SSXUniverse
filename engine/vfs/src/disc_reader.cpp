#include "ssx/vfs/disc_reader.h"

#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <format>
#include <string_view>

namespace ssx::vfs {
namespace {

// A raw CD sector (ECMA-130, "Yellow Book"): 12 bytes to find its start by, 3 of its address, its mode, then the data. Mode 2
// (CD-ROM XA, as PS2 CDs are) has 8 bytes more about it first.
constexpr std::array<u8, 12> kSync = {0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0};
constexpr size_t kModeAt = 15;
constexpr u32 kRawSizes[] = {2352, 2448};  // the second with the subchannels behind each sector
constexpr u64 kVolumeSector = 16;          // ISO 9660's first volume descriptor
constexpr u64 kLargestCue = 64u << 10;
constexpr u64 kSectorsAtOnce = 512;

void SetError(std::string* error, std::string message) {
  if (error) *error = std::move(message);
}

std::string Lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

bool HasData(const u8* sector) { return std::memcmp(sector, kSync.data(), kSync.size()) == 0 && (sector[kModeAt] == 1 || sector[kModeAt] == 2); }

// The name behind the sheet's first FILE, without any folder.
std::string FirstFile(std::string_view sheet) {
  while (!sheet.empty()) {
    const size_t end = std::min(sheet.find_first_of("\r\n"), sheet.size());
    std::string_view line = sheet.substr(0, end);
    sheet.remove_prefix(std::min(end + 1, sheet.size()));
    if (line.starts_with("\xEF\xBB\xBF")) line.remove_prefix(3);
    line.remove_prefix(std::min(line.find_first_not_of(" \t"), line.size()));
    if (line.size() < 6 || Lower(line.substr(0, 4)) != "file" || (line[4] != ' ' && line[4] != '\t')) continue;
    line.remove_prefix(std::min(line.find_first_not_of(" \t", 4), line.size()));
    if (line.starts_with('"')) {
      line.remove_prefix(1);
      line = line.substr(0, line.find('"'));
    } else {  // followed by its kind
      line = line.substr(0, line.find_last_of(" \t"));
    }
    if (const size_t slash = line.find_last_of("\\/"); slash != std::string_view::npos) line.remove_prefix(slash + 1);
    return std::string(line);
  }
  return {};
}

// The image that a sheet is of: the one it names, or if they were renamed, the .bin called the same as the sheet.
std::string ImageOfCue(const std::string& path, std::string* error) {
  std::vector<u8> bytes;
  if (!platform::ReadFile(path, bytes)) {
    SetError(error, "The file could not be opened.");
    return {};
  }
  const std::string named = FirstFile({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
  const std::string sheet = platform::FileName(path), folder = path.substr(0, path.size() - std::min(sheet.size(), path.size()));
  const std::string wanted = Lower(named), same = Lower(sheet.substr(0, sheet.size() - 4)) + ".bin";
  std::string found;
  for (const platform::DirectoryEntry& e : platform::ListDirectory(folder.empty() ? "." : folder)) {
    if (e.isDirectory) continue;
    const std::string name = Lower(e.name);
    if (name == wanted) return folder + e.name;
    if (name == same) found = folder + e.name;
  }
  if (found.empty()) SetError(error, "The .cue file's .bin file isn't in the same folder. Put it there, or choose the .bin file itself.");
  return found;
}

}  // namespace

bool DiscReader::Open(const std::string& path, std::string* error) {
  std::string image = path;
  if (path.size() > 4 && Lower(std::string_view(path).substr(path.size() - 4)) == ".cue") {
    platform::FileReader sheet;
    if (sheet.Open(path) && sheet.Size() <= kLargestCue) {
      sheet.Close();
      image = ImageOfCue(path, error);
      if (image.empty()) return false;
    }
  }
  auto reader = std::make_unique<platform::FileReader>();
  if (!reader->Open(image)) {
    SetError(error, "The file could not be opened.");
    return false;
  }
  return Open(std::move(reader), error);
}

bool DiscReader::Open(std::unique_ptr<platform::FileReader> reader, std::string* error) {
  reader_ = std::move(reader);
  size_ = 0, rawSize_ = 0;
  if (!reader_) {
    SetError(error, "The file could not be opened.");
    return false;
  }
  const u64 bytes = reader_->Size();
  for (const u32 size : kRawSizes) {
    if (bytes < (kVolumeSector + 1) * size) continue;
    rawSize_ = size;
    // The first alone would do for either size, so another as well.
    if (IsDataSector(0) && IsDataSector(1) && IsDataSector(kVolumeSector)) break;
    rawSize_ = 0;
  }
  if (!IsRaw()) {
    size_ = bytes;
    return true;
  }
  u64 sectors = bytes / rawSize_;
  size_ = sectors * kSectorSize;
  if (!IsDataSector(sectors - 1)) {
    // Music follows the data on some discs. The disc says itself how long its data is.
    u8 volume[kSectorSize];
    if (ReadAt(kVolumeSector * kSectorSize, volume, sizeof(volume)) && std::memcmp(volume + 1, "CD001", 5) == 0) {
      const u64 said = u64{volume[80]} | u64{volume[81]} << 8 | u64{volume[82]} << 16 | u64{volume[83]} << 24;
      if (said > kVolumeSector) sectors = std::min(sectors, said);
    }
    size_ = sectors * kSectorSize;
  }
  return true;
}

bool DiscReader::IsDataSector(u64 sector) {
  u8 head[kModeAt + 1];
  return reader_->ReadAt(sector * rawSize_, head, sizeof(head)) && HasData(head);
}

bool DiscReader::ReadAt(u64 offset, void* dst, size_t size) {
  if (!reader_) return false;
  if (!IsRaw()) return reader_->ReadAt(offset, dst, size);
  if (offset > size_ || size > size_ - offset) return false;
  u8* to = static_cast<u8*>(dst);
  while (size > 0) {
    const u64 first = offset / kSectorSize;
    const u64 count = std::min((offset + size - 1) / kSectorSize - first + 1, kSectorsAtOnce);
    raw_.resize(static_cast<size_t>(count) * rawSize_);
    if (!reader_->ReadAt(first * rawSize_, raw_.data(), raw_.size())) return false;
    for (u64 i = 0; i < count; ++i) {
      const u8* sector = raw_.data() + static_cast<size_t>(i) * rawSize_;
      if (!HasData(sector)) return false;
      const size_t skip = static_cast<size_t>(offset % kSectorSize), n = std::min<size_t>(kSectorSize - skip, size);
      std::memcpy(to, sector + (sector[kModeAt] == 1 ? 16 : 24) + skip, n);
      to += n, offset += n, size -= n;
    }
  }
  return true;
}

}  // namespace ssx::vfs
