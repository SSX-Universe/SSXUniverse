#pragma once

#include "ssx/core/log.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <span>
#include <string>
#include <vector>

namespace ssx::online::tricky {

// One of the archives the riders are in (DATA/CHAR), of the older kind.
class Archive {
public:
  bool Open(const std::string& filesDir, const char* name) {
    if (platform::ReadFile(platform::JoinPath(filesDir, std::string("DATA/CHAR/") + name), bytes_) && games::common::ReadC0fbArchive(bytes_, members_)) return true;
    log::Warn("SSX Tricky: DATA/CHAR/{} can't be read", name);
    return false;
  }
  bool Read(const std::string& file, std::vector<u8>& out) const {
    const games::common::BigMember* m = games::common::FindBigMember(members_, "data/char/" + file);
    if (!m) return false;
    const std::span<const u8> stored = games::common::BigMemberData(bytes_, *m);
    if (games::common::IsRefPack(stored)) return games::common::RefPackDecompress(stored, out);
    out.assign(stored.begin(), stored.end());
    return true;
  }

private:
  std::vector<u8> bytes_;
  std::vector<games::common::BigMember> members_;
};

}  // namespace ssx::online::tricky
