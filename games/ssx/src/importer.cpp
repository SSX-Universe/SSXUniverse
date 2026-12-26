#include "ssx/games/ssx/importer.h"

#include "style_sounds.h"

#include "ssx/core/image.h"
#include "ssx/core/log.h"
#include "ssx/games/common/art.h"
#include "ssx/games/common/ea_font.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <string>
#include <vector>

namespace ssx::games::ssx {
namespace {

using common::PlacedPicture;
using common::ShapeImage;

// The front end's pictures, DATA/FEART/TRACK/BXFE3D.SSH on the NTSC-U disc: 138 shapes of 256x256 or smaller, all called
// "obj", so they are taken by their place in the file (read from a real disc). The logo is in two halves, "SS" in shape
// 0 and "X" in shape 88, side by side, with the copyright line below from row 200; the picture behind the menus is in
// four quarters, 133 to 136.
constexpr const char* kFrontEnd = "DATA/FEART/TRACK/BXFE3D.SSH";
constexpr size_t kLogoLeft = 0, kLogoRight = 88;
constexpr size_t kBackdrop[4] = {134, 133, 136, 135};  // left and right above, left and right below
constexpr size_t kShapeCount = 138;

// The menus' look, by eye from the running game: deep blue and violet behind chrome rings, bright orange for what is
// chosen, light lettering.
constexpr const char* kStyle = R"(<?xml version="1.0" encoding="UTF-8"?>
<!-- Made from the installed game. Format: docs/launcher-styles.md -->
<style name="SSX">
  <color name="accent" value="E8891C"/>
  <color name="accent-text" value="101020"/>
  <color name="text" value="EEF0FA"/>
  <color name="text-dim" value="EEF0FAB0"/>
  <color name="ink" value="C8CCE0"/>
  <color name="bar" value="0C0C26D8"/>
  <color name="bar-text" value="EEF0FA"/>
  <color name="bar-text-dim" value="EEF0FAB0"/>
  <color name="page" value="16163ACC"/>
  <color name="panel" value="262A58"/>
  <color name="menu-bar" value="0C0C26F0"/>
  <color name="menu-page" value="1A1A44E8"/>
  <color name="focus-fill" value="E8891C"/>
  <color name="focus-text" value="101020"/>
  <shape roundness="0.5"/>
  <background>
    <stop at="0" color="0C0C26"/>
    <picture file="backdrop.tga" color="FFFFFF" x="0" y="-180" width="fill" height="1440"/>
    <!-- The chrome edge of the menus' panels, along the side bar. -->
    <fill color="50547A" x="374" y="0" width="2" height="fill" front="yes"/>
    <fill color="E4E8F4" x="376" y="0" width="3" height="fill" front="yes"/>
    <fill color="6A6E90" x="379" y="0" width="2" height="fill" front="yes"/>
  </background>
)";

bool ReadDiscFile(install::ImportContext& ctx, const char* path, std::vector<u8>& bytes) {
  const vfs::IsoEntry* entry = ctx.image.Find(path);
  return entry && entry->size <= (16u << 20) && ctx.image.ReadFile(*entry, bytes);
}

bool WriteTga(const std::string& path, const Image& image) {
  const std::vector<u8> tga = EncodeTga(image);
  return platform::WriteFile(path, std::string_view(reinterpret_cast<const char*>(tga.data()), tga.size()));
}

// A shape's picture with its alpha widened, or an empty one.
Image Picture(const std::vector<ShapeImage>& shapes, size_t index) {
  if (index >= shapes.size()) return {};
  Image image = shapes[index].image;
  if (shapes[index].storedAlpha) common::WidenStoredAlpha(image);
  return image;
}

// The front end's colours stop at 128, which the PS2's texturing takes for full.
void DoubleColours(Image& image) {
  for (size_t i = 0; i < image.rgba.size(); i += 4) {
    for (size_t c = 0; c < 3; c++) image.rgba[i + c] = static_cast<u8>(std::min(255, image.rgba[i + c] * 2));
  }
}

// The menus' lettering, made four times as large so that it stays sharp in the launcher; returns the style's lines for it.
std::string ExtractFont(install::ImportContext& ctx, const std::string& dir) {
  std::vector<u8> bytes;
  Image sheet;
  std::vector<common::EaGlyph> glyphs;
  if (!ReadDiscFile(ctx, "DATA/FONTS/FEHEMI.SFN", bytes) || !common::ReadEaFont(bytes, sheet, glyphs)) {
    log::Warn("SSX: launcher style: DATA/FONTS/FEHEMI.SFN could not be read; it keeps the launcher's lettering");
    return {};
  }
  common::EnlargeFont(sheet, glyphs, 4);
  if (!WriteTga(platform::JoinPath(dir, "font.tga"), sheet)) return {};
  return "  <font file=\"font.tga\" cap-height=\"50\" baseline=\"51\" size=\"0.92\" width=\"0.92\">\n" + common::StyleGlyphLines(glyphs) + "  </font>\n";
}

// The logos and the launcher style. Cosmetic: problems are logged, never fatal to the install.
void ExtractArt(install::ImportContext& ctx) {
  std::vector<u8> bytes;
  std::vector<ShapeImage> shapes;
  std::string error;
  if (!ReadDiscFile(ctx, kFrontEnd, bytes) || !common::ReadShapeFile(bytes, shapes, &error) || shapes.size() != kShapeCount) {
    log::Warn("SSX: {} could not be read {}; the launcher will show text instead of logos", kFrontEnd, error);
    return;
  }
  const Image left = Picture(shapes, kLogoLeft), right = Picture(shapes, kLogoRight);
  const PlacedPicture halves[] = {{&left, 0, 0}, {&right, static_cast<int>(left.width), 0}};
  const Image whole = common::JoinPictures(halves);
  Image logo = common::CropVisible(whole, Rect(0, 0, static_cast<float>(whole.width), 196));
  DoubleColours(logo);
  for (const char* file : {install::kArtLogoFull, install::kArtLogoBasic}) {
    if (logo.Empty() || !WriteTga(platform::JoinPath(ctx.artDir, file), logo)) log::Warn("SSX: could not write {}", file);
  }

  const std::string dir = platform::JoinPath(ctx.artDir, install::kArtStyleDir);
  Image quarters[4];
  for (size_t i = 0; i < 4; ++i) quarters[i] = Picture(shapes, kBackdrop[i]);
  const int w = static_cast<int>(quarters[0].width), h = static_cast<int>(quarters[0].height);
  const PlacedPicture pieces[] = {{&quarters[0], 0, 0}, {&quarters[1], w, 0}, {&quarters[2], 0, h}, {&quarters[3], w, h}};
  Image backdrop = common::JoinPictures(pieces);
  common::MakeOpaque(backdrop);
  DoubleColours(backdrop);
  if (!platform::CreateDirectories(dir)) return log::Warn("SSX: could not make {}", dir);
  std::string style = kStyle + ExtractStyleSounds(ctx, dir) + ExtractFont(ctx, dir) + "</style>\n";
  if (backdrop.Empty() || !WriteTga(platform::JoinPath(dir, "backdrop.tga"), backdrop) ||
      !platform::WriteFile(platform::JoinPath(dir, "style.xml"), style)) {
    log::Warn("SSX: could not write the launcher style");
    return;
  }
  log::Info("SSX: made the logos and the launcher style");
}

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
  //   3: the logo at its full brightness.
  //   4: the menus' background, lettering, sounds and music in the launcher style.
  int ImporterVersion() const override { return 4; }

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
  static const SsxImporter importer;
  return importer;
}

}  // namespace ssx::games::ssx
