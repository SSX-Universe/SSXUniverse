// The importers of SSX (2000), SSX Tricky and SSX On Tour, the On Tour shape format and the art helpers they share.
// Everything here is synthetic; no game data.
#include "iso_builder.h"
#include "ssx/games/common/art.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/ontour/importer.h"
#include "ssx/games/ssx/importer.h"
#include "ssx/games/ssx3/importer.h"
#include "ssx/games/tricky/importer.h"
#include "ssx/install/identify.h"
#include "ssx/platform/filesystem.h"
#include "test_framework.h"

#include <filesystem>
#include <fstream>
#include <random>

using namespace ssx;
using namespace ssx::test;

namespace {

void PutBE(std::vector<u8>& d, u32 v) {
  for (int s = 24; s >= 0; s -= 8) d.push_back(static_cast<u8>(v >> s));
}
void PutLE(std::vector<u8>& d, u32 v) {
  for (int s = 0; s < 32; s += 8) d.push_back(static_cast<u8>(v >> s));
}

}  // namespace

// A "ShpS" file (SSX On Tour) with one 2x1 full-colour picture and a long name.
SSX_TEST(NewShapeFormatDecodesFullColourAndLongName) {
  std::vector<u8> record;
  record.insert(record.end(), {5, 0, 0, 0});  // full colour, not compressed, not swizzled
  PutLE(record, 32 + 8);                      // the record's size with its header
  PutLE(record, 0);
  PutLE(record, 8);
  PutLE(record, 0);
  PutLE(record, 0);
  PutLE(record, 2);  // width
  PutLE(record, 1);  // height
  record.insert(record.end(), {10, 20, 30, 0x80, 40, 50, 60, 0x40});
  record.insert(record.end(), {111, 0, 0, 0});  // long name
  PutLE(record, 0);
  PutLE(record, 8);
  PutLE(record, 0);
  record.insert(record.end(), {'p', 'i', 'c', 't', 'u', 'r', 'e', 0});

  std::vector<u8> file = {'S', 'h', 'p', 'S'};
  PutBE(file, 0);
  PutBE(file, 1);
  PutBE(file, 0);
  const u32 offset = 16 + 8 + 3;
  PutBE(file, offset);
  PutBE(file, static_cast<u32>(record.size()));
  file.insert(file.end(), {'a', 'b', 0});
  file.insert(file.end(), record.begin(), record.end());

  std::vector<games::common::ShapeImage> shapes;
  std::string error;
  CHECK(games::common::ReadShapeFile(file, shapes, &error));
  CHECK_EQ(shapes.size(), 1u);
  if (shapes.empty()) return;
  CHECK(shapes[0].error.empty());
  CHECK(shapes[0].shortName == "ab" && shapes[0].longName == "picture");
  CHECK(shapes[0].image.width == 2 && shapes[0].image.height == 1);
  if (shapes[0].image.Empty()) return;
  CHECK_EQ(shapes[0].image.rgba[0], 10);
  CHECK_EQ(shapes[0].image.rgba[6], 60);

  std::vector<u8> cut(file.begin(), file.begin() + 20);  // damaged: never a crash
  shapes.clear();
  CHECK(!games::common::ReadShapeFile(cut, shapes, &error));
}

SSX_TEST(JoinPicturesPlacesPiecesAndCropVisibleTrims) {
  Image red, blue;
  red.width = red.height = blue.width = blue.height = 2;
  red.rgba = {255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255};
  blue.rgba = {0, 0, 255, 255, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255, 0};
  const games::common::PlacedPicture pieces[] = {{&red, -1, 0}, {&blue, 2, 1}};
  const Image whole = games::common::JoinPictures(pieces);
  CHECK(whole.width == 5 && whole.height == 3);
  CHECK_EQ(whole.rgba[3], 255);                             // red at the shifted origin
  CHECK_EQ(whole.rgba[(1 * 5 + 3) * 4 + 2], 255);           // blue's opaque pixel
  CHECK_EQ(whole.rgba[(2 * 5 + 4) * 4 + 3], 0);             // clear where nothing is
  const Image trimmed = games::common::CropVisible(whole, Rect(0, 0, 5, 3), 0);
  CHECK(trimmed.width == 4 && trimmed.height == 2);
  CHECK(games::common::JoinPictures({}).Empty());
}

// Each older title's disc is told apart by its boot serial; a blank volume label is not checked.
SSX_TEST(OlderImportersIdentifyTheirDiscs) {
  struct Disc {
    const char* volume;
    const char* serial;
    const install::GameImporter* importer;
  };
  const Disc discs[] = {{"SSX", "SLUS_200.95", &games::ssx::Importer()},
                        {"", "SLUS_203.26", &games::tricky::Importer()},
                        {"", "SLUS_212.78", &games::ontour::Importer()}};
  const std::vector<const install::GameImporter*> all = {&games::ssx::Importer(), &games::tricky::Importer(), &games::ssx3::Importer(),
                                                         &games::ontour::Importer()};
  std::random_device rd;
  const auto dir = std::filesystem::temp_directory_path() / ("ssx_universe_test_" + std::to_string(rd()));
  std::filesystem::create_directories(dir);
  for (const Disc& disc : discs) {
    const std::string iso = (dir / (std::string(disc.importer->GameId()) + ".iso")).string();
    {
      const auto bytes = BuildIso(disc.volume, {{"", "SYSTEM.CNF", Bytes(std::string("BOOT2=cdrom0:\\") + disc.serial + ";1\r\nVER=1.00\r\n")},
                                                {"DATA", "FILE.BIN", Bytes("synthetic")}});
      std::ofstream f(iso, std::ios::binary);
      f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    vfs::IsoImage image;
    CHECK(image.Open(iso));
    const auto r = install::Identify(image, all);
    CHECK(r.status == install::IdentifyStatus::Supported);
    CHECK(r.importer == disc.importer);

    // No art on this disc: the install still succeeds, with every file unpacked.
    std::atomic<bool> cancel{false};
    const std::string out = (dir / disc.importer->GameId() / "files").string();
    const std::string art = (dir / disc.importer->GameId() / "art").string();
    install::ImportContext ctx{image, out, cancel, {}, art};
    CHECK(disc.importer->Unpack(ctx));
    CHECK(platform::PathExists(platform::JoinPath(out, "DATA/FILE.BIN")));
  }
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
}
