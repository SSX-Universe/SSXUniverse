// Images: core TGA helpers, the EA shape decoder, SSX 3 logo extraction and canvas images.
// Everything here is synthetic; no game data.
#include "iso_builder.h"
#include "ssx/launcher/paint_sheet.h"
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

}  // namespace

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

SSX_TEST(PaintingHasLayers) {
  using ssx::launcher::PaintSheet;
  Image game{32, 16, std::vector<u8>(32 * 16 * 4, 60)};
  PaintSheet sheet(game, game);
  const auto at = [&](u32 x, u32 y) { return &sheet.Picture().rgba[(size_t{y} * sheet.Picture().width + x) * 4]; };
  const auto stroke = [&](bool erase, PaintSheet::Rgb colour) {
    sheet.Begin({.width = 6.0f, .erase = erase, .colour = colour});
    sheet.Line({4, 8}, {20, 8});
    sheet.End();
  };
  CHECK(!sheet.CanRemove() && !sheet.CanMerge());  // the background stays
  sheet.AddLayer();
  stroke(false, {200, 0, 0});
  sheet.AddLayer();
  stroke(false, {0, 200, 0});
  CHECK(at(10, 8)[1] == 200 && at(10, 8)[3] == 60 && at(10, 1)[0] == 60);
  CHECK(sheet.LayerAt(0).pixels->rgba == game.rgba);
  sheet.SetOpacity(2, 40), sheet.SetOpacity(2, 50);
  CHECK(at(10, 8)[0] == 100 && at(10, 8)[1] == 100);
  sheet.Undo();  // both at once
  CHECK(at(10, 8)[1] == 200 && sheet.LayerCount() == 3);
  sheet.Redo();
  const Image mixed = sheet.Picture();
  const auto alike = [](const Image& a, const Image& b) {  // but for what eight bits can't hold
    return std::equal(a.rgba.begin(), a.rgba.end(), b.rgba.begin(), b.rgba.end(), [](u8 x, u8 y) { return std::abs(x - y) <= 2; });
  };

  sheet.MergeDown();
  CHECK(sheet.LayerCount() == 2 && sheet.Active() == 1 && alike(sheet.Picture(), mixed));
  stroke(true, {});
  CHECK(at(10, 8)[0] == 60 && at(10, 8)[1] == 60);  // rubbed out, down to what is under it
  sheet.Undo(), sheet.Undo();
  CHECK(sheet.LayerCount() == 3 && sheet.Picture().rgba == mixed.rgba);
  sheet.MoveLayer(-1);
  CHECK(sheet.Active() == 1 && at(10, 8)[0] == 200 && !sheet.CanMove(-1));
  sheet.SetShown(2, false);
  CHECK(at(10, 8)[1] == 130);
  sheet.RemoveLayer();
  CHECK(sheet.Picture().rgba == game.rgba);
  sheet.Undo(), sheet.Undo(), sheet.Undo();
  CHECK(sheet.Picture().rgba == mixed.rgba);

  // As it was saved, and beside a picture that isn't theirs.
  std::vector<PaintSheet::Layer> layers;
  for (int i = 0; i < sheet.LayerCount(); ++i) layers.push_back(sheet.LayerAt(i));
  PaintSheet again(mixed, game), other(game, game);
  CHECK(again.Restore(layers) && again.LayerCount() == 3 && !again.Changed() && again.Picture().rgba == mixed.rgba);
  CHECK(!other.Restore(layers) && other.LayerCount() == 1 && other.Picture().rgba == game.rgba);
  layers[1].pixels = std::make_shared<Image>(Image{4, 4, std::vector<u8>(64)});
  CHECK(!again.Restore(layers));

  sheet.Enlarge();
  CHECK(sheet.LayerCount() == 3 && sheet.LayerAt(2).pixels->width == 64 && at(20, 16)[0] == 100);
  CHECK(sheet.Replace({4, 4, std::vector<u8>(64, 255)}));  // on this layer, in the middle
  CHECK(sheet.Picture().width == 64 && at(32, 16)[0] > 120 && at(2, 2)[0] == 60);
  while (sheet.CanUndo()) sheet.Undo();
  CHECK(sheet.LayerCount() == 1 && sheet.Picture().rgba == game.rgba && !sheet.Changed());
}

SSX_TEST(PaintedLayersCanBePlaced) {
  using ssx::launcher::PaintSheet;
  Image game{32, 32, std::vector<u8>(32 * 32 * 4, 60)};
  PaintSheet sheet(game, game);
  const auto red = [&](u32 x, u32 y) { return sheet.Picture().rgba[(size_t{y} * 32 + x) * 4]; };
  sheet.Place({.move = {4, 0}}, 1);
  CHECK(!sheet.CanUndo() && sheet.Content(1.0f).Empty());  // the background stays
  sheet.AddLayer();
  Image stripes{32, 32, std::vector<u8>(32 * 32 * 4)};  // eight wide and four high, brighter to the right
  for (u32 y = 10; y < 14; ++y) {
    for (u32 x = 8; x < 16; ++x) stripes.rgba[(size_t{y} * 32 + x) * 4] = static_cast<u8>(100 + (x - 8) * 20), stripes.rgba[(size_t{y} * 32 + x) * 4 + 3] = 255;
  }
  CHECK(sheet.Replace(stripes));
  const Image was = sheet.Picture();
  const PaintSheet::Area content = sheet.Content(1.0f);
  CHECK(content.x == 8 && content.y == 10 && content.width == 8 && content.height == 4);

  sheet.Place({.move = {3, 0}}, 1), sheet.Place({.move = {40, 0}}, 1), sheet.Place({.move = {5, 2}}, 1);
  CHECK(red(13, 12) == 100 && red(20, 15) == 240 && red(12, 12) == 60 && red(8, 10) == 60);  // back from outside it, and sharp
  sheet.Place({.wide = -1.0f}, 2);
  CHECK(red(8, 10) == 240 && red(15, 13) == 100);
  sheet.Place({.degrees = 90.0f}, 3);  // clockwise: the left end is up
  CHECK(red(12, 8) == 100 && red(12, 15) == 240 && red(8, 11) == 60);
  sheet.Place({.wide = 2.0f, .high = 0.5f}, 4);
  CHECK(red(5, 11) < 130 && red(18, 11) > 215 && red(12, 10) == 60 && red(12, 13) == 60);
  sheet.Place({}, 5);
  CHECK(sheet.Picture().rgba == was.rgba);  // nothing was lost on the way

  for (int i = 0; i < 4; ++i) sheet.Undo();
  CHECK(red(13, 12) == 100 && sheet.Placed(1.0f).move.x == 5.0f);
  sheet.Undo();  // all of the first drag
  CHECK(sheet.Picture().rgba == was.rgba && sheet.Placed(1.0f) == PaintSheet::Placement{});
  sheet.Redo();
  sheet.Begin({.width = 3.0f, .colour = {250, 0, 0}}), sheet.Line({2, 2}, {2, 2}), sheet.End();
  CHECK(sheet.Placed(1.0f) == PaintSheet::Placement{} && sheet.Content(1.0f).x <= 1);  // painted on, that is what it is
  sheet.Undo();
  CHECK(red(13, 12) == 100 && red(2, 2) == 60);
  sheet.Place({.move = {1e6f, -1e6f}, .wide = 50.0f, .high = 0.001f, .degrees = 33.0f, .stretch = 3.0f}, 6);  // far outside
  CHECK(sheet.Picture().rgba == game.rgba);
}

SSX_TEST(PaintBlends) {
  using ssx::launcher::PaintSheet;
  Image game{32, 16, std::vector<u8>(32 * 16 * 4, 60)};
  for (size_t i = 0; i < 32 * 16; ++i) game.rgba[i * 4] = i % 32 < 16 ? 0 : 200;
  PaintSheet sheet(game, game);
  const auto at = [&](u32 x, u32 y) { return &sheet.Picture().rgba[(size_t{y} * 32 + x) * 4]; };
  const auto stroke = [&] {
    sheet.Begin({.width = 12.0f, .blend = true});
    sheet.Line({16, 8}, {16, 8});
    sheet.End();
  };
  stroke();
  CHECK(at(15, 8)[0] > 30 && at(15, 8)[0] < at(16, 8)[0] && at(16, 8)[0] < 170 && at(15, 8)[1] == 60 && at(15, 8)[3] == 60);
  CHECK(at(4, 8)[0] == 0 && at(28, 8)[0] == 200);
  sheet.Undo();
  CHECK(sheet.Picture().rgba == game.rgba);
  // On a layer what is painted gets softer edges, and no other colour.
  sheet.AddLayer();
  sheet.Begin({.width = 6.0f, .colour = {200, 0, 0}});
  sheet.Line({16, 8}, {16, 8});
  sheet.End();
  stroke();
  const u8* const p = &sheet.LayerAt(1).pixels->rgba[(size_t{8} * 32 + 13) * 4];
  CHECK(p[0] >= 199 && p[1] == 0 && p[3] > 0 && p[3] < 255);
}

SSX_TEST(PaintingCanBeUndone) {
  using ssx::launcher::PaintSheet;
  Image game{32, 16, std::vector<u8>(32 * 16 * 4, 60)};
  PaintSheet sheet(game, game);
  const auto at = [&](u32 x, u32 y) { return &sheet.Picture().rgba[(size_t{y} * sheet.Picture().width + x) * 4]; };
  sheet.Begin({.width = 6.0f, .colour = {200, 0, 0}});
  sheet.Line({4, 8}, {20, 8});
  sheet.Line({20, 8}, {500, -300});  // off the picture
  sheet.End();
  CHECK(at(10, 8)[0] == 200 && at(10, 8)[1] == 0 && at(10, 8)[3] == 60 && at(10, 1)[0] == 60);  // opacity is left alone
  CHECK(sheet.Changed());
  const Image painted = sheet.Picture();

  sheet.Fill({10, 1}, {0, 90, 0}, 1.0f);
  CHECK(at(2, 1)[1] == 90 && at(10, 8)[0] == 200);
  sheet.Fill({-1, 40}, {1, 1, 1}, 1.0f);  // nowhere
  sheet.Enlarge();
  CHECK(sheet.Picture().width == 64 && sheet.Picture().height == 32);
  sheet.Begin({.width = 200.0f, .erase = true});
  sheet.Line({30, 16}, {30, 16});
  sheet.End();
  CHECK(at(20, 16)[0] == 60 && at(20, 16)[1] == 60);  // the game's own again
  const Image last = sheet.Picture();
  CHECK(!sheet.Replace({}) && !sheet.Replace({5000, 1, std::vector<u8>(5000 * 4)}) && !sheet.Replace({4, 4, std::vector<u8>(7)}));

  sheet.Saved();
  for (int i = 0; i < 3; ++i) sheet.Undo();
  CHECK(sheet.Picture().width == 32 && sheet.Picture().rgba == painted.rgba && sheet.Changed());
  sheet.Undo();
  CHECK(sheet.Picture().rgba == game.rgba && !sheet.CanUndo());
  for (int i = 0; i < 4; ++i) sheet.Redo();
  CHECK(sheet.Picture().width == 64 && sheet.Picture().rgba == last.rgba && !sheet.CanRedo() && !sheet.Changed());
}
