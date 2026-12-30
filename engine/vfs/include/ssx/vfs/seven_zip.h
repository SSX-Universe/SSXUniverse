#pragma once

#include "ssx/core/types.h"
#include "ssx/platform/file.h"

#include <functional>
#include <span>
#include <string>
#include <vector>

namespace ssx::vfs {

// Reads a .7z file, which may be from a stranger: every size and place in it is checked, and names that could lead out of the
// folder they are unpacked into are refused with the whole file. Only what 7-Zip makes of itself: LZMA2, LZMA or stored, with
// neither a password nor a filter for programs. Written from the format's public description; no code of 7-Zip's.
class SevenZipReader {
public:
  struct Entry {
    std::string name;  // UTF-8, with '/'
    u64 size = 0;
    u32 crc = 0;
    bool hasCrc = false;
  };

  static bool IsOne(const std::string& path);
  // False with what is wrong with it, in words for the player.
  bool Open(const std::string& path, std::string& error);
  const std::vector<Entry>& Entries() const { return entries_; }  // the files, empty ones too
  // Unpacks all of them, one after another, as they lie packed together. `with` gets each whole, in the order of Entries, and may
  // stop it with false; one that `wants` refuses is passed over. False if it was stopped, or with what is wrong.
  bool ReadAll(const std::function<bool(const Entry&)>& wants, const std::function<bool(const Entry&, std::span<const u8>)>& with, std::string& error);

private:
  struct Folder {  // files that are packed as one
    u32 method = 0;
    std::vector<u8> properties;
    u64 at = 0, packed = 0, size = 0;
    std::vector<u64> sizes;
    std::vector<u32> crcs;
    std::vector<bool> known;
  };
  class Header;
  bool Unpack(const Folder& folder, const std::function<bool(std::span<const u8>)>& out);

  platform::FileReader file_;
  std::vector<Entry> entries_;
  std::vector<Folder> folders_;
};

}  // namespace ssx::vfs
