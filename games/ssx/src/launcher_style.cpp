#include "launcher_style.h"

#include "ssx/core/image.h"
#include "ssx/core/log.h"
#include "ssx/games/common/art.h"
#include "ssx/games/common/ea_font.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/ea_sound.h"
#include "ssx/games/common/style_sound.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::games::ssx {
namespace {

using common::PlacedPicture;
using common::ShapeImage;

// The front end's pictures, DATA/FEART/TRACK/BXFE3D.SSH on the NTSC-U disc: 138 shapes of 256x256 or smaller, most called
// "obj", so they are taken by their place in the file (read from a real disc).
constexpr const char* kFrontEnd = "DATA/FEART/TRACK/BXFE3D.SSH";
constexpr size_t kShapeCount = 138;
// The logo in two halves side by side, "SS" and "X", with the copyright line below from row 200.
constexpr size_t kLogoLeft = 0, kLogoRight = 88;
// The panel of character select, in two halves.
constexpr size_t kPanelLeft = 2, kPanelRight = 1;
// The panel along the bottom, chrome along its top from row 165 to 174: its rounded left end, and what goes on from there.
constexpr size_t kBarLeft = 73, kBar = 72;
constexpr u32 kBarTop = 165, kChromeRows = 10;
// The spheres behind the menus, one picture in four quarters.
constexpr size_t kBackdropTopLeft = 134, kBackdropTopRight = 133, kBackdropBottomLeft = 136, kBackdropBottomRight = 135;
// The courses' badges.
constexpr size_t kBadges[] = {112, 110, 113, 109, 111, 108, 106, 107};
constexpr u32 kBadgeSize = 128, kBadgeGap = 24;

// The menus as the game draws them, held against it running: the spheres, the blue panels edged with chrome (the one of
// character select behind the game's logo, the one with the help along the bottom), yellow for what is chosen.
constexpr const char* kStyle = R"(<?xml version="1.0" encoding="UTF-8"?>
<!-- Made from the installed game. Format: docs/launcher-styles.md -->
<style name="SSX">
  <color name="accent" value="F7C51E"/>
  <color name="accent-text" value="0C0C2A"/>
  <color name="text" value="FFFFFF"/>
  <color name="text-dim" value="D4D8F0C8"/>
  <color name="main-text" value="FFFFFF"/>
  <color name="main-text-dim" value="E4E8FAE0"/>
  <color name="main-accent" value="F7C51E"/>
  <color name="ink" value="C4CCF4"/>
  <color name="bar" value="0C0C3AD0"/>
  <color name="bar-text" value="FFFFFF"/>
  <color name="bar-text-dim" value="D4D8F0D0"/>
  <color name="page" value="0A0A30D0"/>
  <color name="panel" value="181C58"/>
  <color name="menu-bar" value="0A0A32F0"/>
  <color name="menu-page" value="12124AE4"/>
  <color name="focus-fill" value="F7C51E"/>
  <color name="focus-text" value="0C0C2A"/>
  <shape roundness="1.4"/>
  <background>
    <stop at="0" color="0A0820"/>
    <picture file="backdrop.tga" color="FFFFFF" x="0" y="-110" width="fill" height="1300"/>
    <picture file="panel.tga" color="FFFFFF" x="-1256" y="150" width="1240" height="620" from="right"/>
    <picture file="bar_end.tga" color="FFFFFF" x="330" y="-216" width="640" height="228" from="bottom"/>
    <picture file="bar.tga" color="FFFFFF" x="970" y="-216" width="fill" height="228" from="bottom"/>
    <picture file="badges.tga" color="FFFFFFE0" x="-1024" y="-158" width="552" height="59" from="right bottom"/>
    <picture file="edge.tga" color="FFFFFF" x="372" y="0" width="14" height="fill" front="yes"/>
  </background>
)";

bool ReadDiscFile(install::ImportContext& ctx, const char* path, std::vector<u8>& bytes) {
  const vfs::IsoEntry* entry = ctx.image.Find(path);
  return entry && entry->size <= (16u << 20) && ctx.image.ReadFile(*entry, bytes);
}

bool WriteTga(const std::string& path, const Image& image) {
  if (image.Empty()) return false;
  const std::vector<u8> tga = EncodeTga(image);
  return platform::WriteFile(path, std::string_view(reinterpret_cast<const char*>(tga.data()), tga.size()));
}

// A shape's picture as bright as it is meant to be: colours and alpha both stop at 128, the console's full.
Image Picture(const std::vector<ShapeImage>& shapes, size_t index) {
  Image image = shapes[index].image;
  if (shapes[index].storedAlpha) common::WidenStoredAlpha(image);
  for (size_t i = 0; i < image.rgba.size(); i += 4) {
    for (size_t c = 0; c < 3; ++c) image.rgba[i + c] = static_cast<u8>(std::min(255, image.rgba[i + c] * 2));
  }
  return image;
}

// The pictures side by side from left to right.
Image SideBySide(const Image& left, const Image& right) {
  const PlacedPicture both[] = {{&left, 0, 0}, {&right, static_cast<int>(left.width), 0}};
  return common::JoinPictures(both);
}

// The bottom panel's chrome turned upright, its top to the left.
Image UprightChrome(const Image& bar) {
  if (bar.width == 0 || bar.height < kBarTop + kChromeRows) return {};
  Image out{kChromeRows, 1, {}};
  for (u32 y = kBarTop; y < kBarTop + kChromeRows; ++y) {
    const u8* pixel = &bar.rgba[(static_cast<size_t>(y) * bar.width + bar.width / 2) * 4];
    out.rgba.insert(out.rgba.end(), pixel, pixel + 4);
  }
  return out;
}

bool WriteStylePictures(const std::vector<ShapeImage>& shapes, const std::string& dir) {
  const auto write = [&](const char* name, const Image& image) { return WriteTga(platform::JoinPath(dir, name), image); };
  const Image topLeft = Picture(shapes, kBackdropTopLeft), topRight = Picture(shapes, kBackdropTopRight);
  const Image bottomLeft = Picture(shapes, kBackdropBottomLeft), bottomRight = Picture(shapes, kBackdropBottomRight);
  const int w = static_cast<int>(topLeft.width), h = static_cast<int>(topLeft.height);
  const PlacedPicture quarters[] = {{&topLeft, 0, 0}, {&topRight, w, 0}, {&bottomLeft, 0, h}, {&bottomRight, w, h}};
  Image backdrop = common::JoinPictures(quarters);
  common::MakeOpaque(backdrop);
  bool all = write("backdrop.tga", backdrop);
  all = write("panel.tga", SideBySide(Picture(shapes, kPanelLeft), Picture(shapes, kPanelRight))) && all;

  const Image bar = Picture(shapes, kBar), end = Picture(shapes, kBarLeft);
  all = write("bar_end.tga", Crop(end, 0, kBarTop, end.width, end.height - kBarTop)) && all;
  // Only a narrow piece from the middle, which is all alike, to be drawn as wide as the screen needs.
  all = write("bar.tga", Crop(bar, bar.width / 2, kBarTop, 4, bar.height - kBarTop)) && all;
  all = write("edge.tga", UprightChrome(bar)) && all;

  std::vector<Image> badges;
  badges.reserve(std::size(kBadges));
  std::vector<PlacedPicture> row;
  for (size_t i = 0; i < std::size(kBadges); ++i) {
    row.push_back({&badges.emplace_back(Picture(shapes, kBadges[i])), static_cast<int>(i * (kBadgeSize + kBadgeGap)), 0});
  }
  return write("badges.tga", common::JoinPictures(row)) && all;
}

// The menus' song, found by watching what the game reads of it on the NTSC-U disc (data/config/music.inf, "Menu"): it is in
// pieces of 4.35 seconds, of which the menus go round the sixth to the thirteenth.
constexpr size_t kMusicPieceAtMost = 210000;
constexpr int kFirstPiece = 5, kPieces = 8;

bool WriteMusic(install::ImportContext& ctx, const std::string& dir) {
  std::vector<u8> bytes;
  if (!common::ReadArchived(ctx.image, "DATA/AUDIO/MUSIC.BIG", "data/audio/zlhb.mus", 0, kMusicPieceAtMost * (kFirstPiece + kPieces), bytes)) return false;
  common::EaSound skipped, song;
  size_t at = 0;
  for (int i = 0; i < kFirstPiece + kPieces; ++i) {
    if (ctx.cancel || !common::ReadEaStream(bytes, at, i < kFirstPiece ? skipped : song)) return false;
  }
  return common::WriteWav(platform::JoinPath(dir, "music.wav"), song);
}

// The front end's sound (cBXAudio::PlayListMove and PlayFrontEndSelect in the decomp's sound/bxaudio.cpp: it has the same one
// for moving in a list, choosing and going back; 0x20 is the screen's that slides in, not a button's) and its music, about as
// loud next to each other as in the game and as the other games' styles, as lines for the style.
struct MenuSound {
  u32 index;  // in zbxfe.bnk
  const char* file;
  std::vector<const char*> cues;
};

std::string Sounds(install::ImportContext& ctx, const std::string& dir) {
  std::string lines;
  std::vector<u8> bank;
  if (common::ReadArchived(ctx.image, "DATA/AUDIO/AUDIO.BIG", "data/audio/zbxfe.bnk", 0, 4u << 20, bank)) {
    for (const MenuSound& m : {MenuSound{0x14, "move.wav", {"move", "change", "accept", "back"}}}) {
      common::EaSound sound;
      if (!common::ReadEaBankSound(bank, m.index, sound) || !common::WriteWav(platform::JoinPath(dir, m.file), sound)) continue;
      for (const char* cue : m.cues) lines += std::format("  <sound for=\"{}\" file=\"{}\" gain=\"{:.2f}\"/>\n", cue, m.file, sound.volume * 0.6f);
    }
  }
  if (lines.empty()) log::Warn("SSX: launcher style: no menu sounds");
  if (WriteMusic(ctx, dir)) lines += "  <music file=\"music.wav\" gain=\"0.8\"/>\n";
  else log::Warn("SSX: launcher style: no menu music");
  return lines;
}

// The menus' letters, made four times as large so that they stay sharp in the launcher.
std::string Letters(install::ImportContext& ctx, const std::string& dir) {
  std::vector<u8> sfn;
  Image sheet;
  std::vector<common::EaGlyph> glyphs;
  if (!ReadDiscFile(ctx, "DATA/FONTS/FEHEMI.SFN", sfn) || !common::ReadEaFont(sfn, sheet, glyphs)) {
    log::Warn("SSX: launcher style: DATA/FONTS/FEHEMI.SFN could not be read; it keeps the launcher's lettering");
    return {};
  }
  std::vector<u8> outlines;
  (void)platform::ReadFile(platform::JoinPath(ctx.outputDir, "DATA/FONTS/FEHEMI.TTF"), outlines);  // made before this
  common::EnlargeFont(sheet, glyphs, 4, true, outlines);
  const auto capital = std::ranges::find(glyphs, u32{'H'}, &common::EaGlyph::code);
  if (capital == glyphs.end() || !WriteTga(platform::JoinPath(dir, "font.tga"), sheet)) return {};
  return std::format("  <font file=\"font.tga\" cap-height=\"{}\" baseline=\"{}\" size=\"0.92\" width=\"1.04\">\n", capital->h,
                     capital->yOffset + static_cast<int>(capital->h)) +
         common::StyleGlyphLines(glyphs) + "  </font>\n";
}

}  // namespace

void MakeLauncherArt(install::ImportContext& ctx) {
  std::vector<u8> bytes;
  std::vector<ShapeImage> shapes;
  std::string error;
  if (!ReadDiscFile(ctx, kFrontEnd, bytes) || !common::ReadShapeFile(bytes, shapes, &error) || shapes.size() != kShapeCount) {
    log::Warn("SSX: {} could not be read {}; the launcher will show text instead of logos", kFrontEnd, error);
    return;
  }
  const Image whole = SideBySide(Picture(shapes, kLogoLeft), Picture(shapes, kLogoRight));
  const Image logo = common::CropVisible(whole, Rect(0, 0, static_cast<float>(whole.width), 196));
  for (const char* file : {install::kArtLogoFull, install::kArtLogoBasic}) {
    if (!WriteTga(platform::JoinPath(ctx.artDir, file), logo)) log::Warn("SSX: could not write {}", file);
  }

  const std::string dir = platform::JoinPath(ctx.artDir, install::kArtStyleDir);
  if (!platform::CreateDirectories(dir) || !WriteStylePictures(shapes, dir)) {
    log::Warn("SSX: could not make the launcher style's pictures");
    return;
  }
  const std::string style = kStyle + Sounds(ctx, dir) + Letters(ctx, dir) + "</style>\n";
  if (!platform::WriteFile(platform::JoinPath(dir, "style.xml"), style)) {
    log::Warn("SSX: could not write the launcher style");
    return;
  }
  log::Info("SSX: made the logos and the launcher style");
}

}  // namespace ssx::games::ssx
