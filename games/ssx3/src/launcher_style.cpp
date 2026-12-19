#include "launcher_style.h"

#include "ssx/core/log.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <format>
#include <vector>

namespace ssx::games::ssx3 {
namespace {

// Pictures from the menus' textures, DATA/UI/FE_1.SSH on the NTSC-U disc, as regions of its 256x256 sheets. Each is
// cut to what is visible in the region.
struct StylePicture {
  const char* shape;  // long name
  Rect region;
  const char* file;
};
constexpr StylePicture kPictures[] = {
    {"mountains1", Rect(0, 0, 256, 256), "mountain.tga"},
    {"FE three", Rect(0, 88, 256, 168), "three.tga"},
    {"Reward assets", Rect(0, 137, 202, 72), "corner.tga"},
    {"Reward assets", Rect(0, 224, 256, 32), "tail.tga"},
    {"Widget art", Rect(0, 92, 90, 82), "flake1.tga"},
    {"Widget art", Rect(106, 98, 62, 54), "flake2.tga"},
};

// The main menu's look, by eye from the running game: pale blue fading to white, the mountain standing in it, the big
// 3 and the orange frame, dark lettering, and a solid orange bar on the chosen line.
constexpr const char* kStyle = R"(# Made from the installed game. Format: ssx/launcher/style.h
name = SSX 3
accent = C24E00
accent_text = FFFFFF
text = 0A1C2A
text_dim = 0A1C2ACC
ink = 0E3248
bar = 24506EA8
bar_text = FFFFFF
bar_text_dim = FFFFFFD0
page = A3B3BFB8
panel = C6DBE9
menu_bar = 2B5A7AF4
menu_page = A3B7C5E0
focus_fill = B04700
focus_text = FFFFFF
roundness = 0
gradient = 0.42 74A7C9
gradient = 0.68 A8C8DD
gradient = 1.0 F4F9FC
picture = mountain.tga FFFFFFD8 20 -900 1130 990 bottom
picture = three.tga FFFFFF 285 -40 330 286
snow = flake1.tga 9 120 0.55
snow = flake2.tga 14 60 0.75
fill = DB5500 0 220 14 900 front
picture = corner.tga FFFFFF 0 -140 400 140 bottom front
picture = tail.tga FFFFFF 396 -74 640 74 bottom
)";

bool ReadDiscFile(install::ImportContext& ctx, const char* path, std::vector<u8>& bytes) {
  const vfs::IsoEntry* entry = ctx.image.Find(path);
  return entry && entry->size <= (16u << 20) && ctx.image.ReadFile(*entry, bytes);
}

bool Write(const std::string& dir, const char* name, std::string_view bytes) {
  return platform::WriteFile(platform::JoinPath(dir, name), bytes);
}

bool WritePicture(const std::string& dir, const char* name, const Image& image) {
  const std::vector<u8> tga = EncodeTga(image);
  return Write(dir, name, std::string_view(reinterpret_cast<const char*>(tga.data()), tga.size()));
}

}  // namespace

// The layout is tFontFile and tGlyph in the decomp's render/font.h (little endian): the number of glyphs at 0x0A, the
// offsets of the glyph table at 0x14 and of the sheet at 0x1C; 12 bytes a glyph; the sheet has a 16-byte header with
// its size at 4, then 4 bits a pixel, the left one in the low half, from clear to solid.
bool ReadStyleFont(std::span<const u8> sfn, Image& sheet, std::string& glyphLines) {
  const auto u16At = [&](size_t i) { return static_cast<u32>(sfn[i] | (sfn[i + 1] << 8)); };
  const auto u32At = [&](size_t i) { return u16At(i) | (u16At(i + 2) << 16); };
  if (sfn.size() < 0x20) return false;
  const u32 count = u16At(0x0A);
  const size_t table = u32At(0x14), shape = u32At(0x1C);
  if (count == 0 || count > 4096 || table > sfn.size() || sfn.size() - table < count * 12u || shape > sfn.size() ||
      sfn.size() - shape < 16) {
    return false;
  }
  const u32 width = u16At(shape + 4), height = u16At(shape + 6);
  if (width == 0 || height == 0 || width > 4096 || height > 4096 || sfn.size() - shape - 16 < static_cast<size_t>(width) * height / 2) {
    return false;
  }
  sheet.width = width;
  sheet.height = height;
  sheet.rgba.assign(static_cast<size_t>(width) * height * 4, 255);
  for (size_t i = 0; i < static_cast<size_t>(width) * height; ++i) {
    const u8 pair = i / 2 < sfn.size() - shape - 16 ? sfn[shape + 16 + i / 2] : 0;
    sheet.rgba[i * 4 + 3] = static_cast<u8>(((i & 1) ? pair >> 4 : pair & 15) * 17);
  }
  glyphLines.clear();
  for (u32 i = 0; i < count; ++i) {
    const size_t g = table + i * 12u;
    const u32 code = u16At(g), w = sfn[g + 2], h = sfn[g + 3], u = u16At(g + 4), v = u16At(g + 6);
    if (u + w > width || v + h > height) continue;
    glyphLines += std::format("glyph = {} {} {} {} {} {} {} {}\n", code, u, v, w, h, static_cast<int>(static_cast<i8>(sfn[g + 9])),
                              static_cast<int>(static_cast<i8>(sfn[g + 10])), static_cast<int>(static_cast<i8>(sfn[g + 8])));
  }
  return !glyphLines.empty();
}

void ExtractStyle(install::ImportContext& ctx) {
  std::vector<u8> bytes;
  std::vector<common::ShapeImage> shapes;
  std::string error;
  if (!ReadDiscFile(ctx, "DATA/UI/FE_1.SSH", bytes) || !common::ReadShapeFile(bytes, shapes, &error)) {
    log::Warn("SSX 3: no launcher style: DATA/UI/FE_1.SSH could not be read {}", error);
    return;
  }
  const std::string dir = platform::JoinPath(ctx.artDir, install::kArtStyleDir);
  if (!platform::CreateDirectories(dir)) return;
  for (const StylePicture& p : kPictures) {
    const common::ShapeImage* shape = common::FindShape(shapes, p.shape);
    const Rect box = shape ? VisibleBounds(shape->image, p.region) : Rect();
    if (box.Empty() || !WritePicture(dir, p.file, Crop(shape->image, static_cast<u32>(box.x), static_cast<u32>(box.y),
                                                       static_cast<u32>(box.w), static_cast<u32>(box.h)))) {
      log::Warn("SSX 3: launcher style: no {} from '{}'", p.file, p.shape);  // the style does without it
    }
  }

  std::string style = kStyle;
  Image sheet;
  std::string glyphs;
  if (ReadDiscFile(ctx, "DATA/FONTS/FEFONT.SFN", bytes) && ReadStyleFont(bytes, sheet, glyphs) && WritePicture(dir, "font.tga", sheet)) {
    // Its capitals are 18 pixels tall and stand 22 below the top of the line. Its letters are much wider than the
    // launcher's own, so they are drawn a little smaller and narrower to fit the same places.
    style += "font = font.tga 18 22 0.84 0.86\n" + glyphs;
  } else {
    log::Warn("SSX 3: launcher style: DATA/FONTS/FEFONT.SFN could not be read; it keeps the launcher's lettering");
  }
  if (!Write(dir, "style.cfg", style)) log::Warn("SSX 3: could not write the launcher style");
  else log::Info("SSX 3: made the launcher style");
}

}  // namespace ssx::games::ssx3
