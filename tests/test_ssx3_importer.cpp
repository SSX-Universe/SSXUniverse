#include "../games/ssx3/src/launcher_style.h"
#include "iso_builder.h"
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

// The game's fonts, for the launcher style: a made-up one with a 2x2 letter at (1, 0) on a 4x2 sheet.
SSX_TEST(Ssx3StyleFontReadsLettersAndRefusesDamage) {
  using games::ssx3::ReadStyleFont;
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
  std::string lines;
  CHECK(ReadStyleFont(f, sheet, lines));
  CHECK_EQ(sheet.width, 4u);
  CHECK(sheet.rgba[3] == 0 && sheet.rgba[7] == 255);
  CHECK_EQ(lines, std::string("glyph = 65 1 0 2 2 -1 5 3\n"));
  for (size_t n = 0; n < f.size(); ++n) CHECK(!ReadStyleFont(std::span(f).first(n), sheet, lines));  // cut short
  f[0x20 + 4] = 3;  // the letter runs off the sheet
  CHECK(!ReadStyleFont(f, sheet, lines));
}
