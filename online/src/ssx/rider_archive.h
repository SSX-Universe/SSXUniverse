#pragma once

#include "ssx/core/log.h"
#include "ssx/games/common/ea_archive.h"
#include "ssx/platform/filesystem.h"

#include <string>
#include <vector>

namespace ssx::online::ssx1 {

// One of the archives the riders are in (DATA/CHAR).
class Archive {
public:
  bool Open(const std::string& filesDir, const char* name) {
    std::string error;
    if (archive_.Open(platform::JoinPath(filesDir, std::string("DATA/CHAR/") + name), &error)) return true;
    log::Warn("SSX (2000): DATA/CHAR/{} can't be read: {}", name, error);
    return false;
  }
  // `folder`: models, textures or animations.
  bool Read(const char* folder, const std::string& file, std::vector<u8>& out) {
    const games::common::EaArchive::File* found = archive_.Find(std::string("data/char/") + folder + "/" + file);
    return found && archive_.Read(*found, out);
  }

private:
  games::common::EaArchive archive_;
};

}  // namespace ssx::online::ssx1
