#pragma once

#include "ssx/core/types.h"
#include "ssx/platform/file.h"

#include <string>
#include <vector>

namespace ssx::vfs {

// Reads a zip file, which may be from a stranger: every size and place in it is checked, and names that could lead out of the
// folder they are unpacked into are refused with the whole file. Stored and deflated entries, up to 4 GB.
class ZipReader {
public:
  struct Entry {
    std::string name;  // with '/', never leading out: "files/DATA/a.ssh"
    u64 size = 0;      // unpacked, as the zip says
    u32 crc = 0;
    u64 packed = 0;
    u64 header = 0;  // where its own header is
    bool deflated = false;
    u64 place = 0;  // of its bytes, if the list alone says it; Place() finds it for any
  };

  // False with what is wrong with it, in words for the player.
  bool Open(const std::string& path, std::string& error);
  const std::vector<Entry>& Entries() const { return entries_; }  // the files; folders are left out
  // Unpacks an entry. False if it is bigger than `most` bytes, damaged, or not as big as the zip says.
  bool Read(const Entry& entry, u64 most, std::vector<u8>& out);
  // Where an entry's bytes are in the zip, if they are there as they are: then they can be read in place. Not checked against its CRC.
  bool Place(const Entry& entry, u64& at);

private:
  platform::FileReader file_;
  std::vector<Entry> entries_;
  u64 directory_ = 0;  // where the list of entries begins, which is after all of them
};

}  // namespace ssx::vfs
