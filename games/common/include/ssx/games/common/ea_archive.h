#pragma once

// The files of an EA BIG archive in an install, whether the archive is still one file ("DATA/CHAR/MDLPS2.BIG") or a folder
// of the same name without ".BIG" ("DATA/CHAR/MDLPS2") with the files in it (docs/plans/ssx3-bigless-install.md). Whoever
// reads them asks for the same names either way and gets the same bytes.
#include "ssx/core/types.h"

#include <list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ssx::games::common {

// For one thread at a time.
class EaArchive {
public:
  struct File {
    std::string path;  // as the archive has it, or from the folder with '/'
    u32 size = 0;      // as it is stored: a file packed with RefPack is larger once read
    u64 offset = 0;    // in the archive; 0 in a folder
  };

  EaArchive();
  ~EaArchive();
  EaArchive(EaArchive&&) noexcept;
  EaArchive& operator=(EaArchive&&) noexcept;

  // `path` is the archive's own path, ending in ".BIG", for a folder too. If both are there, the folder is used. False (with
  // `error`) if neither is, or the archive's table is damaged.
  bool Open(const std::string& path, std::string* error = nullptr);
  void Close();
  bool IsOpen() const { return open_; }
  bool IsFolder() const { return !folder_.empty(); }

  // In the archive's order, or the folder's names in theirs. Placeholders ("*.ssh") and files cut off are left out.
  const std::vector<File>& Files() const { return files_; }

  // By its name in the archive, ignoring case and treating '/' and '\' alike; null if there is none. Nothing outside the folder
  // is ever found. The file lives until the archive is closed or opened again.
  const File* Find(std::string_view name) const;

  // The whole file, unpacked if it is packed with RefPack. False if it can't be read or its packed data is damaged.
  bool Read(const File& file, std::vector<u8>& out);

  // Exactly `size` bytes of a file at `offset`, for those too large to read whole. False past its end, and for a file packed with
  // RefPack, whose places differ between an archive and a folder: that can only be read whole.
  bool ReadAt(const File& file, u64 offset, void* dst, size_t size);

  // How many files a folder keeps open for the next read. Past that the one left alone for longest is closed.
  static constexpr size_t kMostOpen = 8;

private:
  struct Stream;
  enum class Packed : u8 { Unknown, No, Yes };

  bool ReadStored(const File& file, u64 offset, void* dst, size_t size);
  bool OpenArchive(const std::string& path, std::string* error);
  bool OpenFolder(const std::string& folder);
  void AddFolder(const std::string& inside, int depth);

  bool open_ = false;
  std::string folder_;
  std::vector<File> files_;
  std::vector<Packed> packed_;                     // of files_
  std::unordered_map<std::string, size_t> names_;  // lower case with '/' -> files_
  std::list<Stream> streams_;                      // the archive, or files of the folder, the last one read first
};

}  // namespace ssx::games::common
