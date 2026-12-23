#include "ssx/games/ontour/importer.h"

#include "ssx/core/image.h"
#include "ssx/core/log.h"
#include "ssx/games/common/art.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <string>
#include <vector>

namespace ssx::games::ontour {
namespace {

using common::PlacedPicture;
using common::ShapeImage;

// The logo is not one picture on the disc: the press-start screen builds it from pieces (DATA/FE/SCREENS/SCREENS.VIV,
// member data/fe/screens/ssx/fe/main/pressstart.big, its pressstart.ssh; read from a real NTSC-U disc). "19" and "20"
// are the SSX mark's top and bottom, "15" and "16" the words "on tour" and the tail of the r, "11" and "12" the black
// brush stroke behind them. The pieces are put together by eye here; the screen's own layout (pressstart.geo) is not
// read yet.
constexpr const char* kScreens = "DATA/FE/SCREENS/SCREENS.VIV";
constexpr const char* kPressStart = "data/fe/screens/ssx/fe/main/pressstart.big";
struct Piece {
  const char* shape;
  int x, y;
};
constexpr Piece kSsxMark[] = {{"19", 0, 0}, {"20", 0, 128}};
constexpr Piece kOnTour[] = {{"11", 130, 185}, {"12", 386, 185}, {"15", 200, 185}, {"16", 456, 185}};

// A loading screen's page of doodles (DATA/FE/LDSCREEN/LDSCREEN.BIG, data/fe/ldscreen/tips/backhand.ssh, 512x512) for
// the launcher style.
constexpr const char* kLoadScreens = "DATA/FE/LDSCREEN/LDSCREEN.BIG";
constexpr const char* kDoodles = "data/fe/ldscreen/tips/backhand.ssh";

// The menus' look, by eye from the running game: a sketchbook of white paper and black ink, yellow highlighter on the
// chosen line, splashes of pink.
constexpr const char* kStyle = R"(# Made from the installed game. Format: ssx/launcher/style.h
name = SSX On Tour
accent = F4E21A
accent_text = 101010
text = 141414
text_dim = 141414B8
ink = 141414
bar = FFFFFFE0
bar_text = 141414
bar_text_dim = 141414A8
page = FFFFFFC8
panel = F2F0EA
menu_bar = FFFFFFF0
menu_page = F6F4EEE8
focus_fill = F4E21A
focus_text = 101010
roundness = 0
gradient = 0.0 F4F2EC
gradient = 1.0 E6E2D8
picture = doodles.tga FFFFFFC0 -1000 -40 1080 1080 right
fill = EC3C8C 0 0 1920 8 bottom
)";

// A member of one of the disc's archives, decompressed, without reading the rest of the archive.
bool ReadMember(install::ImportContext& ctx, const char* archive, const char* name, std::vector<u8>& out) {
  const vfs::IsoEntry* entry = ctx.image.Find(archive);
  if (!entry) return false;
  std::vector<u8> head(static_cast<size_t>(std::min<u64>(entry->size, 256u << 10)));
  std::vector<common::BigMember> members;
  if (!ctx.image.ReadFileRange(*entry, 0, head.data(), head.size()) || !common::ReadBigArchive(head, members, nullptr, entry->size)) return false;
  const common::BigMember* member = common::FindBigMember(members, name);
  if (!member || member->size > (16u << 20)) return false;
  std::vector<u8> bytes(member->size);
  if (!ctx.image.ReadFileRange(*entry, member->offset, bytes.data(), bytes.size())) return false;
  if (!member->compressed) {
    out = std::move(bytes);
    return true;
  }
  return common::RefPackDecompress(bytes, out);
}

// The same within an archive already read.
bool ReadInner(std::span<const u8> archive, const char* name, std::vector<u8>& out) {
  std::vector<common::BigMember> members;
  if (!common::ReadBigArchive(archive, members)) return false;
  const common::BigMember* member = common::FindBigMember(members, name);
  if (!member) return false;
  const std::span<const u8> data = common::BigMemberData(archive, *member);
  if (!member->compressed) {
    out.assign(data.begin(), data.end());
    return true;
  }
  return common::RefPackDecompress(data, out);
}

bool WriteTga(const std::string& path, const Image& image) {
  const std::vector<u8> tga = EncodeTga(image);
  return platform::WriteFile(path, std::string_view(reinterpret_cast<const char*>(tga.data()), tga.size()));
}

Image Join(const std::vector<ShapeImage>& shapes, std::span<const Piece> pieces) {
  std::vector<Image> images;
  images.reserve(pieces.size());
  std::vector<PlacedPicture> placed;
  for (const Piece& p : pieces) {
    const ShapeImage* shape = common::FindShape(shapes, p.shape);
    if (!shape || shape->image.Empty()) return {};
    images.push_back(shape->image);
    if (shape->storedAlpha) common::WidenStoredAlpha(images.back());
    placed.push_back({&images.back(), p.x, p.y});
  }
  const Image whole = common::JoinPictures(placed);
  return common::CropVisible(whole, Rect(0, 0, static_cast<float>(whole.width), static_cast<float>(whole.height)));
}

// The logos and the launcher style. Cosmetic: problems are logged, never fatal to the install.
void ExtractArt(install::ImportContext& ctx) {
  std::vector<u8> screen, sheet;
  std::vector<ShapeImage> shapes;
  if (!ReadMember(ctx, kScreens, kPressStart, screen) || !ReadInner(screen, "pressstart.ssh", sheet) || !common::ReadShapeFile(sheet, shapes)) {
    log::Warn("SSX On Tour: the press-start screen could not be read; the launcher will show text instead of logos");
  } else {
    std::vector<Piece> whole(std::begin(kSsxMark), std::end(kSsxMark));
    whole.insert(whole.end(), std::begin(kOnTour), std::end(kOnTour));
    const Image full = Join(shapes, whole), basic = Join(shapes, kSsxMark);
    if (full.Empty() || !WriteTga(platform::JoinPath(ctx.artDir, install::kArtLogoFull), full)) log::Warn("SSX On Tour: no full logo");
    if (basic.Empty() || !WriteTga(platform::JoinPath(ctx.artDir, install::kArtLogoBasic), basic)) log::Warn("SSX On Tour: no basic logo");
  }

  const std::string dir = platform::JoinPath(ctx.artDir, install::kArtStyleDir);
  std::vector<u8> bytes;
  std::vector<ShapeImage> page;
  Image doodles;
  if (ReadMember(ctx, kLoadScreens, kDoodles, bytes) && common::ReadShapeFile(bytes, page) && !page.empty()) {
    doodles = page.front().image;
    common::MakeOpaque(doodles);
  }
  if (doodles.Empty() || !platform::CreateDirectories(dir) || !WriteTga(platform::JoinPath(dir, "doodles.tga"), doodles) ||
      !platform::WriteFile(platform::JoinPath(dir, "style.cfg"), kStyle)) {
    log::Warn("SSX On Tour: could not make the launcher style");
    return;
  }
  log::Info("SSX On Tour: made the logos and the launcher style");
}

class OnTourImporter final : public install::GameImporter {
public:
  OnTourImporter() {
    // Values read from a real NTSC-U disc image: SYSTEM.CNF has "BOOT2 = cdrom0:\SLUS_212.78;1", "VER = 1.00",
    // "VMODE = NTSC"; the volume label is blank, so it is not checked.
    install::KnownVersion ntscU;
    ntscU.versionId = "ps2-ntsc-u";
    ntscU.label = "PlayStation 2 \xC2\xB7 NTSC-U";
    ntscU.bootSerial = "SLUS_212.78";
    versions_.push_back(std::move(ntscU));
  }

  const char* GameId() const override { return "ontour"; }
  const char* GameName() const override { return "SSX On Tour"; }
  const std::vector<install::KnownVersion>& Versions() const override { return versions_; }

  // History (bump on any change to Unpack's output; installs rebuild automatically):
  //   1: every file on the disc as it is, the logos and a first launcher style.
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
  static const OnTourImporter importer;
  return importer;
}

}  // namespace ssx::games::ontour
