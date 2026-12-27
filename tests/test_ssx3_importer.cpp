#include "ssx/core/image.h"
#include "iso_builder.h"
#include "ssx/games/common/ea_archive.h"
#include "ssx/games/common/ea_font.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/vector_font.h"
#include "ssx/games/ssx3/importer.h"
#include "ssx/install/identify.h"
#include "ssx/platform/filesystem.h"
#include "test_framework.h"

#include <filesystem>
#include <fstream>
#include <random>

using namespace ssx;
using namespace ssx::test;

// Synthetic disc laid out like SSX 3 NTSC-U (serial, label, padding files); no game data.
SSX_TEST(Ssx3ImporterIdentifiesNtscUAndSkipsPadding) {
  std::random_device rd;
  const auto dir = std::filesystem::temp_directory_path() / ("ssx_universe_test_" + std::to_string(rd()));
  std::filesystem::create_directories(dir);
  const std::string iso = (dir / "ssx3.iso").string();
  {
    const auto bytes = BuildIso("SSX3", {
        {"", "SYSTEM.CNF", Bytes("BOOT2 = cdrom0:\\SLUS_207.72;1\r\nVER = 1.00\r\nVMODE = NTSC\r\n")},
        {"", "PAD0.000", std::vector<u8>(4096, 0x30)},
        {"", "PAD1.000", std::vector<u8>(4096, 0x30)},
        {"DATA", "PAD0.000", Bytes("a real file that only shares the name")},
        {"DATA", "WORLD.BIN", Bytes("synthetic")},
    });
    std::ofstream f(iso, std::ios::binary);
    f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  }

  const install::GameImporter& importer = games::ssx3::Importer();
  vfs::IsoImage image;
  CHECK(image.Open(iso));
  const auto r = install::Identify(image, {&importer});
  CHECK(r.status == install::IdentifyStatus::Supported);
  CHECK(r.version && r.version->versionId == "ps2-ntsc-u");

  std::atomic<bool> cancel{false};
  const std::string out = (dir / "files").string();
  install::ImportContext ctx{image, out, cancel, {}, {}};
  CHECK(importer.Unpack(ctx));
  CHECK(!platform::PathExists(platform::JoinPath(out, "PAD0.000")));
  CHECK(!platform::PathExists(platform::JoinPath(out, "PAD1.000")));
  CHECK(platform::PathExists(platform::JoinPath(out, "DATA/PAD0.000")));  // only the root filler is skipped
  CHECK(platform::PathExists(platform::JoinPath(out, "DATA/WORLD.BIN")));
  CHECK(platform::PathExists(platform::JoinPath(out, "SYSTEM.CNF")));

  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
}

namespace {

std::vector<u8> TestBig(const std::vector<std::pair<std::string, std::vector<u8>>>& files) {
  const auto put = [](std::vector<u8>& d, size_t at, size_t v) {
    for (size_t i = 0; i < 4; ++i) d[at + i] = static_cast<u8>(v >> (24 - 8 * i));
  };
  size_t header = 16;
  for (const auto& [name, data] : files) header += 8 + name.size() + 1;
  std::vector<u8> out(header, 0);
  out[0] = 'B', out[1] = 'I', out[2] = 'G', out[3] = 'F';
  put(out, 8, files.size());
  put(out, 12, header);
  size_t at = 16;
  for (const auto& [name, data] : files) {
    put(out, at, out.size());
    put(out, at + 4, data.size());
    std::copy(name.begin(), name.end(), out.begin() + static_cast<std::ptrdiff_t>(at) + 8);
    at += 8 + name.size() + 1;
    out.insert(out.end(), data.begin(), data.end());
  }
  return out;
}

struct Unpacked {
  std::filesystem::path dir;
  bool ok = false;
  std::string error;
  std::vector<std::pair<u64, u64>> progress;

  explicit Unpacked(const std::vector<TestFile>& files, u64 cancelAt = ~u64{0}) {
    std::random_device rd;
    dir = std::filesystem::temp_directory_path() / ("ssx_universe_test_" + std::to_string(rd()));
    std::filesystem::create_directories(dir / "files");
    const std::vector<u8> bytes = BuildIso("SSX3", files);
    std::ofstream(dir / "ssx3.iso", std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    vfs::IsoImage image;
    CHECK(image.Open((dir / "ssx3.iso").string()));
    std::atomic<bool> cancel{false};
    install::ImportContext ctx{image, (dir / "files").string(), cancel, [&](u64 done, u64 total) {
                                 progress.emplace_back(done, total);
                                 if (done >= cancelAt) cancel = true;
                               }, {}};
    ok = games::ssx3::Importer().Unpack(ctx);
    error = ctx.error;
  }
  ~Unpacked() {
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
  }
  std::string Path(const std::string& rel) const { return (dir / "files" / rel).string(); }
  std::vector<u8> Read(const std::string& rel) const {
    std::vector<u8> bytes;
    platform::ReadFile(Path(rel), bytes);
    return bytes;
  }
};

}  // namespace

SSX_TEST(Ssx3ImporterMakesFoldersOfArchives) {
  std::vector<u8> texture(20000), song(9u << 20);  // the song takes more than one piece
  for (size_t i = 0; i < texture.size(); ++i) texture[i] = static_cast<u8>(i / 7);
  for (size_t i = 0; i < song.size(); ++i) song[i] = static_cast<u8>(i * 31 >> 8);
  std::vector<u8> damaged = games::common::RefPackCompress(texture);
  damaged.resize(damaged.size() / 2);
  const std::vector<u8> nested = TestBig({{"inside.dat", Bytes("inside")}});
  const std::vector<u8> mix = TestBig({{"Mac_TopA.ssh", games::common::RefPackCompress(texture)},
                                       {"data\\audio\\bep.mus", song},
                                       {"data/audio/headers.big", nested},
                                       {"mac_topa.SSH", Bytes("never found by the game")},
                                       {"bad.ssh", damaged},
                                       {"*.bnk", {}}});
  const Unpacked out({{"DATA", "MIX.BIG", mix}, {"DATA", "EMPTY.BIG", TestBig({})}, {"DATA", "JUNK.BIG", Bytes("no archive, for all its name")}, {"DATA", "WORLD.BIN", Bytes("synthetic")}});
  CHECK(out.ok);
  CHECK(!platform::PathExists(out.Path("DATA/MIX.BIG")));
  CHECK(out.Read("DATA/MIX/Mac_TopA.ssh") == texture);
  CHECK(out.Read("DATA/MIX/data/audio/bep.mus") == song);
  CHECK(out.Read("DATA/MIX/data/audio/headers.big") == nested);
  CHECK(out.Read("DATA/MIX/bad.ssh") == damaged);
  CHECK(platform::IsDirectory(out.Path("DATA/EMPTY")));
  CHECK(out.Read("DATA/JUNK.BIG") == Bytes("no archive, for all its name"));
  CHECK(out.Read("DATA/WORLD.BIN") == Bytes("synthetic"));
  games::common::EaArchive archive;
  CHECK(archive.Open(out.Path("DATA/MIX.BIG")) && archive.IsFolder() && archive.Files().size() == 4);

  // The bar only goes forward, and to its end.
  CHECK(!out.progress.empty() && out.progress.back().first == out.progress.back().second);
  for (size_t i = 1; i < out.progress.size(); ++i) CHECK(out.progress[i].first >= out.progress[i - 1].first && out.progress[i].second == out.progress[0].second);

  const Unpacked stopped({{"DATA", "MIX.BIG", mix}}, 1);
  CHECK(!stopped.ok && stopped.error == "Cancelled.");
}

SSX_TEST(Ssx3ImporterRefusesNamesThatCantBeFiles) {
  for (const char* name : {"../out.txt", "a/../../out.txt", "/top.txt", "c:out.txt", "a//b", "what?.ssh", "dot.", "aux.txt", "a/COM1"}) {
    const Unpacked out({{"DATA", "X.BIG", TestBig({{"fine.txt", Bytes("fine")}, {name, Bytes("bad")}})}});
    CHECK(!out.ok && !out.error.empty());
    CHECK(!platform::PathExists((out.dir / "out.txt").string()) && !platform::PathExists(out.Path("out.txt")));
  }
  const Unpacked both({{"DATA", "X.BIG", TestBig({{"a.txt", Bytes("a")}})}, {"DATA/X", "B.TXT", Bytes("b")}});
  CHECK(!both.ok && !both.error.empty());
}

// The games' fonts: a made-up one with a 2x2 letter at (1, 0) on a 4x2 sheet.
SSX_TEST(FontsAreReadAndDamagedOnesRefused) {
  using games::common::ReadEaFont;
  std::vector<u8> f(0x20 + 12 + 16 + 4, 0);
  f[0x0A] = 1;
  f[0x14] = 0x20;
  f[0x1C] = 0x2C;
  const u8 glyph[12] = {'A', 0, 2, 2, 1, 0, 0, 0, 3, 0xFF, 5, 0};
  std::copy(std::begin(glyph), std::end(glyph), f.begin() + 0x20);
  f[0x2C + 4] = 4;
  f[0x2C + 6] = 2;
  f[0x2C + 16] = 0xF0;  // the second pixel solid: the high half is the right one of a pair
  Image sheet;
  std::vector<games::common::EaGlyph> glyphs;
  CHECK(ReadEaFont(f, sheet, glyphs));
  CHECK_EQ(sheet.width, 4u);
  CHECK(sheet.rgba[3] == 0 && sheet.rgba[7] == 255);
  CHECK_EQ(games::common::StyleGlyphLines(glyphs), std::string("    <glyph code=\"65\" x=\"1\" y=\"0\" w=\"2\" h=\"2\" dx=\"-1\" dy=\"5\" advance=\"3\"/>\n"));
  for (size_t n = 0; n < f.size(); ++n) CHECK(!ReadEaFont(std::span(f).first(n), sheet, glyphs));  // cut short
  f[0x20 + 4] = 3;  // the letter runs off the sheet
  CHECK(!ReadEaFont(f, sheet, glyphs));
}

// A made-up font of one letter, an L of solid pixels, made into outlines: drawn from them it is the same letter in the same place.
SSX_TEST(FontsMadeIntoOutlinesKeepTheirLetters) {
  constexpr u32 kSide = 16, kWide = 10, kHigh = 12;
  const auto ink = [](u32 x, u32 y) { return x >= 1 && x < 9 && y >= 1 && y < 11 && (x < 4 || y >= 8); };
  std::vector<u8> f(0x20 + 12 + 16 + kSide * kSide / 2, 0);
  f[0x08] = 200, f[0x0A] = 1, f[0x14] = 0x20, f[0x1C] = 0x2C;
  const u8 glyph[12] = {'L', 0, kWide, kHigh, 2, 0, 3, 0, 11, 0xFF, 2, 0};
  std::copy(std::begin(glyph), std::end(glyph), f.begin() + 0x20);
  f[0x2C + 4] = f[0x2C + 6] = kSide;
  for (u32 y = 0; y < kHigh; ++y) {
    for (u32 x = 0; x < kWide; ++x) {
      if (const u32 at = (y + 3) * kSide + x + 2; ink(x, y)) f[0x2C + 16 + at / 2] |= at & 1 ? 0xF0 : 0x0F;
    }
  }
  const std::vector<u8> ttf = games::common::MakeVectorFont(f, "TEST");
  CHECK(!ttf.empty());
  Image sheet;
  std::vector<games::common::EaGlyph> glyphs;
  CHECK(games::common::ReadEaFont(f, sheet, glyphs));
  games::common::EnlargeFont(sheet, glyphs, 4, true, ttf);
  CHECK_EQ(glyphs.size(), size_t{1});
  if (glyphs.size() != 1) return;
  int wrong = 0;
  for (u32 y = 0; y < kHigh; ++y) {
    for (u32 x = 0; x < kWide; ++x) {
      const u8 middle = sheet.rgba[((glyphs[0].y + y * 4 + 2) * size_t{sheet.width} + glyphs[0].x + x * 4 + 2) * 4 + 3];
      if (middle != (ink(x, y) ? 255 : 0)) ++wrong;
    }
  }
  CHECK_EQ(wrong, 0);
  CHECK(games::common::MakeVectorFont(std::span(f).first(40), "TEST").empty());  // cut short
}
