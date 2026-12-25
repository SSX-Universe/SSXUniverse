#include "ssx/games/tricky/importer.h"

#include "ssx/core/image.h"
#include "ssx/core/log.h"
#include "ssx/games/common/art.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_font.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include "style_sounds.h"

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
  const char* out;  // in the art folder, or under the style's folder when `style`
  bool style;
  bool brighter;  // colours a quarter brighter (the logos look dull as they are, but doubled as the GS reads them too bright)
  bool clearFaint = false;  // nearly clear pixels made clear: the loading screens' sheet has a faint ground round its art
  u32 fadeRows = 0;         // rows at the bottom faded out: the map is cut off flat by the edge of its sheet
};
constexpr ArtSource kArt[] = {
    {"DATA/TEXTURES/LOADING.SSH", "loa2", Rect(0, 0, 256, 154), install::kArtLogoFull, false, true},
    {"DATA/TEXTURES/FE_1.SSH", "fe_2", Rect(0, 0, 104, 64), install::kArtLogoBasic, false, true},
    {"DATA/TEXTURES/LOADING.SSH", "loa1", Rect(0, 0, 180, 112), "globe.tga", true, false, true},
    {"DATA/TEXTURES/LOADING.SSH", "loa1", Rect(68, 188, 156, 68), "map.tga", true, false, true, 16},
    {"DATA/TEXTURES/LOADING.SSH", "loa1", Rect(216, 0, 40, 40), "spark.tga", true, false, true},
    {"DATA/TEXTURES/FE_1.SSH", "fe_1", Rect(0, 6, 256, 28), "topbar.tga", true, false},
    {"DATA/TEXTURES/FE_1.SSH", "fe_1", Rect(0, 203, 222, 19), "white.tga", true, false},
    {"DATA/TEXTURES/FE_1.SSH", "fe_1", Rect(0, 226, 236, 30), "gold2.tga", true, false},
};

// The menus' look: the game's front end, by eye from the running game. The scene behind its menus is dimmed nearly
// to black, its frame is grey metal with slots along the top, the chosen line is gold (as "Continue" is) and the rest
// white, in the bold italic title font; gold and white swooshes run along the frame, and the loading screens have a
// globe and a map of the world.
constexpr const char* kStyle = R"(# Made from the installed game. Format: ssx/launcher/style.h
name = SSX Tricky
accent = F2B90F
accent_text = 141414
text = FFFFFF
text_dim = E0E0E0B8
ink = FFFFFF
bar = 2E3036E8
bar_text = FFFFFF
bar_text_dim = FFFFFFB0
page = 1A1B20C0
panel = 3A3C43
menu_bar = 26282DF4
menu_page = 1C1D22E8
focus_fill = F2B90F
focus_text = 141414
roundness = 0.12
gradient = 0.0 111215
gradient = 0.55 1E2025
gradient = 1.0 2D2F36
picture = map.tga FFFFFF12 -1520 130 1440 612 right
picture = globe.tga FFFFFF2C -900 190 760 473 right
picture = white.tga FFFFFF70 380 -236 1300 96 bottom
picture = gold2.tga FFFFFFE8 380 -176 1540 154 bottom
picture = topbar.tga FFFFFFD0 0 0 480 52
picture = topbar.tga FFFFFFD0 480 0 480 52
picture = topbar.tga FFFFFFD0 960 0 480 52
picture = topbar.tga FFFFFFD0 1440 0 480 52
picture = spark.tga FFFFFFC8 -300 236 112 112 right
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
    if (art.brighter) BrightenColours(picture);
    if (art.clearFaint) {
      for (size_t i = 3; i < picture.rgba.size(); i += 4) {
        if (picture.rgba[i] < 48) picture.rgba[i] = 0;
      }
    }
    for (u32 r = 0; r < art.fadeRows && r < picture.height; ++r) {
      const u32 y = picture.height - 1 - r;
      for (u32 x = 0; x < picture.width; ++x) {
        u8& a = picture.rgba[(static_cast<size_t>(y) * picture.width + x) * 4 + 3];
        a = static_cast<u8>(a * r / art.fadeRows);
      }
    }
    const std::string path = platform::JoinPath(art.style ? styleDir : ctx.artDir, art.out);
    if (picture.Empty() || !WriteTga(path, picture)) {
      log::Warn("SSX Tricky: no {} from '{}' in {}", art.out, art.shape, art.file);
      styleComplete = styleComplete && !art.style;
    }
  }
  std::string style = kStyle + ExtractStyleSounds(ctx, styleDir);
  std::vector<u8> sfn;
  const vfs::IsoEntry* fontFile = ctx.image.Find("DATA/FONTS/TITLE.SFN");
  Image sheet;
  std::vector<common::EaGlyph> glyphs;
  if (fontFile && fontFile->size <= (1u << 20) && ctx.image.ReadFile(*fontFile, sfn) && common::ReadEaFont(sfn, sheet, glyphs)) {
    // The menus' bold italic, made four times as large so that it stays sharp in the launcher. Its capitals are 16
    // pixels tall and stand 19 below the top of the line (both times four).
    common::EnlargeFont(sheet, glyphs, 4);
    if (WriteTga(platform::JoinPath(styleDir, "font.tga"), sheet)) {
      style += "font = font.tga 64 76 0.92 0.92\n" + common::StyleGlyphLines(glyphs);
    }
  } else {
    log::Warn("SSX Tricky: launcher style: DATA/FONTS/TITLE.SFN could not be read; it keeps the launcher's lettering");
  }
  if (!styleComplete || !platform::WriteFile(platform::JoinPath(styleDir, "style.cfg"), style)) {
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

// The picture as wide as asked for, its rows as they are.
Image Widen(const Image& image, u32 width) {
  Image out{width, image.height, std::vector<u8>(static_cast<size_t>(width) * image.height * 4)};
  for (u32 x = 0; x < width; ++x) {
    const float at = std::max(0.0f, (static_cast<float>(x) + 0.5f) * static_cast<float>(image.width) / static_cast<float>(width) - 0.5f);
    const u32 left = static_cast<u32>(at), right = std::min(left + 1, image.width - 1);
    const float share = at - static_cast<float>(left);
    for (u32 y = 0; y < image.height; ++y) {
      const u8* const row = &image.rgba[static_cast<size_t>(y) * image.width * 4];
      for (u32 c = 0; c < 4; ++c) {
        const float value = static_cast<float>(row[left * 4 + c]) * (1.0f - share) + static_cast<float>(row[right * 4 + c]) * share;
        out.rgba[(static_cast<size_t>(y) * width + x) * 4 + c] = static_cast<u8>(std::lround(value));
      }
    }
  }
  return out;
}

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
  return Widen(card.image, kCardWidth);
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
  //   7: a new launcher style, after the game's front end, with its title font.
  //   8: pictures of the riders and courses for SSX Online's lobby, from the loading screens' cards.
  //   9: the menus' sounds and music in the launcher style.
  int ImporterVersion() const override { return 9; }

  bool Unpack(install::ImportContext& ctx) const override {
    if (!install::ExtractFiles(ctx, [](const vfs::IsoEntry&) { return true; })) return false;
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
