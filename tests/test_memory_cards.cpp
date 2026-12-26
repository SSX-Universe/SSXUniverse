// Memory cards: PS2 save folders read (synthetic files built here, never a game's), copied and deleted.
#include "ssx/games/common/ps2_save.h"
#include "ssx/launcher/memory_card_screen.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "test_framework.h"

#include <bit>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <random>

using namespace ssx;
using namespace ssx::games::common;

namespace {

void Put32(std::vector<u8>& b, u32 v) {
  for (int k = 0; k < 4; ++k) b.push_back(static_cast<u8>(v >> (k * 8)));
}
void Put16(std::vector<u8>& b, u16 v) {
  b.push_back(static_cast<u8>(v));
  b.push_back(static_cast<u8>(v >> 8));
}

// icon.sys titled "AB 1" / "Save" (full-width), the line breaking after "AB 1".
std::vector<u8> IconSys() {
  std::vector<u8> b(964, 0);
  std::memcpy(b.data(), "PS2D", 4);
  b[6] = 8;  // the second line starts at byte 8
  b[0x0C] = 64;
  b[0x10] = 128;  // top left: red
  const u8 title[] = {0x82, 0x60, 0x82, 0x61, 0x81, 0x40, 0x82, 0x50, 0x82, 0x72, 0x82, 0x81, 0x82, 0x96, 0x82, 0x85};
  std::memcpy(b.data() + 0xC0, title, sizeof title);
  std::memcpy(b.data() + 0x104, "icon.ico", 8);
  return b;
}

// One triangle, one shape, a plain texture of one colour.
std::vector<u8> Ico() {
  std::vector<u8> b;
  Put32(b, 0x10000);
  Put32(b, 1);
  Put32(b, 7);
  Put32(b, 0x3F800000);
  Put32(b, 3);
  for (int v = 0; v < 3; ++v) {
    Put16(b, static_cast<u16>(v * 4096)), Put16(b, 0), Put16(b, 0), Put16(b, 0);  // position
    for (int k = 0; k < 4; ++k) Put16(b, 0);                                        // normal
    Put16(b, 2048), Put16(b, 2048);                                                 // uv
    Put32(b, 0x80808080u);                                                          // colour
  }
  Put32(b, 1), Put32(b, 1), Put32(b, 0x3F800000), Put32(b, 0), Put32(b, 1);  // the animation: one frame
  Put32(b, 0), Put32(b, 1), Put32(b, 0), Put32(b, 0x3F800000);              // with its one key
  for (int i = 0; i < 128 * 128; ++i) Put16(b, 31);                          // red
  return b;
}

// The same triangle in two shapes, the second 1 lower down: from the one to the other in half a second and back.
std::vector<u8> MovingIco(u32 secondShape = 1, float lastTime = 60.0f) {
  std::vector<u8> b;
  Put32(b, 0x10000), Put32(b, 2), Put32(b, 7), Put32(b, 0x3F800000), Put32(b, 3);
  for (int v = 0; v < 3; ++v) {
    for (int shape = 0; shape < 2; ++shape) Put16(b, static_cast<u16>(v * 4096)), Put16(b, static_cast<u16>(shape * 4096)), Put16(b, 0), Put16(b, 0);
    for (int k = 0; k < 4; ++k) Put16(b, 0);
    Put16(b, 2048), Put16(b, 2048);
    Put32(b, 0x80808080u);
  }
  const auto real = [&](float f) { Put32(b, std::bit_cast<u32>(f)); };
  Put32(b, 1), Put32(b, 60), real(1.0f), Put32(b, 0), Put32(b, 2);
  for (u32 shape = 0; shape < 2; ++shape) {
    Put32(b, shape == 0 ? 0 : secondShape), Put32(b, 3);
    const float ends = shape == 0 ? 1.0f : 0.0f;
    real(0.0f), real(ends), real(30.0f), real(1.0f - ends), real(lastTime), real(ends);
  }
  for (int i = 0; i < 128 * 128; ++i) Put16(b, 31);
  return b;
}

std::string TempDir(const char* name) {
  std::random_device rd;
  const auto dir = std::filesystem::temp_directory_path() / (std::string(name) + std::to_string(rd()));
  std::filesystem::create_directories(dir);
  const std::u8string s = dir.u8string();
  return std::string(s.begin(), s.end());
}

void WriteBytes(const std::string& path, const std::vector<u8>& b) {
  platform::WriteFile(path, std::string_view(reinterpret_cast<const char*>(b.data()), b.size()));
}

}  // namespace

SSX_TEST(Ps2SaveTitleAndIconAreRead) {
  Ps2Save save;
  std::string iconFile;
  CHECK(ParsePs2IconSys(IconSys(), save, iconFile));
  CHECK(save.title == "AB 1\nSave");
  CHECK(iconFile == "icon.ico");
  CHECK_EQ(save.background[0], 0x800000FFu);  // red, laid on at half strength
  const auto icon = ParsePs2Icon(Ico());
  CHECK(icon.has_value());
  CHECK_EQ(icon->triangles.size(), 3u);
  CHECK(icon->triangles[1].x == 1.0f);
  CHECK(icon->triangles[0].u == 0.5f);
  CHECK_EQ(icon->texture.width, 128u);
  CHECK_EQ(icon->texture.rgba[0], 255);
  CHECK_EQ(icon->texture.rgba[1], 0);
}

SSX_TEST(Ps2IconsMoveBetweenTheirShapes) {
  const auto icon = ParsePs2Icon(MovingIco());
  CHECK(icon.has_value());
  CHECK_EQ(icon->shapes.size(), 2u);
  CHECK_EQ(icon->moves.size(), 2u);
  CHECK(std::abs(icon->seconds - 1.0f) < 1e-5f);
  launcher::SaveIconModel model;
  for (const Ps2IconVertex& v : icon->triangles) model.corners.push_back({v.x, v.y, v.z, v.u, v.v, Color()});
  model.shapes = icon->shapes;
  for (const Ps2IconMove& m : icon->moves) model.moves.push_back({m.shape, m.keys});
  model.seconds = icon->seconds;
  const auto y = [&](double time) { return model.At(time)[0][1]; };
  CHECK(std::abs(y(0.0)) < 1e-4f);
  CHECK(std::abs(y(0.25) - 0.5f) < 1e-3f);
  CHECK(std::abs(y(0.5) - 1.0f) < 1e-3f);
  CHECK(std::abs(y(7.75) - 0.5f) < 1e-3f);  // round and round
  CHECK(std::abs(model.At(0.3)[2][0] - 2.0f) < 1e-3f);

  // A damaged animation leaves the icon standing still.
  for (const auto& file : {MovingIco(9), MovingIco(1, -5.0f), MovingIco(1, std::nanf(""))}) {
    const auto still = ParsePs2Icon(file);
    CHECK(still.has_value());
    CHECK(still->shapes.empty() && still->moves.empty());
  }
}

SSX_TEST(Ps2IconsForCopyingAndDeletingAreRead) {
  const std::string root = TempDir("ssx_memory_icons_"), folder = platform::JoinPath(root, "BASAVE");
  platform::CreateDirectories(folder);
  std::vector<u8> sys = IconSys();
  std::memcpy(sys.data() + 0x144, "icon.ico", 8);  // the same one: not read again
  std::memcpy(sys.data() + 0x184, "gone.ico", 8);
  WriteBytes(platform::JoinPath(folder, "icon.sys"), sys);
  WriteBytes(platform::JoinPath(folder, "icon.ico"), Ico());
  WriteBytes(platform::JoinPath(folder, "gone.ico"), MovingIco());
  const auto save = ReadPs2Save(folder);
  CHECK(save.has_value());
  CHECK(save->icon.has_value());
  CHECK(!save->copyIcon.has_value());
  CHECK(save->deleteIcon.has_value());
  CHECK_EQ(save->deleteIcon->shapes.size(), 2u);
  platform::RemovePath(root);
}

SSX_TEST(Ps2SaveDamagedFilesAreRefused) {
  std::vector<u8> sys = IconSys();
  sys[0] = 'X';
  Ps2Save save;
  std::string iconFile;
  CHECK(!ParsePs2IconSys(sys, save, iconFile));
  CHECK(!ParsePs2IconSys(std::vector<u8>(100, 0), save, iconFile));
  const std::vector<u8> ico = Ico();
  for (size_t cut : {size_t(0), size_t(10), size_t(40), size_t(100), ico.size() - 1}) {
    CHECK(!ParsePs2Icon(std::vector<u8>(ico.begin(), ico.begin() + static_cast<long>(cut))).has_value());
  }
  std::vector<u8> huge = ico;
  huge[16] = 0xFF, huge[17] = 0xFF, huge[18] = 0xFF;  // a vertex count far past the file
  CHECK(!ParsePs2Icon(huge).has_value());
}

SSX_TEST(MemoryCardSavesAreCopiedAndDeleted) {
  const std::string root = TempDir("ssx_memory_card_");
  const std::string card1 = platform::JoinPath(root, "mc0"), card2 = platform::JoinPath(root, "mc1");
  const std::string folder = platform::JoinPath(card1, "BASAVE");
  platform::CreateDirectories(folder);
  WriteBytes(platform::JoinPath(folder, "icon.sys"), IconSys());
  WriteBytes(platform::JoinPath(folder, "icon.ico"), Ico());
  const auto read = ReadPs2Save(folder);
  CHECK(read.has_value());
  CHECK(read->icon.has_value());
  CHECK(read->folder == "BASAVE");

  launcher::SavedGame save;
  save.path = folder;
  save.folder = "BASAVE";
  launcher::SaveCard to{"Card 2", card2, 0, {}};
  CHECK(launcher::MemoryCardScreen::CopySave(save, to));  // onto a card that doesn't exist yet
  CHECK(ReadPs2Save(platform::JoinPath(card2, "BASAVE")).has_value());
  CHECK(launcher::MemoryCardScreen::CopySave(save, to));  // and again, over itself there
  CHECK(!platform::PathExists(platform::JoinPath(card2, "BASAVE.copying")));
  launcher::SaveCard same{"Card 1", card1, 0, {}};
  CHECK(!launcher::MemoryCardScreen::CopySave(save, same));  // never onto itself
  CHECK(launcher::MemoryCardScreen::DeleteSave(save));
  CHECK(!platform::PathExists(folder));
  CHECK(platform::PathExists(platform::JoinPath(card2, "BASAVE")));  // the copy stays
  platform::RemovePath(root);
}
