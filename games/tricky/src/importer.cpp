#include "ssx/games/tricky/importer.h"

#include "ssx/core/image.h"
#include "ssx/core/log.h"
#include "ssx/games/common/texture_pack.h"
#include "ssx/games/common/art.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_font.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/vector_font.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include "style_sounds.h"
#include "xbox_textures.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <vector>

namespace ssx::games::tricky {
namespace {

using common::ShapeImage;

// Where the art comes from, read from the NTSC-U disc (256x256 sheets):
//   DATA/TEXTURES/LOADING.SSH "loa2": the full SSX Tricky logo in rows 0-153 (its shadow reaching the last), rider
//                             silhouettes in two rows from row 157.
//                             "loa1": the loading screens' globe (0,0)-(180,112), a sparkle at (216,0) and a map of
//                             the world (68,188)-(224,256), beside a tile of yellow hexagons.
//   DATA/TEXTURES/FE_1.SSH    "fe_2": a small logo in the top-left corner, (0,0)-(100,62), above the menus' icons.
//                             "fe_1": the menus' frame: the slotted bar along the top in rows 6-34, the gold and white
//                             swooshes from row 172 (the white one in rows 201-222, the lower gold one below row 224, left of the icons).
struct ArtSource {
  const char* file;
  const char* shape;
  Rect region;
  const char* out;  // in the art folder
  bool brighter;  // colours a quarter brighter (the logos look dull as they are, but doubled as the GS reads them too bright)
};
constexpr ArtSource kArt[] = {
    {"DATA/TEXTURES/LOADING.SSH", "loa2", Rect(0, 0, 256, 154), install::kArtLogoFull, true},
    {"DATA/TEXTURES/FE_1.SSH", "fe_2", Rect(0, 0, 104, 64), install::kArtLogoBasic, true},
};

// The look of the loading screens, from the code that draws them (the decomp's main/loadmodules.cpp: drawBackdrop,
// drawBorder, drawProgressIcons and c1PTrackLoad::renderPictures) and held against the running game. The numbers are its
// 640x480 ones times 2.25, with 240 more on each side as on a 16:9 screen: a yellow ground, rows of hexagons at the top
// and the bottom, the black strips with their steps and shadows, the map of the world, the riders that show how far the
// load is, and three faint lines that go up and down.
constexpr const char* kStyle = R"(<?xml version="1.0" encoding="UTF-8"?>
<!-- Made from the installed game. Format: docs/launcher-styles.md -->
<style name="SSX Tricky">
  <color name="accent" value="F3BA1B"/>
  <color name="accent-text" value="101010"/>
  <color name="text" value="FFFFFF"/>
  <color name="text-dim" value="F0ECDCC8"/>
  <color name="main-text" value="101010"/>
  <color name="main-text-dim" value="101010E0"/>
  <color name="main-accent" value="101010"/>
  <color name="ink" value="FFFFFF"/>
  <color name="bar" value="080808F0"/>
  <color name="bar-text" value="FFFFFF"/>
  <color name="bar-text-dim" value="FFFFFFB8"/>
  <color name="page" value="0A0802A8"/>
  <color name="panel" value="2A230C"/>
  <color name="menu-bar" value="080808F4"/>
  <color name="menu-page" value="1C1704E0"/>
  <color name="focus-fill" value="F3BA1B"/>
  <color name="focus-text" value="101010"/>
  <shape roundness="0.12"/>
  <background>
    <stop at="0" color="C29415"/>
    <picture file="hexagons.tga" color="FFFFFF" x="-128" y="-171" width="fill" height="482" tile="262.5" flip="yes"/>
    <picture file="hexagons.tga" color="FFFFFF" x="0" y="-380" width="fill" height="482" from="bottom" tile="262.5"/>
    <!-- The shadows of the two black strips, then the strips. -->
    <fill color="00000066" x="0" y="0" width="fill" height="144"/>
    <fill color="00000066" x="0" y="144" width="528" height="54"/>
    <picture file="step.tga" color="00000066" x="528" y="144" width="54" height="54" flip="yes"/>
    <fill color="00000066" x="582" y="144" width="fill" height="54" margin="492"/>
    <picture file="step.tga" color="00000066" x="-492" y="144" width="54" height="54" from="right" flip="yes"/>
    <fill color="00000066" x="-438" y="144" width="162" height="54" from="right"/>
    <picture file="last.tga" color="00000066" x="-276" y="144" width="54" height="54" from="right" flip="yes"/>
    <picture file="edge.tga" color="00000066" x="-222" y="144" width="222" height="54" from="right" flip="yes"/>
    <fill color="00000066" x="0" y="-198" width="fill" height="198" from="bottom"/>
    <fill color="00000066" x="0" y="-252" width="528" height="54" from="bottom"/>
    <picture file="step.tga" color="00000066" x="528" y="-252" width="54" height="54" from="bottom"/>
    <fill color="00000066" x="582" y="-252" width="fill" height="54" from="bottom" margin="492"/>
    <picture file="step.tga" color="00000066" x="-492" y="-252" width="54" height="54" from="right bottom"/>
    <fill color="00000066" x="-438" y="-252" width="162" height="54" from="right bottom"/>
    <picture file="last.tga" color="00000066" x="-276" y="-252" width="54" height="54" from="right bottom"/>
    <picture file="edge.tga" color="00000066" x="-222" y="-252" width="222" height="54" from="right bottom"/>
    <fill color="000000" x="0" y="0" width="fill" height="126"/>
    <fill color="000000" x="0" y="126" width="510" height="54"/>
    <picture file="step.tga" color="000000" x="510" y="126" width="54" height="54" flip="yes"/>
    <fill color="000000" x="564" y="126" width="fill" height="54" margin="510"/>
    <picture file="step.tga" color="000000" x="-510" y="126" width="54" height="54" from="right" flip="yes"/>
    <fill color="000000" x="-456" y="126" width="162" height="54" from="right"/>
    <picture file="last.tga" color="000000" x="-294" y="126" width="54" height="54" from="right" flip="yes"/>
    <picture file="edge.tga" color="000000" x="-240" y="126" width="240" height="54" from="right" flip="yes"/>
    <fill color="000000" x="0" y="-180" width="fill" height="180" from="bottom"/>
    <fill color="000000" x="0" y="-234" width="510" height="54" from="bottom"/>
    <picture file="step.tga" color="000000" x="510" y="-234" width="54" height="54" from="bottom"/>
    <fill color="000000" x="564" y="-234" width="fill" height="54" from="bottom" margin="510"/>
    <picture file="step.tga" color="000000" x="-510" y="-234" width="54" height="54" from="right bottom"/>
    <fill color="000000" x="-456" y="-234" width="162" height="54" from="right bottom"/>
    <picture file="last.tga" color="000000" x="-294" y="-234" width="54" height="54" from="right bottom"/>
    <picture file="edge.tga" color="000000" x="-240" y="-234" width="240" height="54" from="right bottom"/>
    <!-- The map with its marker, the riders and the three lines that go up and down. -->
    <picture file="map.tga" color="737373" x="-960" y="0" width="644" height="180" from="right"/>
    <picture file="spark.tga" color="FFFFFF" x="-942" y="6" width="75" height="75" from="right"/>
    <picture file="riders.tga" color="F3D88E" x="-1230" y="-186" width="690" height="92" from="right bottom"/>
    <fill color="FFFFFF4C" x="0" y="11" width="fill" height="2.25" to-y="158" seconds="1.7"/>
    <fill color="FFFFFF4C" x="0" y="11" width="fill" height="2.25" to-y="158" seconds="4.2"/>
    <fill color="FFFFFF4C" x="0" y="11" width="fill" height="2.25" to-y="158" seconds="6.7"/>
    <!-- The edge of the side bar. -->
    <fill color="F3BA1B" x="376" y="0" width="4" height="fill" front="yes"/>
  </background>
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

// The style's pictures: pieces of the two sheets, where cFlakeSpinnerLoad's slots have them.
struct StylePiece {
  u32 x, y, w, h;
  const char* out;
};
constexpr StylePiece kStylePieces[] = {
    {0, 149, 64, 107, "hexagons.tga"}, {66, 193, 159, 63, "map.tga"}, {220, 5, 33, 31, "spark.tga"},
    {198, 114, 24, 24, "step.tga"},    {225, 114, 24, 24, "last.tga"},
    {247, 114, 1, 24, "edge.tga"},  // the last column of that, which goes on to the side of a wide picture
};
// The riders on the second sheet, and where each stands in their row.
struct RiderPiece {
  u32 left, top, w, h;
  int x, y;
};
constexpr RiderPiece kRiders[] = {{6, 161, 39, 27, 0, 24},   {56, 158, 31, 28, 50, 16},  {98, 161, 41, 28, 95, 13},  {154, 162, 44, 25, 145, 9},
                                  {209, 153, 33, 45, 199, 0}, {11, 192, 26, 39, 242, 4}, {54, 194, 39, 48, 285, 7}, {106, 195, 40, 50, 337, 12},
                                  {152, 203, 47, 49, 389, 20}, {209, 205, 34, 44, 446, 24}};

bool ExtractStylePictures(install::ImportContext& ctx, const std::string& dir) {
  const vfs::IsoEntry* entry = ctx.image.Find("DATA/TEXTURES/LOADING.SSH");
  std::vector<u8> bytes;
  std::vector<ShapeImage> shapes;
  if (!entry || entry->size > (16u << 20) || !ctx.image.ReadFile(*entry, bytes) || !common::ReadShapeFile(bytes, shapes)) return false;
  const auto sheet = [&](const char* name) {
    const ShapeImage* shape = common::FindShape(shapes, name);
    Image image = shape ? shape->image : Image();
    if (shape && shape->storedAlpha) common::WidenStoredAlpha(image);
    return image;
  };
  const Image pieces = sheet("loa1"), riders = sheet("loa2");
  bool all = !pieces.Empty() && !riders.Empty();
  for (const StylePiece& p : kStylePieces) {
    const Image picture = Crop(pieces, p.x, p.y, p.w, p.h);
    all = !picture.Empty() && WriteTga(platform::JoinPath(dir, p.out), picture) && all;
  }
  std::vector<Image> cut;
  cut.reserve(std::size(kRiders));
  std::vector<common::PlacedPicture> placed;
  for (const RiderPiece& r : kRiders) placed.push_back({&cut.emplace_back(Crop(riders, r.left, r.top, r.w, r.h)), r.x, r.y});
  const Image row = common::JoinPictures(placed);
  return !row.Empty() && WriteTga(platform::JoinPath(dir, "riders.tga"), row) && all;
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
    if (art.brighter) BrightenColours(picture);
    const std::string path = platform::JoinPath(ctx.artDir, art.out);
    if (picture.Empty() || !WriteTga(path, picture)) {
      log::Warn("SSX Tricky: no {} from '{}' in {}", art.out, art.shape, art.file);
    }
  }
  styleComplete = styleComplete && ExtractStylePictures(ctx, styleDir);
  std::string style = kStyle + ExtractStyleSounds(ctx, styleDir);
  std::vector<u8> sfn;
  const vfs::IsoEntry* fontFile = ctx.image.Find("DATA/FONTS/TITLE.SFN");
  Image sheet;
  std::vector<common::EaGlyph> glyphs;
  if (fontFile && fontFile->size <= (1u << 20) && ctx.image.ReadFile(*fontFile, sfn) && common::ReadEaFont(sfn, sheet, glyphs)) {
    // The menus' bold italic, made four times as large so that it stays sharp in the launcher. Its capitals are 16
    // pixels tall and stand 19 below the top of the line (both times four).
    std::vector<u8> outlines;
    (void)platform::ReadFile(platform::JoinPath(ctx.outputDir, "DATA/FONTS/TITLE.TTF"), outlines);  // made before this
    common::EnlargeFont(sheet, glyphs, 4, true, outlines);
    if (WriteTga(platform::JoinPath(styleDir, "font.tga"), sheet)) {
      style += "  <font file=\"font.tga\" cap-height=\"64\" baseline=\"76\" size=\"0.92\" width=\"0.92\">\n" + common::StyleGlyphLines(glyphs) + "  </font>\n";
    }
  } else {
    log::Warn("SSX Tricky: launcher style: DATA/FONTS/TITLE.SFN could not be read; it keeps the launcher's lettering");
  }
  style += "</style>\n";
  if (!styleComplete || !platform::WriteFile(platform::JoinPath(styleDir, "style.xml"), style)) {
    log::Warn("SSX Tricky: could not make the launcher style");
    return;
  }
  log::Info("SSX Tricky: made the logos and the launcher style");
}

// The lobby's pictures: the loading screens' cards of the riders and courses, one 256x256 picture in a file of its own for
// each (the names are from the decomp's main/loadmodules.cpp). The game draws the whole card 254 by 79 on its 640x480
// screen (cFlakeSpinnerLoad::drawPanel), so it is much wider than it is kept.
constexpr const char* kCards = "DATA/TEXTURES/PS2LOAD.BIG";
constexpr u32 kCardSize = 256;
constexpr u32 kCardWidth = 823;  // at 256 rows

struct CourseCard {
  const char* code;  // EventCourse::code
  const char* file;
};
constexpr CourseCard kCourseCards[] = {
    {"gari", "ldtrackgari.ssh"},   {"snow", "ldtracksnow.ssh"},    {"elysium", "ldtrackelys.ssh"}, {"mesa", "ldtrackmesa.ssh"},
    {"merquer", "ldtrackmerq.ssh"}, {"megaple", "ldtracktoky.ssh"}, {"aloha", "ldtrackaloh.ssh"},   {"alaska", "ldtrackalas.ssh"},
    {"untrack", "ldtrackuntr.ssh"}, {"pipe", "ldtrackpipe.ssh"},
};

// The riders' are ldrider<EventCharacter::artKey>.ssh.
constexpr const char* kRiderCards[] = {"eddie", "kaori", "luther", "mac", "moby", "zoe", "jp", "elise", "psymon", "seeiah", "brodi", "marisol"};

// One card as the game shows it. Empty if it isn't there or can't be read.
Image ReadCard(std::span<const u8> archive, const std::vector<common::BigMember>& members, const std::string& file) {
  const common::BigMember* member = common::FindBigMember(members, file);
  if (!member) return {};
  std::span<const u8> data = common::BigMemberData(archive, *member);
  std::vector<u8> unpacked;
  if (common::IsRefPack(data)) {
    if (!common::RefPackDecompress(data, unpacked)) return {};
    data = unpacked;
  }
  std::vector<ShapeImage> shapes;
  if (!common::ReadShapeFile(data, shapes) || shapes.empty()) return {};
  ShapeImage& card = shapes.front();
  if (card.image.width != kCardSize || card.image.height != kCardSize) return {};
  if (card.storedAlpha) common::WidenStoredAlpha(card.image);
  return common::StretchAcross(card.image, kCardWidth);
}

// Cosmetic as well: the lobby shows initials for whatever isn't there.
void ExtractCards(install::ImportContext& ctx) {
  const vfs::IsoEntry* entry = ctx.image.Find(kCards);
  std::vector<u8> bytes;
  std::vector<common::BigMember> members;
  if (!entry || entry->size > (16u << 20) || !ctx.image.ReadFile(*entry, bytes) || !common::ReadC0fbArchive(bytes, members)) {
    log::Warn("SSX Tricky: {} can't be read; the lobby will show stand-in pictures", kCards);
    return;
  }
  const std::string courses = platform::JoinPath(ctx.artDir, install::kArtCoursesDir);
  const std::string riders = platform::JoinPath(ctx.artDir, install::kArtCharactersDir);
  if (!platform::CreateDirectories(courses) || !platform::CreateDirectories(riders)) {
    log::Warn("SSX Tricky: could not create the folders for the lobby's pictures");
    return;
  }
  size_t written = 0;
  const auto write = [&](const std::string& dir, const char* name, const Image& picture) {
    if (!picture.Empty() && WriteTga(platform::JoinPath(dir, std::string(name) + ".tga"), picture)) ++written;
    else log::Warn("SSX Tricky: no picture of {} from {}", name, kCards);
  };
  for (const CourseCard& c : kCourseCards) write(courses, c.code, ReadCard(bytes, members, c.file));
  for (const char* r : kRiderCards) write(riders, r, ReadCard(bytes, members, std::string("ldrider") + r + ".ssh"));
  log::Info("SSX Tricky: made {} pictures of riders and courses", written);
}

// The fonts that are made into outlines (vector_font.h), and the letters of them that are best traced in a way picked by eye.
// SMLFONT is too small to be traced: a letter of it is six pixels high.
// MENU's accented letters don't come out well either.
// Tried out with every way of each; do so again after a change to letter_trace.cpp.
constexpr common::FontToTrace kFonts[] = {
    {"DATA/FONTS/TITLE",
     "&:17 ,:12 3:1 7:28 8:4 A:16 B:97 K:6 R:1 X:1 Z:6 w:3 x:2 z:6"},
    {"DATA/FONTS/MENU",
     "1:30 3:80 Q:6 X:17 K:20 a:10 g:4 t:10 5:2 J:0 N:0 V:0 S:0 f:28 v:6 x:4 y:12 ,:12 $:0 &:6", 125},
};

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
  // No such disc has been looked at yet.
  // EA-004: the USA disc, from its program's certificate.
  std::vector<install::ExtraDisc> Extras() const override { return {{install::Console::Xbox, "textures", "ssxuniverse.tricky-xbox", true, {"EA-004"},
      {"Clothes, boots, heads and boards at twice the size", "Bump maps: folds and seams in clothes catch the light", "Gloss maps: boards, boots and helmets shine",
       "Smoother colours in menus, loading screens and the race display", "The courses' own textures stay the PS2's, as the Xbox's are no better", "Needs the USA disc of the Xbox version"}}, {std::nullopt, "PCSX2 texture pack by Bl4ckH4nd", common::KnownPackMod("tricky"), true, {}, {"About 4,000 of the game's textures at up to four times the size", "Riders, courses and menus look sharper", "Only looks change: the game plays the same", "Made by Bl4ckH4nd; download it from them first"}}}; }
  bool MakeExtra(const install::ExtraDisc&, install::ExtraContext& ctx) const override { return MakeXboxTextures(ctx); }

  // History (bump on any change to Unpack's output; installs rebuild automatically):
  //   1: every file on the disc as it is, the logos and a first launcher style.
  //   2-4: used by builds before the first commit, so installs made by them may say so.
  //   5: the logos' colours doubled, the full logo's shadow kept whole, and the riders' picture without its tip.
  //   6: the logos' colours a quarter brighter instead.
  //   7: a new launcher style, after the game's front end, with its title font.
  //   8: pictures of the riders and courses for SSX Online's lobby, from the loading screens' cards.
  //   9: the menus' sounds and music in the launcher style.
  //   10: the launcher style as XML, after the loading screens.
  //   11: its lower black strip higher, behind the whole Play button, and its riders further left.
  //   12: outlines of the fonts (vector_font.h), which the launcher style's letters are drawn from too.
  int ImporterVersion() const override { return 12; }

  bool Unpack(install::ImportContext& ctx) const override {
    if (!install::ExtractFiles(ctx, [](const vfs::IsoEntry&) { return true; })) return false;
    common::WriteVectorFonts(ctx.outputDir, kFonts);
    if (!ctx.artDir.empty()) {
      ExtractArt(ctx);
      ExtractCards(ctx);
    }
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
