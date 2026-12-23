#include "ssx/games/ssx/importer.h"

#include "ssx/core/image.h"
#include "ssx/core/log.h"
#include "ssx/games/common/art.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <string>
#include <vector>

namespace ssx::games::ssx {
namespace {

using common::PlacedPicture;
using common::ShapeImage;

// The front end's pictures, DATA/FEART/TRACK/BXFE3D.SSH on the NTSC-U disc: 138 shapes of 256x256 or smaller, all called
// "obj", so they are taken by their place in the file (read from a real disc). The logo is in two halves, "SS" in shape
// 0 and "X" in shape 88, side by side, with the copyright line below from row 200; the dark patterned tiles behind the
// menus are 125 to 127.
constexpr const char* kFrontEnd = "DATA/FEART/TRACK/BXFE3D.SSH";
constexpr size_t kLogoLeft = 0, kLogoRight = 88, kBackdrop = 125;
constexpr size_t kShapeCount = 138;

// The menus' look, by eye from the running game: deep blue and violet behind chrome rings, bright orange for what is
// chosen, light lettering.
constexpr const char* kStyle = R"(# Made from the installed game. Format: ssx/launcher/style.h
name = SSX
accent = E8891C
accent_text = 101020
text = EEF0FA
text_dim = EEF0FAB0
ink = C8CCE0
bar = 0C0C26D8
bar_text = EEF0FA
bar_text_dim = EEF0FAB0
page = 16163ACC
panel = 262A58
menu_bar = 0C0C26F0
menu_page = 1A1A44E8
focus_fill = E8891C
focus_text = 101020
roundness = 0.5
gradient = 0.0 06061A
gradient = 0.55 141444
gradient = 1.0 2A2266
picture = backdrop.tga FFFFFF60 -260 -40 1180 1180 right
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
  const Image logo = common::CropVisible(whole, Rect(0, 0, static_cast<float>(whole.width), 196));
  for (const char* file : {install::kArtLogoFull, install::kArtLogoBasic}) {
    if (logo.Empty() || !WriteTga(platform::JoinPath(ctx.artDir, file), logo)) log::Warn("SSX: could not write {}", file);
  }

  const std::string dir = platform::JoinPath(ctx.artDir, install::kArtStyleDir);
  Image backdrop = Picture(shapes, kBackdrop);
  common::MakeOpaque(backdrop);
  if (!platform::CreateDirectories(dir) || backdrop.Empty() || !WriteTga(platform::JoinPath(dir, "backdrop.tga"), backdrop) ||
      !platform::WriteFile(platform::JoinPath(dir, "style.cfg"), kStyle)) {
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
  int ImporterVersion() const override { return 1; }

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
