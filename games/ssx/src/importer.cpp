#include "ssx/games/ssx/importer.h"

#include "launcher_style.h"
#include "lobby_pictures.h"

#include <utility>
#include <vector>

namespace ssx::games::ssx {
namespace {

class SsxImporter final : public install::GameImporter {
public:
  SsxImporter() {
    // Values read from a real NTSC-U disc image: SYSTEM.CNF has "BOOT2=cdrom0:\SLUS_200.95;1", "VER=1.00",
    // "VMODE=NTSC"; the volume label is SSX.
    install::KnownVersion ntscU;
    ntscU.versionId = "ps2-ntsc-u";
    ntscU.label = "PlayStation 2 \xC2\xB7 NTSC-U";
    ntscU.bootSerial = "SLUS_200.95";
    ntscU.volumeId = "SSX";
    versions_.push_back(std::move(ntscU));
  }

  const char* GameId() const override { return "ssx"; }
  const char* GameName() const override { return "SSX (2000)"; }
  const std::vector<install::KnownVersion>& Versions() const override { return versions_; }

  // History (bump on any change to Unpack's output; installs rebuild automatically):
  //   1: every file on the disc as it is, the logo and a first launcher style.
  //   2: that style as XML.
  //   3: a new launcher style, after the menus, with their letters, sounds and music; the logo as bright as it should be.
  //   4: the menus' own sound for a pressed button in that style.
  //   5: pictures of the riders and courses for SSX Online's lobby, from the loading screens.
  int ImporterVersion() const override { return 5; }

  bool Unpack(install::ImportContext& ctx) const override {
    if (!install::ExtractFiles(ctx, [](const vfs::IsoEntry&) { return true; })) return false;
    if (!ctx.artDir.empty()) {
      MakeLauncherArt(ctx);
      MakeLobbyPictures(ctx);
    }
    return true;
  }

private:
  std::vector<install::KnownVersion> versions_;
};

}  // namespace

const install::GameImporter& Importer() {
  static const SsxImporter importer;
  return importer;
}

}  // namespace ssx::games::ssx
