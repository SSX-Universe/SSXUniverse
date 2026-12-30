#pragma once

// A part of a file, such as a picture that lies in a zip as it is, under one name that goes wherever a path does:
// "C:/Mods/a.zip*4096+1398128", its place and its size. No file on Windows can have a '*' in its name.
#include "ssx/platform/file.h"

#include <charconv>
#include <format>
#include <string>

namespace ssx::platform {

inline std::string NameOfPart(const std::string& path, u64 offset, u64 size) { return std::format("{}*{}+{}", path, offset, size); }

// Reads a file, or a part of one by such a name as if it were a file. Going on to another part of the same file is quick.
class PartReader {
public:
  bool Open(const std::string& name) {
    from_ = 0;
    if (const size_t star = Split(name, from_, size_); star != std::string::npos) return OpenFile(name.substr(0, star)) && from_ <= file_.Size() && size_ <= file_.Size() - from_;
    if (!OpenFile(name)) return false;
    size_ = file_.Size();
    return true;
  }
  void Close() { file_.Close(), path_.clear(); }  // until then nobody can replace the file
  u64 Size() const { return size_; }
  // Of what has such a name, without opening the file if that says it: hundreds may be asked for at once.
  static u64 SizeOf(const std::string& name) {
    u64 from = 0, size = 0;
    if (Split(name, from, size) != std::string::npos) return size;
    PartReader file;
    return file.Open(name) ? file.Size() : 0;
  }
  bool ReadAt(u64 offset, void* to, size_t size) { return offset <= size_ && size <= size_ - offset && file_.ReadAt(from_ + offset, to, size); }

private:
  // Where the file's own name ends; npos if it is no part's.
  static size_t Split(const std::string& name, u64& from, u64& size) {
    const size_t star = name.rfind('*');
    if (star == std::string::npos) return star;
    const char* const end = name.data() + name.size();
    const auto [plus, bad] = std::from_chars(name.data() + star + 1, end, from);
    if (bad == std::errc() && plus != end && *plus == '+') {
      if (const auto [stop, worse] = std::from_chars(plus + 1, end, size); worse == std::errc() && stop == end) return star;
    }
    from = 0;
    return std::string::npos;
  }
  bool OpenFile(const std::string& path) {
    if (!path_.empty() && path == path_) return true;
    path_ = file_.Open(path) ? path : "";
    return !path_.empty();
  }
  FileReader file_;
  std::string path_;  // of what is open
  u64 from_ = 0, size_ = 0;
};

}  // namespace ssx::platform
