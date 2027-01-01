#pragma once

// The files on an image of an Xbox disc (XDVDFS, "MICROSOFT*XBOX*MEDIA"). Each folder is a tree of entries in the order of their names,
// each with where the ones before and after it are. Only discs that can be read as they are: nothing here gets round any protection.
#include "ssx/core/types.h"
#include "ssx/platform/file.h"

#include <string>
#include <string_view>
#include <vector>

namespace ssx::install {

class XboxImage {
public:
  struct File {
    std::string path;  // as the disc has it, with '/'
    u64 offset = 0;    // in the image
    u32 size = 0;
  };

  // False if it isn't one. What is damaged in its folders is left out.
  bool Open(const std::string& path);
  bool Open(platform::FileReader& image);  // which has to stay open

  const std::vector<File>& Files() const { return files_; }
  const File* Find(std::string_view path) const;  // whatever its letters' size
  bool Read(const File& file, std::vector<u8>& out);

private:
  void AddFolder(u64 start, u32 sector, u32 size, const std::string& within, int depth);

  platform::FileReader own_;
  platform::FileReader* image_ = nullptr;
  std::vector<File> files_;
};

}  // namespace ssx::install
