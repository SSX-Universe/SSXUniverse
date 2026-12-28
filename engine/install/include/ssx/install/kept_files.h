#pragma once

#include "ssx/platform/file.h"

#include <map>
#include <string>

namespace ssx::install {

// Lets an install that is unpacked again keep the files that would come out the same. While unpacking, the size and time of
// each file as it came from the disc are noted in a list beside the disc's copy. Next time, a file that still has both is taken
// over from the old install without being read; one that the importer or the player changed since, or that isn't listed, is
// unpacked again.
//
// The files are taken over as hard links, so the old install stays whole until the new one is complete. A file system without
// them simply has everything unpacked. Whatever changes an unpacked file has to replace it (platform::WriteFile), never write
// into it, as the old install has the same file.
class KeptFiles {
public:
  // `source` says what the files come from and how; a list with another one isn't used.
  KeptFiles(std::string listPath, std::string oldFiles, std::string source);

  // Puts the old install's file at `out` if it can stay. `relative` is where it is under the files folder.
  bool Keep(const std::string& relative, const std::string& out);
  // `out` has just been unpacked.
  void Unpacked(const std::string& relative, const std::string& out);

  size_t Kept() const { return kept_; }
  size_t Count() const { return now_.size(); }
  // Once the new files are in place. Without a list the next time unpacks everything, so failing to write it does no harm.
  bool Save() const;

private:
  using List = std::map<std::string, platform::FileStamp>;
  std::string listPath_, oldFiles_, source_;
  List before_, now_;
  size_t kept_ = 0;
};

}  // namespace ssx::install
