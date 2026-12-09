#pragma once

#include "ssx/core/types.h"
#include "ssx/platform/file.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::vfs {

// One file or folder inside an ISO 9660 image. Paths use '/' with no leading slash and
// no ";1" version suffix, e.g. "DATA/MODELS/BOARDS.BIG".
struct IsoEntry {
  std::string path;
  u32 lba = 0;   // first 2048-byte sector
  u32 size = 0;  // bytes
  bool isDirectory = false;
};

// Read-only ISO 9660 reader (the filesystem on PS2 and PSP discs). Validates everything it
// reads, so a damaged or hostile image fails cleanly instead of crashing or looping.
class IsoImage {
public:
  static constexpr u32 kSectorSize = 2048;

  // Opens an image file and reads its directory tree.
  bool Open(const std::string& path, std::string* error = nullptr);
  // Same, from an already open reader (for example an optical drive's raw device).
  bool Open(std::unique_ptr<platform::FileReader> reader, std::string* error = nullptr);

  const std::string& SystemId() const { return systemId_; }  // "PLAYSTATION" on PS2 discs
  const std::string& VolumeId() const { return volumeId_; }
  u64 ImageSize() const { return reader_ ? reader_->Size() : 0; }
  // Sum of all file sizes, a good estimate of the space an extraction needs.
  u64 TotalFileBytes() const { return totalFileBytes_; }

  // Every folder and file, parents before children.
  const std::vector<IsoEntry>& Entries() const { return entries_; }
  // Case-insensitive lookup. A ";1" suffix and a leading '/' are ignored.
  const IsoEntry* Find(std::string_view path) const;

  bool ReadFile(const IsoEntry& entry, std::vector<u8>& out);
  bool ReadFileRange(const IsoEntry& entry, u64 offset, void* dst, size_t size);

private:
  bool Parse(std::string* error);
  bool Walk(u32 lba, u32 size, const std::string& prefix, int depth, std::string* error);

  std::unique_ptr<platform::FileReader> reader_;
  std::string systemId_;
  std::string volumeId_;
  std::vector<IsoEntry> entries_;
  std::vector<u32> visitedDirs_;
  u64 totalFileBytes_ = 0;
};

}  // namespace ssx::vfs
