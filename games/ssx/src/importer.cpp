#include "ssx/games/ssx/importer.h"

#include "launcher_style.h"
#include "lobby_pictures.h"
#include "ssx/games/common/texture_pack.h"
#include "ssx/games/common/vector_font.h"

#include <utility>
#include <vector>

namespace ssx::games::ssx {
namespace {

// The fonts that are made into outlines (vector_font.h), and the letters of them that are best traced in a way picked by eye.
// SMLFONT is too small to be traced: a letter of it is six pixels high.
// Tried out with every way of each; do so again after a change to letter_trace.cpp.
constexpr common::FontToTrace kFonts[] = {
    {"DATA/FONTS/HEMI",
     "!:11 $:16 &:16 3:17 5:10 6:11 9:4 ?:17 @:16 A:0 F:4 X:0 f:16 x:0 Z:12 *:9"},
    {"DATA/FONTS/FEHEMI",
     "!:11 $:16 &:16 3:17 5:10 6:11 9:4 ?:17 @:16 A:0 F:4 X:0 f:16 x:0 Z:12 *:9"},
    {"DATA/FONTS/LOCALE",
     "3:10 5:12 8:27 9:0 ?:4 A:12 B:18 M:10 Q:4 W:0 X:0 b:3 e:7 f:15 h:1 i:12 m:8 p:27 q:2 w:8 x:9"},
};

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
  std::vector<install::ExtraDisc> Extras() const override { return {{std::nullopt, "PCSX2 texture pack by Bl4ckH4nd", common::KnownPackMod("ssx"), true, {}, {"About 1,800 of the game's textures at up to four times the size", "Riders, courses and menus look sharper", "Only looks change: the game plays the same", "Made by Bl4ckH4nd; download it from them first"}}}; }

  // History (bump on any change to Unpack's output; installs rebuild automatically):
  //   1: every file on the disc as it is, the logo and a first launcher style.
  //   2: that style as XML.
  //   3: a new launcher style, after the menus, with their letters, sounds and music; the logo as bright as it should be.
  //   4: the menus' own sound for a pressed button in that style.
  //   5: pictures of the riders and courses for SSX Online's lobby, from the loading screens.
  //   6: outlines of the fonts (vector_font.h), which the launcher style's letters are drawn from too.
  //   7: that style without the oval panel behind the logo.
  int ImporterVersion() const override { return 7; }

  bool Unpack(install::ImportContext& ctx) const override {
    if (!install::ExtractFiles(ctx, [](const vfs::IsoEntry&) { return true; })) return false;
    common::WriteVectorFonts(ctx.outputDir, kFonts);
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
