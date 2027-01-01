#include "ssx/install/library.h"

#include "ssx/core/log.h"
#include "ssx/install/prepare.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <charconv>
#include <format>

namespace ssx::install {
namespace {

std::string_view Trim(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) s.remove_prefix(1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
  return s;
}

template <class T>
bool ParseNumber(std::string_view v, T& out) {
  const auto [p, ec] = std::from_chars(v.data(), v.data() + v.size(), out);
  return ec == std::errc() && p == v.data() + v.size();
}

}  // namespace

InstallPaths InstallPaths::For(const std::string& libraryRoot, std::string_view gameId, std::string_view versionId) {
  InstallPaths p;
  p.root = platform::JoinPath(platform::JoinPath(libraryRoot, gameId), versionId);
  p.image = platform::JoinPath(p.root, "image/disc.iso");
  p.imagePart = p.image + ".part";
  p.unpacked = platform::JoinPath(p.root, "image/unpacked.txt");
  p.files = platform::JoinPath(p.root, "files");
  p.filesPart = platform::JoinPath(p.root, "files.part");
  p.art = platform::JoinPath(p.root, "art");
  p.artPart = platform::JoinPath(p.root, "art.part");
  p.manifest = platform::JoinPath(p.root, "install.cfg");
  return p;
}

std::string SerializeManifest(const Manifest& m) {
  std::string out = "# SSX Universe install record. Written last: if it exists, the install finished.\n";
  out += "format = 1\n";
  out += std::format("game = {}\n", m.gameId);
  out += std::format("version = {}\n", m.versionId);
  out += std::format("boot_serial = {}\n", m.bootSerial);
  out += std::format("source = {}\n", m.sourceName);
  out += std::format("image_sha1 = {}\n", m.imageSha1);
  out += std::format("image_size = {}\n", m.imageSize);
  out += std::format("importer_version = {}\n", m.importerVersion);
  out += std::format("known_good_dump = {}\n", m.knownGoodDump);
  return out;
}

std::optional<Manifest> ParseManifest(std::string_view text) {
  Manifest m;
  if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);  // UTF-8 byte-order mark from hand edits
  size_t pos = 0;
  while (pos < text.size()) {
    const size_t end = std::min(text.find('\n', pos), text.size());
    const std::string_view line = Trim(text.substr(pos, end - pos));
    pos = end + 1;
    if (line.empty() || line.front() == '#') continue;
    const size_t eq = line.find('=');
    if (eq == std::string_view::npos) continue;
    const std::string_view key = Trim(line.substr(0, eq));
    const std::string_view value = Trim(line.substr(eq + 1));
    if (key == "game") m.gameId = value;
    else if (key == "version") m.versionId = value;
    else if (key == "boot_serial") m.bootSerial = value;
    else if (key == "source") m.sourceName = value;
    else if (key == "image_sha1") m.imageSha1 = value;
    else if (key == "image_size") ParseNumber(value, m.imageSize);
    else if (key == "importer_version") ParseNumber(value, m.importerVersion);
    else if (key == "known_good_dump") m.knownGoodDump = value == "true";
  }
  if (m.gameId.empty() || m.versionId.empty()) return std::nullopt;
  return m;
}

void Library::Scan(const std::vector<const GameImporter*>& importers) {
  installed_.clear();
  for (const GameImporter* importer : importers) {
    for (const KnownVersion& v : importer->Versions()) {
      const InstallPaths paths = InstallPaths::For(root_, importer->GameId(), v.versionId);
      std::vector<u8> bytes;
      // RecompLauncher can have put the player's disc there under that name, for --prepare to replace (docs/recomplauncher.md).
      const auto stamp = platform::StampOf(paths.manifest);
      if (!stamp || stamp->size > 64 * 1024 || !platform::ReadFile(paths.manifest, bytes)) continue;
      auto m = ParseManifest(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
      if (!m || m->gameId != importer->GameId() || m->versionId != v.versionId) {
        log::Warn("Ignoring unreadable install record {}", paths.manifest);
        continue;
      }
      installed_.push_back(std::move(*m));
    }
  }
}

std::vector<Manifest> Library::FindAll(std::string_view gameId) const {
  std::vector<Manifest> out;
  for (const Manifest& m : installed_) {
    if (m.gameId == gameId) out.push_back(m);
  }
  return out;
}

bool RemoveInstall(const std::string& libraryRoot, const Manifest& manifest, std::string& error) {
  const InstallPaths paths = InstallPaths::For(libraryRoot, manifest.gameId, manifest.versionId);
  platform::RemovePath(platform::JoinPath(libraryRoot, kPreparedFile));
  if (!platform::RemovePath(paths.manifest)) {
    error = "The install record could not be deleted. Is the game folder open in another program?";
    return false;
  }
  if (!platform::RemovePath(paths.root)) {
    error = std::format("Some files could not be deleted; remove {} by hand.", paths.root);
    return false;
  }
  // The game's folder too, once no version is left in it (fails harmlessly if one is).
  platform::RemoveEmptyDirectory(platform::JoinPath(libraryRoot, manifest.gameId));
  log::Info("Uninstalled {} {} from {}", manifest.gameId, manifest.versionId, paths.root);
  return true;
}

std::string SetAside(const InstallPaths& paths, const std::string& path) {
  for (int n = 0; n < 1000; ++n) {
    std::string aside = platform::JoinPath(paths.root, std::format("old.{}", n));
    if (platform::PathExists(aside)) continue;
    return platform::RenamePath(path, aside) ? aside : std::string();
  }
  return {};
}

void RemoveLeftovers(const std::string& libraryRoot, const std::vector<const GameImporter*>& importers, const std::atomic<bool>& stop) {
  for (const GameImporter* importer : importers) {
    for (const KnownVersion& v : importer->Versions()) {
      const std::string root = InstallPaths::For(libraryRoot, importer->GameId(), v.versionId).root;
      for (const platform::DirectoryEntry& e : platform::ListDirectory(root)) {
        // The latter two are from before this was done, when the launcher was closed at the wrong moment.
        if (!e.name.starts_with("old.") && e.name != "files.old" && e.name != "art.old") continue;
        if (stop) return;
        if (platform::RemovePath(platform::JoinPath(root, e.name), stop)) log::Info("{}: deleted what was left of the files before ({})", importer->GameName(), e.name);
      }
    }
  }
}

const Manifest* Library::Find(std::string_view gameId) const {
  for (const Manifest& m : installed_) {
    if (m.gameId == gameId) return &m;
  }
  return nullptr;
}

}  // namespace ssx::install
