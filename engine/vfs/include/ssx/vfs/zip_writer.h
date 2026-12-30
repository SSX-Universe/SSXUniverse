#pragma once

#include "ssx/core/types.h"
#include "ssx/platform/file.h"

#include <span>
#include <string>

namespace ssx::vfs {

// Writes a zip file, up to 4 GB. Entries are deflated where that makes them smaller.
class ZipWriter {
public:
  bool Open(const std::string& path) { return file_.Open(path); }
  // Names are UTF-8, with '/'. `asIs`: not deflated, so that it can be read in place (ZipReader::Place).
  bool Add(const std::string& name, std::span<const u8> bytes, bool asIs = false);
  bool Close();                                                  // writes the list of entries: without it the file is no zip

private:
  platform::FileWriter file_;
  std::string directory_;
  u64 size_ = 0;
  u32 count_ = 0;
};

}  // namespace ssx::vfs
