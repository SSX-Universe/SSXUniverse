#pragma once

#include "ssx/core/types.h"
#include "ssx/install/importer.h"

#include <optional>
#include <atomic>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::install {

// Where one installed version lives:
//   <library>/<gameId>/<versionId>/image/disc.iso   kept working copy of the disc
//   <library>/<gameId>/<versionId>/image/unpacked.txt   the files unpacked from it (kept_files.h)
//   <library>/<gameId>/<versionId>/files/           unpacked game files
//   <library>/<gameId>/<versionId>/art/             launcher art made by the importer (logos)
//   <library>/<gameId>/<versionId>/install.cfg      manifest, written last
//   <library>/<gameId>/<versionId>/old.<n>          what was replaced, until RemoveLeftovers
struct InstallPaths {
  std::string root;
  std::string image;
  std::string imagePart;  // copy in progress
  std::string unpacked;
  std::string files;
  std::string filesPart;  // unpack in progress
  std::string art;
  std::string artPart;
  std::string manifest;

  static InstallPaths For(const std::string& libraryRoot, std::string_view gameId, std::string_view versionId);
};

// Record of a finished install. Its presence means the install is complete.
struct Manifest {
  std::string gameId;
  std::string versionId;
  std::string bootSerial;
  std::string sourceName;  // the ISO's file name or "disc", for the player's reference
  std::string imageSha1;
  u64 imageSize = 0;
  int importerVersion = 0;
  bool knownGoodDump = false;  // the image matched a recorded reference hash
  bool operator==(const Manifest&) const = default;
};

std::string SerializeManifest(const Manifest& m);
std::optional<Manifest> ParseManifest(std::string_view text);

// Deletes one installed version: the install record first, so a removal that stops part way
// (a file in use, say) never leaves something that looks installed, then the whole version
// folder, kept disc image included. The player's original disc or ISO is never touched.
// Touches only the disk, so it can run off the UI thread; rescan the Library afterwards.
// Returns false with `error` set if anything could not be deleted.
bool RemoveInstall(const std::string& libraryRoot, const Manifest& manifest, std::string& error);

// Moves a file or folder of an install out of the way, to old.<n> in the install's folder, which takes no time where deleting it
// could take minutes. Returns where it is now, or nothing if it couldn't be moved (something in it is in use).
std::string SetAside(const InstallPaths& paths, const std::string& path);
// Deletes what was set aside, in all versions of these games. For a thread of its own while no job runs; `stop` ends it early,
// and what is left goes the next time.
void RemoveLeftovers(const std::string& libraryRoot, const std::vector<const GameImporter*>& importers, const std::atomic<bool>& stop);

// The installed games on this machine.
class Library {
public:
  explicit Library(std::string root) : root_(std::move(root)) {}

  const std::string& Root() const { return root_; }
  // Reads every manifest under the root for the given importers' games and versions.
  void Scan(const std::vector<const GameImporter*>& importers);
  const std::vector<Manifest>& Installed() const { return installed_; }
  const Manifest* Find(std::string_view gameId) const;
  // Every installed version of a game (normally one).
  std::vector<Manifest> FindAll(std::string_view gameId) const;

private:
  std::string root_;
  std::vector<Manifest> installed_;
};

}  // namespace ssx::install
