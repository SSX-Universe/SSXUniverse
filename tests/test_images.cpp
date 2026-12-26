// Images: core TGA helpers, the EA shape decoder, SSX 3 logo extraction and canvas images.
// Everything here is synthetic; no game data.
#include "iso_builder.h"
#include "ssx/core/image.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_font.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/ssx3/importer.h"
#include "ssx/games/tricky/importer.h"
#include "ssx/platform/filesystem.h"
#include "ssx/render/canvas.h"
#include "ssx/rhi/device.h"
#include "test_framework.h"

#include <filesystem>
#include <format>
#include <fstream>
#include <random>

using namespace ssx;
using namespace ssx::test;
using games::common::FindShape;
using games::common::ReadShapeFile;
using games::common::ShapeImage;

namespace {

Image Solid(u32 w, u32 h, u8 r, u8 g, u8 b, u8 a) {
  Image img;
  img.width = w;
  img.height = h;
  img.rgba.resize(static_cast<size_t>(w) * h * 4);
  for (size_t i = 0; i < img.rgba.size(); i += 4) {
    img.rgba[i] = r;
    img.rgba[i + 1] = g;
    img.rgba[i + 2] = b;
    img.rgba[i + 3] = a;
  }
  return img;
}

// --- A tiny PS2 SHPS writer ---------------------------------------------------
struct TestRecord {
  u8 type;
  u16 width;
  u16 height;
  u16 flags;
  std::vector<u8> data;
};
struct TestShape {
  std::string shortName;  // 4 chars
  std::vector<TestRecord> records;
  std::string longName;
};

void Put32(std::vector<u8>& v, u32 x) {
  for (int i = 0; i < 4; ++i) v.push_back(static_cast<u8>(x >> (8 * i)));
}
void Put16(std::vector<u8>& v, u16 x) {
  v.push_back(static_cast<u8>(x));
  v.push_back(static_cast<u8>(x >> 8));
}
void Align16(std::vector<u8>& v) {
  while (v.size() % 16) v.push_back(0);
}

std::vector<u8> BuildShps(const std::vector<TestShape>& shapes) {
  std::vector<u8> out = {'S', 'H', 'P', 'S'};
  Put32(out, 0);  // total size, patched below
  Put32(out, static_cast<u32>(shapes.size()));
  for (char c : std::string("G355")) out.push_back(static_cast<u8>(c));
  const size_t dir = out.size();
  for (size_t i = 0; i < shapes.size(); ++i) {
    for (char c : shapes[i].shortName) out.push_back(static_cast<u8>(c));
    Put32(out, 0);  // offset, patched below
  }
  for (char c : std::string("Buy ERTS")) out.push_back(static_cast<u8>(c));
  Align16(out);
  for (size_t i = 0; i < shapes.size(); ++i) {
    const u32 offset = static_cast<u32>(out.size());
    for (int b = 0; b < 4; ++b) out[dir + i * 8 + 4 + b] = static_cast<u8>(offset >> (8 * b));
    for (size_t r = 0; r < shapes[i].records.size(); ++r) {
      const TestRecord& rec = shapes[i].records[r];
      const bool last = r + 1 == shapes[i].records.size() && shapes[i].longName.empty();
      const u32 size = last ? 0u : static_cast<u32>(16 + ((rec.data.size() + 15) & ~size_t(15)));
      out.push_back(rec.type);
      out.push_back(static_cast<u8>(size));
      out.push_back(static_cast<u8>(size >> 8));
      out.push_back(static_cast<u8>(size >> 16));
      Put16(out, rec.width);
      Put16(out, rec.height);
      Put16(out, 0);
      Put16(out, 0);
      Put16(out, rec.flags);
      Put16(out, 0);
      out.insert(out.end(), rec.data.begin(), rec.data.end());
      Align16(out);
    }
    if (!shapes[i].longName.empty()) {
      out.push_back(112);  // long name
      out.push_back(0);
      out.push_back(0);
      out.push_back(0);
      for (char c : shapes[i].longName) out.push_back(static_cast<u8>(c));
      out.push_back(0);
      Align16(out);
    }
  }
  for (int b = 0; b < 4; ++b) out[4 + b] = static_cast<u8>(out.size() >> (8 * b));
  return out;
}

u32 PaletteSwap(u32 p) { return (p & 0xE7) | ((p & 0x08) << 1) | ((p & 0x10) >> 1); }

// 256-entry RGBA palette where entry i = (i, 255 - i, i / 2, 0x80), stored swizzled if asked.
TestRecord Palette(bool swizzled) {
  TestRecord r{33, 256, 1, static_cast<u16>(swizzled ? 0x2000 : 0), std::vector<u8>(1024)};
  for (u32 i = 0; i < 256; ++i) {
    const u32 colour = swizzled ? PaletteSwap(i) : i;  // the PS2 order swaps blocks 8-15 / 16-23
    r.data[i * 4] = static_cast<u8>(colour);
    r.data[i * 4 + 1] = static_cast<u8>(255 - colour);
    r.data[i * 4 + 2] = static_cast<u8>(colour / 2);
    r.data[i * 4 + 3] = 0x80;
  }
  return r;
}

const u8* Pixel(const Image& img, u32 x, u32 y) { return img.rgba.data() + (static_cast<size_t>(y) * img.width + x) * 4; }

struct TempDir {
  std::filesystem::path path;
  TempDir() {
    std::random_device rd;
    path = std::filesystem::temp_directory_path() / ("ssx_universe_test_" + std::to_string(rd()));
    std::filesystem::create_directories(path);
  }
  ~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
  std::string Str(const std::string& rel) const { return (path / rel).string(); }
};

void WriteBytes(const std::string& path, const std::vector<u8>& bytes) {
  std::ofstream f(path, std::ios::binary);
  f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

}  // namespace

// --- core/image ------------------------------------------------------------------
SSX_TEST(TgaRoundTripsAndCropFindsVisiblePixels) {
  Image img = Solid(8, 6, 10, 20, 30, 0);
  for (u32 y = 2; y < 4; ++y) {
    for (u32 x = 3; x < 6; ++x) {
      u8* p = img.rgba.data() + (y * 8 + x) * 4;
      p[0] = 200;
      p[3] = 255;
    }
  }
  Image back;
  CHECK(DecodeTga(EncodeTga(img), back));
  CHECK(back.width == 8 && back.height == 6 && back.rgba == img.rgba);

  const Rect bounds = VisibleBounds(img, Rect(0, 0, 8, 6));
  CHECK(bounds == Rect(3, 2, 3, 2));
  CHECK(VisibleBounds(img, Rect(0, 0, 3, 6)).Empty());  // nothing visible in that region
  const Image cropped = Crop(img, 3, 2, 3, 2);
  CHECK(cropped.width == 3 && cropped.height == 2 && Pixel(cropped, 0, 0)[0] == 200);
  CHECK(!DecodeTga(std::vector<u8>(10, 0), back));
}

// --- EA shapes -------------------------------------------------------------------
SSX_TEST(ShapeDecodesEightBitWithSwizzledPaletteAndPs2Alpha) {
  TestShape s{"ssxt", {{2, 4, 2, 0, {0, 1, 8, 16, 24, 31, 255, 7}}, Palette(true)}, "ssxtext"};
  std::vector<ShapeImage> shapes;
  std::string error;
  CHECK(ReadShapeFile(BuildShps({s}), shapes, &error));
  CHECK_EQ(shapes.size(), 1u);
  const ShapeImage* shape = FindShape(shapes, "ssxtext");
  CHECK(shape != nullptr && shape == FindShape(shapes, "ssxt"));
  if (!shape) return;
  CHECK(shape->error.empty());
  CHECK(shape->image.width == 4 && shape->image.height == 2);
  // Index 8 must resolve to colour 8 even though the PS2 stores it in another slot.
  const u32 indices[8] = {0, 1, 8, 16, 24, 31, 255, 7};
  for (u32 i = 0; i < 8; ++i) {
    const u8* p = Pixel(shape->image, i % 4, i / 4);
    CHECK_EQ(p[0], static_cast<u8>(indices[i]));
    CHECK_EQ(p[1], static_cast<u8>(255 - indices[i]));
    CHECK_EQ(p[3], 255);  // PS2 alpha 0x80 widened to 255
  }
}

SSX_TEST(ShapeDecodesFourBitAndFullColour) {
  TestRecord pal = Palette(false);
  TestShape four{"four", {{1, 4, 1, 0, {0x21, 0x43}}, pal}, ""};  // pixels 1,2,3,4 (low nibble first)
  TestShape full{"full", {{5, 2, 1, 0, {1, 2, 3, 200, 4, 5, 6, 255}}}, ""};
  std::vector<ShapeImage> shapes;
  CHECK(ReadShapeFile(BuildShps({four, full}), shapes));
  CHECK_EQ(shapes.size(), 2u);
  const ShapeImage* f4 = FindShape(shapes, "four");
  CHECK(f4 && f4->image.width == 4);
  if (f4 && !f4->image.Empty()) {
    for (u32 x = 0; x < 4; ++x) CHECK_EQ(Pixel(f4->image, x, 0)[0], static_cast<u8>(x + 1));
  }
  const ShapeImage* f5 = FindShape(shapes, "full");
  CHECK(f5 && f5->image.width == 2);
  if (f5 && !f5->image.Empty()) {
    CHECK_EQ(Pixel(f5->image, 0, 0)[3], 200);  // full colour keeps its alpha as stored
    CHECK_EQ(Pixel(f5->image, 1, 0)[2], 6);
  }
}

SSX_TEST(ShapeReaderRejectsJunkAndReportsUnsupportedShapes) {
  std::vector<ShapeImage> shapes;
  std::string error;
  CHECK(!ReadShapeFile(std::vector<u8>(64, 0), shapes, &error));
  CHECK(!error.empty());

  TestShape compressed{"comp", {{130, 4, 4, 0, {0x10, 0xFB, 0, 0}}, Palette(false)}, ""};
  CHECK(ReadShapeFile(BuildShps({compressed}), shapes));
  CHECK_EQ(shapes.size(), 1u);
  CHECK(shapes[0].image.Empty());
  CHECK(!shapes[0].error.empty());
}

// --- SSX 3 logo extraction -------------------------------------------------------
SSX_TEST(Ssx3ImporterExtractsBothLogosFromTheFrontEndShapes) {
  // "ssxt": visible block at (5,3)-(24,12). "FE t": visible block at (10,6)-(29,15), plus
  // pixels far outside the basic logo's search region that must not be included.
  std::vector<u8> full(64 * 64, 0), basic(256 * 256, 0);
  for (u32 y = 3; y < 13; ++y) for (u32 x = 5; x < 25; ++x) full[y * 64 + x] = 1;
  for (u32 y = 6; y < 16; ++y) for (u32 x = 10; x < 30; ++x) basic[y * 256 + x] = 1;
  for (u32 y = 150; y < 200; ++y) for (u32 x = 0; x < 120; ++x) basic[y * 256 + x] = 1;  // the big "3"
  TestRecord pal = Palette(false);
  pal.data[3] = 0;  // index 0 transparent
  const std::vector<u8> shps = BuildShps({{"ssxt", {{2, 64, 64, 0, full}, pal}, "ssxtext"},
                                          {"FE t", {{2, 256, 256, 0, basic}, pal}, "FE three"}});

  TempDir dir;
  WriteBytes(dir.Str("ssx3.iso"), BuildIso("SSX3", {{"", "SYSTEM.CNF", Bytes("BOOT2 = cdrom0:\\SLUS_207.72;1\n")},
                                                    {"DATA/UI", "FE_1.SSH", shps}}));
  vfs::IsoImage image;
  CHECK(image.Open(dir.Str("ssx3.iso")));
  std::filesystem::create_directories(dir.path / "files");
  std::filesystem::create_directories(dir.path / "art");
  std::atomic<bool> cancel{false};
  install::ImportContext ctx{image, dir.Str("files"), cancel, {}, {}, dir.Str("art")};
  CHECK(games::ssx3::Importer().Unpack(ctx));
  CHECK(platform::PathExists(dir.Str("files/DATA/UI/FE_1.SSH")));

  Image logo;
  std::vector<u8> bytes;
  CHECK(platform::ReadFile(dir.Str(std::string("art/") + install::kArtLogoFull), bytes) && DecodeTga(bytes, logo));
  CHECK(logo.width == 20 + 4 && logo.height == 10 + 4);  // visible pixels plus a 2-pixel margin
  CHECK(platform::ReadFile(dir.Str(std::string("art/") + install::kArtLogoBasic), bytes) && DecodeTga(bytes, logo));
  CHECK(logo.width == 20 + 4 && logo.height == 10 + 4);  // the "3" below is outside the search region
}

SSX_TEST(Ssx3ImporterStillInstallsWhenTheLogosAreMissing) {
  TempDir dir;
  WriteBytes(dir.Str("ssx3.iso"), BuildIso("SSX3", {{"", "SYSTEM.CNF", Bytes("BOOT2 = cdrom0:\\SLUS_207.72;1\n")}}));
  vfs::IsoImage image;
  CHECK(image.Open(dir.Str("ssx3.iso")));
  std::filesystem::create_directories(dir.path / "files");
  std::filesystem::create_directories(dir.path / "art");
  std::atomic<bool> cancel{false};
  install::ImportContext ctx{image, dir.Str("files"), cancel, {}, {}, dir.Str("art")};
  CHECK(games::ssx3::Importer().Unpack(ctx));
  CHECK(!platform::PathExists(dir.Str(std::string("art/") + install::kArtLogoFull)));
}

// --- EA BIG archives ---------------------------------------------------------------
namespace {

// A BIGF archive: "BIGF", size (LE), count and header size (BE), then offset/size (BE) and a
// NUL-terminated name per member, then the members' data.
std::vector<u8> BuildBig(const std::vector<std::pair<std::string, std::vector<u8>>>& members) {
  auto be32 = [](std::vector<u8>& v, size_t at, u32 x) {
    for (int i = 0; i < 4; ++i) v[at + i] = static_cast<u8>(x >> (24 - 8 * i));
  };
  size_t header = 16;
  for (const auto& [name, data] : members) header += 8 + name.size() + 1;
  std::vector<u8> out(header, 0);
  out[0] = 'B'; out[1] = 'I'; out[2] = 'G'; out[3] = 'F';
  be32(out, 8, static_cast<u32>(members.size()));
  be32(out, 12, static_cast<u32>(header));
  size_t at = 16;
  for (const auto& [name, data] : members) {
    be32(out, at, static_cast<u32>(out.size()));
    be32(out, at + 4, static_cast<u32>(data.size()));
    at += 8;
    for (size_t i = 0; i < name.size(); ++i) out[at + i] = static_cast<u8>(name[i]);
    at += name.size() + 1;
    out.insert(out.end(), data.begin(), data.end());
  }
  const u32 size = static_cast<u32>(out.size());
  for (int i = 0; i < 4; ++i) out[4 + i] = static_cast<u8>(size >> (8 * i));
  return out;
}

// A one-shape file holding a w x h picture of a single colour index.
std::vector<u8> OnePictureShps(u16 w, u16 h) {
  return BuildShps({{"pict", {{2, w, h, 0, std::vector<u8>(static_cast<size_t>(w) * h, 1)}, Palette(false)}, ""}});
}

}  // namespace

// EA fonts enlarged for a launcher style: each letter from its own box only, scaled with its place and spacing.
SSX_TEST(EaFontEnlargesEachLetterFromItsOwnBox) {
  using games::common::EaGlyph;
  // Two 2x2 letters side by side on a 4x2 sheet: the left one solid, the right one clear.
  Image sheet;
  sheet.width = 4;
  sheet.height = 2;
  sheet.rgba.assign(4 * 2 * 4, 255);
  for (u32 y = 0; y < 2; ++y) {
    for (u32 x = 2; x < 4; ++x) sheet.rgba[(y * 4 + x) * 4 + 3] = 0;
  }
  std::vector<EaGlyph> glyphs = {{'A', 0, 0, 2, 2, 1, -2, 3}, {'B', 2, 0, 2, 2, 0, 0, 2}};
  games::common::EnlargeFont(sheet, glyphs, 4);
  CHECK(glyphs[0].w == 8 && glyphs[0].h == 8 && glyphs[0].xOffset == 4 && glyphs[0].yOffset == -8 && glyphs[0].advance == 12);
  CHECK(glyphs[0].x + glyphs[0].w <= sheet.width && glyphs[0].y + glyphs[0].h <= sheet.height);
  const auto alpha = [&](u32 x, u32 y) { return sheet.rgba[(static_cast<size_t>(y) * sheet.width + x) * 4 + 3]; };
  CHECK_EQ(alpha(glyphs[0].x + 4, glyphs[0].y + 4), 255);  // the middle of the solid letter stays solid
  for (u32 y = 0; y < glyphs[1].h; ++y) {
    for (u32 x = 0; x < glyphs[1].w; ++x) CHECK_EQ(alpha(glyphs[1].x + x, glyphs[1].y + y), 0);  // nothing bleeds over
  }
  CHECK_EQ(games::common::StyleGlyphLines(std::span(glyphs).first(1)),
           std::format("    <glyph code=\"65\" x=\"{}\" y=\"{}\" w=\"8\" h=\"8\" dx=\"4\" dy=\"-8\" advance=\"12\"/>\n", glyphs[0].x, glyphs[0].y));
}

// Fonts before version 200 have their letters in 11 bytes each instead of 12.
SSX_TEST(EaFontsOfBothKindsAreRead) {
  for (const u32 version : {101u, 200u}) {
    const u8 stride = version < 200 ? 11 : 12;
    std::vector<u8> d(0x20, 0);
    d[0x08] = static_cast<u8>(version);
    d[0x0A] = 2;
    d[0x14] = 0x20;
    d[0x1C] = static_cast<u8>(0x20 + stride * 2);
    for (const u8 code : {u8{'A'}, u8{'B'}}) {
      const u8 x = code == 'A' ? 0 : 2;
      const u8 glyph[] = {code, 0, 2, 2, x, 0, 0, 0, 3, 1, 0xFE, 0};
      d.insert(d.end(), glyph, glyph + stride);
    }
    const u8 sheet[] = {1, 0, 0, 0, 4, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0x00, 0xFF, 0x00};
    d.insert(d.end(), std::begin(sheet), std::end(sheet));
    Image image;
    std::vector<games::common::EaGlyph> glyphs;
    CHECK(games::common::ReadEaFont(d, image, glyphs));
    CHECK_EQ(glyphs.size(), size_t{2});
    if (glyphs.size() != 2) return;
    CHECK(glyphs[1].code == 'B' && glyphs[1].x == 2 && glyphs[1].w == 2 && glyphs[1].h == 2 && glyphs[1].advance == 3);
    CHECK(glyphs[1].xOffset == 1 && glyphs[1].yOffset == -2);
    for (size_t n = 0; n < d.size(); ++n) (void)games::common::ReadEaFont(std::span(d).first(n), image, glyphs);
  }
}

SSX_TEST(BigArchiveListsMembersAndFindsThemIgnoringCase) {
  const std::vector<u8> big = BuildBig({{"zoe_flat.ssh", Bytes("zoe")}, {"DATA\\ARA1.ssh", Bytes("course")}});
  std::vector<games::common::BigMember> members;
  CHECK(games::common::ReadBigArchive(big, members));
  CHECK_EQ(members.size(), 2u);
  const games::common::BigMember* zoe = games::common::FindBigMember(members, "ZOE_FLAT.SSH");
  CHECK(zoe != nullptr);
  if (zoe) {
    const auto data = games::common::BigMemberData(big, *zoe);
    CHECK(std::string(data.begin(), data.end()) == "zoe");
    CHECK(!zoe->compressed);
  }
  CHECK(games::common::FindBigMember(members, "data/ara1.ssh") != nullptr);  // either separator

  std::string error;
  CHECK(!games::common::ReadBigArchive(Bytes("not an archive at all"), members, &error));
  CHECK(!error.empty());
  std::vector<u8> truncated = big;
  truncated.resize(20);
  CHECK(!games::common::ReadBigArchive(truncated, members, &error));
}

SSX_TEST(Ssx3ImporterExtractsCharacterAndCoursePictures) {
  const std::vector<u8> characters = BuildBig({{"zoe_flat.ssh", OnePictureShps(32, 16)},
                                               {"zoe_small_flat.ssh", OnePictureShps(8, 8)},
                                               {"mac_flat.ssh", Bytes("not a shape file")}});
  // A picture with the console's alpha as it is: 128 opaque, and less where it shines (its metal record, 105, says so).
  const std::vector<u8> shiny = BuildShps(
      {{"pict", {{2, 2, 1, 0, {0, 1}}, {33, 2, 1, 0, {10, 20, 30, 128, 40, 50, 60, 120}}, {105, 0, 0, 0, {}}}, ""}});
  const std::vector<u8> courses = BuildBig({{"ARA1.ssh", OnePictureShps(16, 16)}, {"ERA5.ssh", shiny}});
  // A 512x512 sheet of 100x128 head shots; Far East Myth's is the top-left cell.
  std::vector<u8> sheet(512u * 512u, 0);
  for (int y = 0; y < 128; ++y)
    for (int x = 0; x < 100; ++x) sheet[static_cast<size_t>(y) * 512 + x] = 1;
  const std::vector<u8> headShots = BuildShps({{"Char", {{2, 512, 512, 0, sheet}, Palette(false)}, "CharsOnline01"}});
  TempDir dir;
  WriteBytes(dir.Str("ssx3.iso"), BuildIso("SSX3", {{"", "SYSTEM.CNF", Bytes("BOOT2 = cdrom0:\\SLUS_207.72;1\n")},
                                                    {"DATA/UI", "CHARPIC.BIG", characters},
                                                    {"DATA/UI", "COURSPIC.BIG", courses},
                                                    {"DATA/UI", "FE_1.SSH", headShots}}));
  vfs::IsoImage image;
  CHECK(image.Open(dir.Str("ssx3.iso")));
  std::filesystem::create_directories(dir.path / "files");
  std::filesystem::create_directories(dir.path / "art");
  std::atomic<bool> cancel{false};
  install::ImportContext ctx{image, dir.Str("files"), cancel, {}, {}, dir.Str("art")};
  CHECK(games::ssx3::Importer().Unpack(ctx));  // a broken picture never fails the install

  Image picture;
  std::vector<u8> bytes;
  CHECK(platform::ReadFile(dir.Str("art/characters/zoe.tga"), bytes) && DecodeTga(bytes, picture));
  CHECK(picture.width == 32 && picture.height == 16);  // the large one, not the small
  CHECK(!platform::PathExists(dir.Str("art/characters/mac.tga")));
  CHECK(platform::ReadFile(dir.Str("art/characters/myth.tga"), bytes) && DecodeTga(bytes, picture));
  CHECK(picture.width == 100 && picture.height == 128);  // one cell of the head-shot sheet
  CHECK(!platform::PathExists(dir.Str("art/characters/legend.tga")));  // its sheet is not on this disc
  CHECK(platform::ReadFile(dir.Str("art/courses/ARA1.tga"), bytes) && DecodeTga(bytes, picture));
  CHECK(picture.width == 16 && picture.height == 16);
  CHECK(platform::ReadFile(dir.Str("art/courses/ERA5.tga"), bytes) && DecodeTga(bytes, picture));
  CHECK(picture.rgba == std::vector<u8>({10, 20, 30, 255, 40, 50, 60, 255}));  // all of it opaque
}

// The same members in the older kind of archive: C0 FB, 16-bit header size and count, 24-bit places (big-endian).
std::vector<u8> BuildC0fb(const std::vector<std::pair<std::string, std::vector<u8>>>& members) {
  size_t header = 6;
  for (const auto& [name, data] : members) header += 6 + name.size() + 1;
  std::vector<u8> out = {0xC0, 0xFB, static_cast<u8>(header >> 8), static_cast<u8>(header), 0, static_cast<u8>(members.size())};
  size_t place = header;
  for (const auto& [name, data] : members) {
    for (const size_t v : {place, data.size()}) {
      for (int shift = 16; shift >= 0; shift -= 8) out.push_back(static_cast<u8>(v >> shift));
    }
    out.insert(out.end(), name.begin(), name.end());
    out.push_back(0);
    place += data.size();
  }
  for (const auto& [name, data] : members) out.insert(out.end(), data.begin(), data.end());
  return out;
}

SSX_TEST(C0fbArchiveListsItsMembersAndRefusesDamage) {
  using namespace games::common;
  const std::vector<u8> archive = BuildC0fb({{"one.ssh", Bytes("first")}, {"two.ssh", RefPackCompress(Bytes("second"))}});
  std::vector<BigMember> members;
  CHECK(ReadC0fbArchive(archive, members));
  CHECK_EQ(members.size(), 2u);
  const BigMember* one = FindBigMember(members, "ONE.ssh");
  const BigMember* two = FindBigMember(members, "two.ssh");
  CHECK(one && two && !one->compressed && two->compressed);
  if (one) {
    const auto data = BigMemberData(archive, *one);
    CHECK(std::string(data.begin(), data.end()) == "first");
  }
  CHECK(!ReadBigArchive(archive, members));  // each reader has its own kind
  CHECK(!ReadC0fbArchive(BuildBig({{"a", Bytes("a")}}), members));
  for (size_t size = 0; size < 6 + 2 * 14; ++size) CHECK(!ReadC0fbArchive(std::span(archive).first(size), members));  // cut off in its table
  CHECK(ReadC0fbArchive(std::span(archive).first(6 + 2 * 14 + 5), members));  // and in its data: without what is cut off
  CHECK_EQ(members.size(), 1u);
}

SSX_TEST(TrickyImporterMakesTheLobbysPictures) {
  const std::vector<u8> pixels(256u * 256u, 1);
  std::vector<u8> colours(256 * 4, 128);
  colours[4] = 40, colours[5] = 80, colours[6] = 240, colours[7] = 128;
  const std::vector<u8> card = BuildShps({{"card", {{2, 256, 256, 0, pixels}, {33, 256, 1, 0, colours}}, ""}});
  TempDir dir;
  WriteBytes(dir.Str("tricky.iso"),
             BuildIso("", {{"", "SYSTEM.CNF", Bytes("BOOT2=cdrom0:\\SLUS_203.26;1\n")},
                           {"DATA/TEXTURES", "PS2LOAD.BIG", BuildC0fb({{"ldtrackgari.ssh", games::common::RefPackCompress(card)},
                                                                       {"ldridereddie.ssh", games::common::RefPackCompress(card)},
                                                                       {"ldridermac.ssh", Bytes("not a shape file")},
                                                                       {"ldriderzoe.ssh", OnePictureShps(16, 16)}})}}));
  vfs::IsoImage image;
  CHECK(image.Open(dir.Str("tricky.iso")));
  std::filesystem::create_directories(dir.path / "files");
  std::filesystem::create_directories(dir.path / "art");
  std::atomic<bool> cancel{false};
  install::ImportContext ctx{image, dir.Str("files"), cancel, {}, {}, dir.Str("art")};
  CHECK(games::tricky::Importer().Unpack(ctx));  // what is missing or broken never fails the install

  Image picture;
  std::vector<u8> bytes;
  CHECK(platform::ReadFile(dir.Str("art/courses/gari.tga"), bytes) && DecodeTga(bytes, picture));
  CHECK(picture.width == 823 && picture.height == 256);  // as wide as the game shows it
  CHECK(std::vector<u8>(picture.rgba.begin(), picture.rgba.begin() + 4) == std::vector<u8>({40, 80, 240, 255}));  // opaque, in the colours it has
  CHECK(platform::ReadFile(dir.Str("art/characters/eddie.tga"), bytes) && DecodeTga(bytes, picture));
  CHECK(picture.width == 823 && picture.height == 256);
  for (const char* none : {"art/characters/mac.tga", "art/characters/zoe.tga", "art/characters/moby.tga", "art/courses/snow.tga"}) {
    CHECK(!platform::PathExists(dir.Str(none)));
  }
}

// --- Canvas images -----------------------------------------------------------------
SSX_TEST(CanvasLoadsImagesWithMipsAndBatchesByImage) {
  TempDir dir;
  WriteBytes(dir.Str("a.tga"), EncodeTga(Solid(64, 32, 255, 255, 255, 255)));
  WriteBytes(dir.Str("b.tga"), EncodeTga(Solid(16, 16, 255, 0, 0, 128)));
  rhi::DeviceDesc desc;
  desc.backend = rhi::Backend::Null;
  auto device = rhi::CreateDevice(desc);
  render::FontAtlas fonts(*device, 256);
  render::Canvas canvas(*device, fonts);
  CHECK(canvas.Init());

  const render::CanvasImage* a = canvas.LoadImageFile(dir.Str("a.tga"));
  const render::CanvasImage* b = canvas.LoadImageFile(dir.Str("b.tga"));
  CHECK(a && a->width == 64 && a->levels.size() == 3);  // 64x32, 32x16, 16x8
  CHECK(canvas.LoadImageFile(dir.Str("a.tga")) == a);   // cached
  CHECK(canvas.LoadImageFile(dir.Str("missing.tga")) == nullptr);
  if (!a || !b) return;

  canvas.Begin(800, 600);
  canvas.DrawImage(*a, Rect(0, 0, 64, 32));
  canvas.FillRect(Rect(0, 0, 10, 10), Color(1, 1, 1, 1));  // shapes don't break the batch
  canvas.DrawImage(*a, Rect(100, 0, 64, 32));
  CHECK_EQ(canvas.DrawCommandCount(), 1u);
  canvas.DrawImage(*b, Rect(200, 0, 16, 16));  // a different image needs its own draw
  CHECK_EQ(canvas.DrawCommandCount(), 2u);

  rhi::CommandList* cl = device->BeginFrame();
  CHECK(cl != nullptr);
  if (cl) {
    canvas.Upload(*cl);
    cl->BeginRenderingBackbuffer({});
    canvas.Draw(*cl);
    cl->EndRendering();
    device->EndFrame();
  }
}
