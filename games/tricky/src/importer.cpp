#include "ssx/games/tricky/importer.h"

#include "ssx/core/image.h"
#include "ssx/core/log.h"
#include "ssx/games/common/art.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <string>
#include <vector>

namespace ssx::games::tricky {
namespace {

using common::ShapeImage;

// Where the art comes from, read from the NTSC-U disc (256x256 sheets):
//   DATA/TEXTURES/LOADING.SSH "loa2": the full SSX Tricky logo in rows 0-153 (its shadow reaching the last), rider
//                             silhouettes in two rows from row 157.
//   DATA/TEXTURES/FE_1.SSH    "fe_2": a small logo in the top-left corner, (0,0)-(100,62), above the menus' icons.
//                             "dvd1": the orange streaks behind the menus.
struct ArtSource {
  const char* file;
  const char* shape;
  Rect region;
  const char* out;  // in the art folder, or under the style's folder when `style`
  bool style;
  bool brighter;  // colours a quarter brighter (the logos look dull as they are, but doubled as the GS reads them too bright)
};
constexpr ArtSource kArt[] = {
    {"DATA/TEXTURES/LOADING.SSH", "loa2", Rect(0, 0, 256, 154), install::kArtLogoFull, false, true},
    {"DATA/TEXTURES/FE_1.SSH", "fe_2", Rect(0, 0, 104, 64), install::kArtLogoBasic, false, true},
    {"DATA/TEXTURES/FE_1.SSH", "dvd1", Rect(0, 0, 256, 256), "streaks.tga", true, false},
    {"DATA/TEXTURES/LOADING.SSH", "loa2", Rect(0, 154, 256, 102), "riders.tga", true, false},
};

// The menus' look, by eye from the running game: hot orange and yellow under black bars, white lettering.
constexpr const char* kStyle = R"(# Made from the installed game. Format: ssx/launcher/style.h
name = SSX Tricky
accent = FFC814
accent_text = 141414
text = FFFFFF
text_dim = FFFFFFC0
ink = FFFFFF
bar = 101010D8
bar_text = FFFFFF
bar_text_dim = FFFFFFB0
page = 1A1008B8
panel = 3A2210
menu_bar = 101010F0
menu_page = 2A1808E0
focus_fill = FFC814
focus_text = 141414
roundness = 0.3
gradient = 0.0 6A1E04
gradient = 0.5 D2560E
gradient = 1.0 F7A01E
picture = streaks.tga FFFFFFB0 0 0 1920 1080
picture = riders.tga FFFFFF50 -760 -330 720 300 right bottom
)";

// Colours a quarter brighter, clamped: the logos look dull as they are, and doubled (as the GS, 128 for full, would
// show them) too bright beside the launcher's own pictures (the owner's choice).
void BrightenColours(Image& image) {
  for (size_t i = 0; i < image.rgba.size(); i += 4) {
    for (size_t c = 0; c < 3; c++) image.rgba[i + c] = static_cast<u8>(std::min(255, image.rgba[i + c] * 5 / 4));
  }
}

bool WriteTga(const std::string& path, const Image& image) {
  const std::vector<u8> tga = EncodeTga(image);
  return platform::WriteFile(path, std::string_view(reinterpret_cast<const char*>(tga.data()), tga.size()));
}

// The logos and the launcher style. Cosmetic: problems are logged, never fatal to the install.
void ExtractArt(install::ImportContext& ctx) {
  const std::string styleDir = platform::JoinPath(ctx.artDir, install::kArtStyleDir);
  bool styleComplete = platform::CreateDirectories(styleDir);
  for (const ArtSource& art : kArt) {
    const vfs::IsoEntry* entry = ctx.image.Find(art.file);
    std::vector<u8> bytes;
    std::vector<ShapeImage> shapes;
    const ShapeImage* shape = nullptr;
    if (entry && entry->size <= (16u << 20) && ctx.image.ReadFile(*entry, bytes) && common::ReadShapeFile(bytes, shapes)) {
      shape = common::FindShape(shapes, art.shape);
    }
    Image picture = shape ? common::CropVisible(shape->image, art.region) : Image();
    if (shape && shape->storedAlpha) common::WidenStoredAlpha(picture);
    if (art.style && std::string_view(art.out) == "streaks.tga") common::MakeOpaque(picture);
    if (art.brighter) BrightenColours(picture);
    const std::string path = platform::JoinPath(art.style ? styleDir : ctx.artDir, art.out);
    if (picture.Empty() || !WriteTga(path, picture)) {
      log::Warn("SSX Tricky: no {} from '{}' in {}", art.out, art.shape, art.file);
      styleComplete = styleComplete && !art.style;
    }
  }
  if (!styleComplete || !platform::WriteFile(platform::JoinPath(styleDir, "style.cfg"), kStyle)) {
    log::Warn("SSX Tricky: could not make the launcher style");
    return;
  }
  log::Info("SSX Tricky: made the logos and the launcher style");
}

class TrickyImporter final : public install::GameImporter {
public:
  TrickyImporter() {
    // Values read from a real NTSC-U disc image: SYSTEM.CNF has "BOOT2=cdrom0:\SLUS_203.26;1", "VER=1.00",
    // "VMODE=NTSC"; the volume label is blank, so it is not checked.
    install::KnownVersion ntscU;
    ntscU.versionId = "ps2-ntsc-u";
    ntscU.label = "PlayStation 2 \xC2\xB7 NTSC-U";
    ntscU.bootSerial = "SLUS_203.26";
    versions_.push_back(std::move(ntscU));
  }

  const char* GameId() const override { return "tricky"; }
  const char* GameName() const override { return "SSX Tricky"; }
  const std::vector<install::KnownVersion>& Versions() const override { return versions_; }

  // History (bump on any change to Unpack's output; installs rebuild automatically):
  //   1: every file on the disc as it is, the logos and a first launcher style.
  //   2-4: used by builds before the first commit, so installs made by them may say so.
  //   5: the logos' colours doubled, the full logo's shadow kept whole, and the riders' picture without its tip.
  //   6: the logos' colours a quarter brighter instead.
  int ImporterVersion() const override { return 6; }

  bool Unpack(install::ImportContext& ctx) const override {
    if (!install::ExtractFiles(ctx, [](const vfs::IsoEntry&) { return true; })) return false;
    if (!ctx.artDir.empty()) ExtractArt(ctx);
    return true;
  }

private:
  std::vector<install::KnownVersion> versions_;
};

}  // namespace

const install::GameImporter& Importer() {
  static const TrickyImporter importer;
  return importer;
}

}  // namespace ssx::games::tricky
