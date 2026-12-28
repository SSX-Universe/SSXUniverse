#pragma once

#include "ssx/core/types.h"
#include "ssx/platform/file.h"
#include "ssx/vfs/zip_reader.h"

#include <functional>
#include <string>
#include <vector>

namespace ssx::vfs {

// Calls `with` for every file in a folder and those in it, by its path from there with '/', in order of their names.
void WalkFolder(const std::string& folder, const std::function<void(const std::string& name, const platform::DirectoryEntry& entry)>& with);

// The files in a zip or in a folder, read the same way.
class FileSet {
public:
  using Entry = ZipReader::Entry;
  bool Open(const std::string& path, std::string& error);  // a folder's always works
  bool IsFolder() const { return !folder_.empty(); }
  const std::vector<Entry>& Entries() const { return folder_.empty() ? zip_.Entries() : files_; }
  const Entry* Find(const std::string& name) const;  // whatever case either is in
  bool Read(const Entry& entry, u64 most, std::vector<u8>& out);

private:
  ZipReader zip_;
  std::string folder_;
  std::vector<Entry> files_;
};

}  // namespace ssx::vfs
