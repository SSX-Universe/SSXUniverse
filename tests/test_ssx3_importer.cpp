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
