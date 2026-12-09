#pragma once

#include "ssx/install/importer.h"
#include "ssx/vfs/iso9660.h"

#include <string>
#include <string_view>
#include <vector>

namespace ssx::install {

// What a disc says about itself. Read from its filesystem, never from game data beyond
// the console's own boot configuration.
struct DiscIdentity {
  std::string systemId;    // "PLAYSTATION" for PS1/PS2
  std::string volumeId;
  std::string bootSerial;  // empty if the disc has no recognisable boot file
  u64 imageSize = 0;
};

enum class IdentifyStatus { Supported, UnknownDisc, NotADiscImage };

struct IdentifyResult {
  IdentifyStatus status = IdentifyStatus::NotADiscImage;
  DiscIdentity disc;
  const GameImporter* importer = nullptr;  // set when Supported
  const KnownVersion* version = nullptr;   // set when Supported
  std::string message;                     // player-facing explanation when not Supported
};

// "BOOT2 = cdrom0:\SLUS_207.72;1" -> "SLUS_207.72". Empty if there is no BOOT2/BOOT line.
std::string ParseSystemCnfBootSerial(std::string_view systemCnf);

DiscIdentity ReadDiscIdentity(vfs::IsoImage& image);

// Matches an identity against the importers' known versions.
IdentifyResult Match(const DiscIdentity& disc, const std::vector<const GameImporter*>& importers);

IdentifyResult Identify(vfs::IsoImage& image, const std::vector<const GameImporter*>& importers);
// Opens `path` as a disc image and identifies it.
IdentifyResult IdentifyFile(const std::string& path, const std::vector<const GameImporter*>& importers);

}  // namespace ssx::install
