#include "ssx/games/ssx3/importer.h"

#include "launcher_style.h"

#include "ssx/core/image.h"
#include "ssx/core/log.h"
#include "ssx/games/common/texture_pack.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/vector_font.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/games/ssx3/lui.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

namespace ssx::games::ssx3 {
namespace {

using common::BigMember;
using common::FindShape;
using common::ReadShapeFile;
using common::ShapeImage;

// Where the launcher's logos come from, read from the NTSC-U disc's DATA/UI/FE_1.SSH:
//   "ssxt" ("ssxtext", 512x512): the full SSX 3 logo fills rows 0-347, rider silhouettes below.
//   "FE t" ("FE three", 256x256): a small white SSX3 mark in the top-left corner, (4,2)-(94,44),
//                                 above a large orange "3".
// Each logo is cropped to its visible pixels inside a search region, plus a small margin.
constexpr const char* kFrontEndShapes = "DATA/UI/FE_1.SSH";

struct LogoSource {
  const char* shape;
  Rect searchRegion;
  const char* artFile;
};
constexpr LogoSource kLogos[] = {
    {"ssxt", Rect(0, 0, 512, 380), install::kArtLogoFull},
    {"FE t", Rect(0, 0, 128, 80), install::kArtLogoBasic},
};

// Pulls the logos out of the front-end shapes into ctx.artDir. Cosmetic: problems are logged,
// never fatal to the install.
void ExtractLogos(install::ImportContext& ctx) {
  const vfs::IsoEntry* entry = ctx.image.Find(kFrontEndShapes);
  std::vector<u8> bytes;
  if (!entry || entry->size > (16u << 20) || !ctx.image.ReadFile(*entry, bytes)) {
    log::Warn("SSX 3: {} not found; the launcher will show text instead of logos", kFrontEndShapes);
    return;
  }
  std::vector<ShapeImage> shapes;
  std::string error;
  if (!ReadShapeFile(bytes, shapes, &error)) {
    log::Warn("SSX 3: could not read {}: {}", kFrontEndShapes, error);
    return;
  }
  for (const LogoSource& logo : kLogos) {
    const ShapeImage* shape = FindShape(shapes, logo.shape);
    if (!shape || shape->image.Empty()) {
      log::Warn("SSX 3: shape '{}' missing or unreadable{}", logo.shape, shape ? ": " + shape->error : std::string());
      continue;
    }
    const Rect bounds = VisibleBounds(shape->image, logo.searchRegion);
    if (bounds.Empty()) {
      log::Warn("SSX 3: shape '{}' has nothing visible where the logo should be", logo.shape);
      continue;
    }
    const Rect padded = bounds.Inflated(2.0f).Intersected(Rect(0, 0, static_cast<float>(shape->image.width),
                                                               static_cast<float>(shape->image.height)));
    const Image cropped = Crop(shape->image, static_cast<u32>(padded.x), static_cast<u32>(padded.y),
                               static_cast<u32>(padded.w), static_cast<u32>(padded.h));
    const std::vector<u8> tga = EncodeTga(cropped);
    const std::string path = platform::JoinPath(ctx.artDir, logo.artFile);
    if (!platform::WriteFile(path, std::string_view(reinterpret_cast<const char*>(tga.data()), tga.size()))) {
      log::Warn("SSX 3: could not write {}", path);
      continue;
    }
    log::Info("SSX 3: extracted {} ({}x{}) from '{}'", logo.artFile, cropped.width, cropped.height, logo.shape);
  }
}

bool WriteTga(const std::string& path, const Image& image) {
  const std::vector<u8> tga = EncodeTga(image);
  return platform::WriteFile(path, std::string_view(reinterpret_cast<const char*>(tga.data()), tga.size()));
}

// Pictures for the event lobby, read from the NTSC-U disc:
//   DATA/UI/CHARPIC.BIG  <rider>_flat.ssh and <rider>_small_flat.ssh for the ten main riders
//   DATA/UI/COURSPIC.BIG <course code>.ssh for the 17 coded courses (none for the peak races)
// Each member is a shape file holding one picture. The large ones are kept.
constexpr const char* kCharacterPictures = "DATA/UI/CHARPIC.BIG";
constexpr const char* kCoursePictures = "DATA/UI/COURSPIC.BIG";

// Writes `<artDir>/<folder>/<key>.tga` from each wanted member of a BIG archive of shapes.
// Cosmetic like the logos: problems are logged and skipped.
void ExtractPictureArchive(install::ImportContext& ctx, const char* archivePath, const char* folder,
                           const std::vector<std::pair<std::string, std::string>>& memberToKey) {
  const vfs::IsoEntry* entry = ctx.image.Find(archivePath);
  std::vector<u8> bytes;
  if (!entry || entry->size > (64u << 20) || !ctx.image.ReadFile(*entry, bytes)) {
    log::Warn("SSX 3: {} not found; the lobby will show stand-in pictures", archivePath);
    return;
  }
  std::vector<BigMember> members;
  std::string error;
  if (!common::ReadBigArchive(bytes, members, &error)) {
    log::Warn("SSX 3: could not read {}: {}", archivePath, error);
    return;
  }
  const std::string dir = platform::JoinPath(ctx.artDir, folder);
  if (!platform::CreateDirectories(dir)) {
    log::Warn("SSX 3: could not create {}", dir);
    return;
  }
  int written = 0;
  for (const auto& [memberPath, key] : memberToKey) {
    const BigMember* member = common::FindBigMember(members, memberPath);
    if (!member || member->compressed) {
      log::Warn("SSX 3: {} has no usable {}", archivePath, memberPath);
      continue;
    }
    std::vector<ShapeImage> shapes;
    if (!ReadShapeFile(common::BigMemberData(bytes, *member), shapes, &error) || shapes.empty() || shapes.front().image.Empty()) {
      log::Warn("SSX 3: could not read the picture in {}/{}", archivePath, memberPath);
      continue;
    }
    // These are whole pictures, nothing of them see-through. A few (ERA5, ESS3) come with the console's own alpha,
    // where 128 is opaque and which may say how shiny a place is instead.
    Image& picture = shapes.front().image;
    if (shapes.front().storedAlpha) {
      for (size_t a = 3; a < picture.rgba.size(); a += 4) picture.rgba[a] = 255;
    }
    if (!WriteTga(platform::JoinPath(dir, key + ".tga"), picture)) {
      log::Warn("SSX 3: could not write the picture for {}", key);
      continue;
    }
    ++written;
  }
  log::Info("SSX 3: extracted {} pictures from {}", written, archivePath);
}

// The other riders' pictures: head shots on the "CharsOnline" sheets in DATA/UI/FE_1.SSH, in
// 100x128 cells from the top left (read from a real NTSC-U disc). The sheets also hold the
// main riders, whose CHARPIC portraits are used instead (Viggo's head shot is CharsOnline02
// (1,1)). Cells matched to riders by eye and confirmed by the project owner.
struct HeadShot {
  const char* artKey;
  const char* sheet;  // the shape's long name
  int column, row;
};
constexpr HeadShot kHeadShots[] = {
    {"myth", "CharsOnline01", 0, 0},          {"canhuck", "CharsOnline01", 2, 0},
    {"cudmore", "CharsOnline01", 3, 0},       {"brodi", "CharsOnline01", 4, 0},
    {"eddie", "CharsOnline01", 0, 1},         {"hiro", "CharsOnline01", 3, 1},
    {"jp", "CharsOnline01", 4, 1},
    {"luther", "CharsOnline01", 1, 2},        {"marisol", "CharsOnline01", 3, 2},
    {"marty", "CharsOnline01", 4, 2},
    {"svelteluther", "CharsOnline01", 1, 3},
    {"seeiah", "CharsOnline01", 4, 3},        {"snowballs", "CharsOnline02", 0, 0},
    {"gutless", "CharsOnline02", 1, 0},
    {"stretch", "CharsOnline02", 0, 1},       {"legend", "CharsOnline03", 0, 0},
    {"bunnysan", "CharsOnline03", 0, 1},      {"jurgen", "CharsOnline03", 1, 1},
    {"unknownrider", "CharsOnline04", 0, 0},  {"churchill", "CharsOnline05", 0, 0},
};
constexpr const char* kHeadShotFile = "DATA/UI/FE_1.SSH";
constexpr u32 kHeadShotWidth = 100;
constexpr u32 kHeadShotHeight = 128;

void ExtractHeadShots(install::ImportContext& ctx) {
  const vfs::IsoEntry* entry = ctx.image.Find(kHeadShotFile);
  std::vector<u8> bytes;
  std::vector<ShapeImage> shapes;
  std::string error;
  if (!entry || entry->size > (64u << 20) || !ctx.image.ReadFile(*entry, bytes) || !ReadShapeFile(bytes, shapes, &error)) {
    log::Warn("SSX 3: could not read {}; other riders will show stand-in pictures", kHeadShotFile);
    return;
  }
  const std::string dir = platform::JoinPath(ctx.artDir, install::kArtCharactersDir);
  if (!platform::CreateDirectories(dir)) return;
  int written = 0;
  for (const HeadShot& h : kHeadShots) {
    const ShapeImage* sheet = common::FindShape(shapes, h.sheet);
    const u32 x = static_cast<u32>(h.column) * kHeadShotWidth;
    const u32 y = static_cast<u32>(h.row) * kHeadShotHeight;
    if (!sheet || sheet->image.width < x + kHeadShotWidth || sheet->image.height < y + kHeadShotHeight) {
      log::Warn("SSX 3: {} has no head shot for {}", kHeadShotFile, h.artKey);
      continue;
    }
    if (WriteTga(platform::JoinPath(dir, std::string(h.artKey) + ".tga"), Crop(sheet->image, x, y, kHeadShotWidth, kHeadShotHeight))) {
      ++written;
    }
  }
  log::Info("SSX 3: extracted {} head shots from {}", written, kHeadShotFile);
}

void ExtractPictures(install::ImportContext& ctx) {
  std::vector<std::pair<std::string, std::string>> characters;
  for (const EventCharacter& c : EventCharacters()) {
    const bool headShot = std::any_of(std::begin(kHeadShots), std::end(kHeadShots),
                                      [&](const HeadShot& h) { return std::string_view(h.artKey) == c.artKey; });
    if (*c.artKey && !headShot) characters.emplace_back(std::string(c.artKey) + "_flat.ssh", c.artKey);
  }
  ExtractPictureArchive(ctx, kCharacterPictures, install::kArtCharactersDir, characters);
  ExtractHeadShots(ctx);

  std::vector<std::pair<std::string, std::string>> courses;
  for (const EventCourse& c : EventCourses()) {
    if (*c.code) courses.emplace_back(std::string(c.code) + ".ssh", c.code);
  }
  ExtractPictureArchive(ctx, kCoursePictures, install::kArtCoursesDir, courses);
}

// The UI layouts (lui.h): the front end, the in-race overlays, and the loading and start-up screens.
constexpr const char* kLayouts[] = {"DATA/UI/FE.LUI", "DATA/UI/OV.LUI", "DATA/UI/GL.LUI", "DATA/UI/FL.LUI", "DATA/UI/SU.LUI"};

// Anchors the unpacked UI layouts for wide pictures. One that can't be read stays as it is on the disc: the menus then
// just look as they did on the PS2. False only if a changed file could not be written.
bool AnchorLayouts(install::ImportContext& ctx) {
  for (const char* name : kLayouts) {
    const std::string path = platform::JoinPath(ctx.outputDir, name);
    std::vector<u8> bytes;
    if (!platform::PathExists(path) || !platform::ReadFile(path, bytes)) {
      log::Warn("SSX 3: {} not found; its screens stay 4:3", name);
      continue;
    }
    std::string error;
    const int anchors = AnchorLui(bytes, &error);
    if (anchors < 0) {
      log::Warn("SSX 3: {}: {}; its screens stay 4:3", name, error);
      continue;
    }
    if (!platform::WriteFile(path, std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()))) {
      ctx.error = "Could not write " + path + ".";
      return false;
    }
    log::Info("SSX 3: {}: {} elements anchored for wide pictures", name, anchors);
  }
  return true;
}

// The fonts that are made into outlines (vector_font.h), and the letters of them that are best traced in a way picked by eye.
// Tried out with every way of each; do so again after a change to letter_trace.cpp.
constexpr common::FontToTrace kFonts[] = {
    {"DATA/FONTS/FEFONT",
     "2:0 #:16 $:4 &:13 *:26 ;:17 3:0 8:26 ?:0 A:16 B:0 K:13 W:3 X:5 i:39 j:4 m:1 s:2 t:52 ^:13 /:28"},
    {"DATA/FONTS/HUDFONT",
     "3:72 7:5 8:26 9:5 K:16 k:16 M:12 m:12 Q:28 q:28 T:1 t:1 Y:27 y:27 &:5 #:12 <:4 >:3"},
    {"DATA/FONTS/DEBUGFNT",
     "#:12 $:16 &:0 1:16 3:11 8:22 ?:7 A:3 B:12 C:12 M:4 S:18 X:0 a:2 b:0 g:17 m:3 s:0 v:0 w:0 x:3 y:1 z:0"},
};

class Ssx3Importer final : public install::GameImporter {
public:
  Ssx3Importer() {
    // Values read from a real NTSC-U disc image: SYSTEM.CNF has
    // "BOOT2 = cdrom0:\SLUS_207.72;1", "VER = 1.00", "VMODE = NTSC"; the volume label is SSX3.
    install::KnownVersion ntscU;
    ntscU.versionId = "ps2-ntsc-u";
    ntscU.label = "PlayStation 2 \xC2\xB7 NTSC-U";
    ntscU.bootSerial = "SLUS_207.72";
    ntscU.volumeId = "SSX3";
    // No reference hash recorded yet. Add the published SHA-1 of a verified dump here so
    // installs from it are marked as known good.
    versions_.push_back(std::move(ntscU));
  }

  const char* GameId() const override { return "ssx3"; }
  const char* GameName() const override { return "SSX 3"; }
  const std::vector<install::KnownVersion>& Versions() const override { return versions_; }
  // No such disc has been looked at yet.
  std::vector<install::ExtraDisc> Extras() const override { return {{install::Console::Xbox, "textures", "ssxuniverse.ssx3-xbox", false, {}, {"Comes in a later version", "What its textures add isn't known yet: nobody has looked at the disc"}}, {std::nullopt, "PCSX2 texture pack by Bl4ckH4nd", common::KnownPackMod("ssx3"), true, {}, {"About 1,600 of the game's textures at up to four times the size", "Riders, courses and menus look sharper", "Only looks change: the game plays the same", "Made by Bl4ckH4nd; download it from them first"}}}; }

  // History (bump on any change to Unpack's output; installs rebuild automatically):
  //   1: extract every file on the disc as-is. What the decomp needs is not known yet,
  //      so nothing is converted or skipped. PAD0.000 and PAD1.000 (256 MB each) are pure
  //      filler: every byte is 0x30 ('0'), and the two files are identical. They only exist
  //      to position data on the disc, so a later version can safely leave them out.
  //   2: leave out PAD0.000 and PAD1.000 (512 MB of filler). They stay in the kept disc
  //      image, so nothing is lost.
  //   3: also extract the full and basic logos from DATA/UI/FE_1.SSH for the launcher.
  //   4: also extract the main riders' portraits (DATA/UI/CHARPIC.BIG) and the courses'
  //      pictures (DATA/UI/COURSPIC.BIG) for the event lobby.
  //   5: also the other riders' head shots, cut from the CharsOnline sheets in DATA/UI/FE_1.SSH.
  //   6: Churchill's head shot (CharsOnline05).
  //   7: DATA/UI/*.LUI get anchors, for pictures wider than 4:3 (lui.h).
  //   8: anchors for the in-race menus' metal trim, and panels whose group slides in.
  //   9: the launcher style (art/style), from the menus' textures and font.
  //   10: the launcher style's pages are greyer.
  //   11: no Online in the main menu (FE.LUI).
  //   12: the launcher style has the menus' sounds and music.
  //   14: Gravitude's and Kick Doubt's lobby pictures are opaque.
  //   16: the BIG archives are folders with their files in them.
  //   18: outlines of the fonts (vector_font.h), which the launcher style's letters are drawn from too.
  //   19: the BIG archives stay as they are on the disc again: 9,000 files took too long to write, and mods don't need them.
  int ImporterVersion() const override { return 19; }

  bool Unpack(install::ImportContext& ctx) const override {
    if (!install::ExtractFiles(ctx, [](const vfs::IsoEntry& e) { return e.path != "PAD0.000" && e.path != "PAD1.000"; })) {
      return false;
    }
    if (!AnchorLayouts(ctx)) return false;
    common::WriteVectorFonts(ctx.outputDir, kFonts);
    if (!ctx.artDir.empty()) {
      ExtractLogos(ctx);
      ExtractPictures(ctx);
      ExtractStyle(ctx);
    }
    return true;
  }

private:
  std::vector<install::KnownVersion> versions_;
};

}  // namespace

const install::GameImporter& Importer() {
  static const Ssx3Importer importer;
  return importer;
}

}  // namespace ssx::games::ssx3
