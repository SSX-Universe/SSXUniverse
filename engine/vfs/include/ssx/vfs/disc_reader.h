#pragma once

#include "ssx/core/types.h"
#include "ssx/platform/file.h"

#include <memory>
#include <string>
#include <vector>

namespace ssx::vfs {

// Reads a disc image as its 2048-byte sectors, one after the other, as they are in an .iso. Images of CDs often hold the
// sectors as they lie on the disc instead (a .bin, 2352 bytes each, with a .cue that names it): those are told by what is in
// them, never by their name, and only the data of each sector is handed out.
class DiscReader {
public:
  static constexpr u32 kSectorSize = 2048;

  // Opens an image, or a .cue sheet by the first image it names, which has to be in the same folder.
  bool Open(const std::string& path, std::string* error = nullptr);
  // Same, from an already open reader (for example an optical drive's raw device).
  bool Open(std::unique_ptr<platform::FileReader> reader, std::string* error = nullptr);

  bool IsRaw() const { return rawSize_ != 0; }
  u64 Size() const { return size_; }  // of the data
  // Reads exactly `size` bytes of data at `offset`. False on a short read or error, or where there is no data sector.
  bool ReadAt(u64 offset, void* dst, size_t size);

private:
  bool IsDataSector(u64 sector);

  std::unique_ptr<platform::FileReader> reader_;
  u64 size_ = 0;
  u32 rawSize_ = 0;  // bytes from one raw sector to the next; 0 when there is only data
  std::vector<u8> raw_;
};

}  // namespace ssx::vfs
