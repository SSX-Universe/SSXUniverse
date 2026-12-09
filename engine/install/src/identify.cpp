#include "ssx/install/identify.h"

#include <algorithm>
#include <cctype>
#include <format>

namespace ssx::install {
namespace {

std::string_view Trim(std::string_view s) {
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
  return s;
}

std::string Upper(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return out;
}

}  // namespace

std::string ParseSystemCnfBootSerial(std::string_view text) {
  // PS2 discs use BOOT2 = cdrom0:\NAME;1 ; PS1 discs use BOOT = cdrom:\NAME;1.
  size_t pos = 0;
  while (pos < text.size()) {
    const size_t end = std::min(text.find('\n', pos), text.size());
    const std::string_view line = Trim(text.substr(pos, end - pos));
    pos = end + 1;
    const size_t eq = line.find('=');
    if (eq == std::string_view::npos) continue;
    const std::string key = Upper(Trim(line.substr(0, eq)));
    if (key != "BOOT2" && key != "BOOT") continue;
    std::string_view value = Trim(line.substr(eq + 1));
    if (const size_t slash = value.find_last_of("\\/:"); slash != std::string_view::npos) value.remove_prefix(slash + 1);
    if (const size_t semi = value.find(';'); semi != std::string_view::npos) value = value.substr(0, semi);
    value = Trim(value);
    if (!value.empty()) return Upper(value);
  }
  return {};
}

DiscIdentity ReadDiscIdentity(vfs::IsoImage& image) {
  DiscIdentity id;
  id.systemId = image.SystemId();
  id.volumeId = image.VolumeId();
  id.imageSize = image.ImageSize();
  if (const vfs::IsoEntry* cnf = image.Find("SYSTEM.CNF"); cnf && !cnf->isDirectory && cnf->size <= 4096) {
    std::vector<u8> bytes;
    if (image.ReadFile(*cnf, bytes)) {
      id.bootSerial = ParseSystemCnfBootSerial(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    }
  }
  return id;
}

IdentifyResult Identify(vfs::IsoImage& image, const std::vector<const GameImporter*>& importers) {
  return Match(ReadDiscIdentity(image), importers);
}

IdentifyResult Match(const DiscIdentity& disc, const std::vector<const GameImporter*>& importers) {
  IdentifyResult r;
  r.disc = disc;
  for (const GameImporter* importer : importers) {
    for (const KnownVersion& v : importer->Versions()) {
      const bool serialMatches = !r.disc.bootSerial.empty() && Upper(v.bootSerial) == r.disc.bootSerial;
      const bool volumeMatches = v.volumeId.empty() || Upper(v.volumeId) == Upper(r.disc.volumeId);
      if (serialMatches && volumeMatches) {
        r.status = IdentifyStatus::Supported;
        r.importer = importer;
        r.version = &v;
        return r;
      }
    }
  }
  r.status = IdentifyStatus::UnknownDisc;
  if (r.disc.bootSerial.empty()) {
    r.message = "This disc image isn't one of the supported games.";
  } else {
    r.message = std::format("This disc ({}) isn't a supported game or version yet.", r.disc.bootSerial);
  }
  return r;
}

IdentifyResult IdentifyFile(const std::string& path, const std::vector<const GameImporter*>& importers) {
  vfs::IsoImage image;
  std::string error;
  if (!image.Open(path, &error)) {
    IdentifyResult r;
    r.status = IdentifyStatus::NotADiscImage;
    r.message = error.empty() ? "This file isn't a disc image." : error;
    return r;
  }
  return Identify(image, importers);
}

}  // namespace ssx::install
