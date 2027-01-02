#include "../host/src/picture_loader.h"
#include "ssx/core/packed_image.h"
#include "test_framework.h"

#include "ssx/core/json.h"
#include "../games/common/port/mod_files.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/loc.h"
#include "ssx/games/common/manager_mod.h"
#include "ssx/games/tricky/hub_mod.h"
#include "ssx/games/common/mod_overlay.h"
#include "ssx/games/common/shown_pictures.h"
#include "ssx/games/common/song_list.h"
#include "ssx/games/common/texture_index.h"
#include "ssx/games/common/texture_pack.h"
#include "ssx/games/common/xbox_shape.h"
#include "ssx/games/tricky/levels.h"
#include "ssx/launcher/mod_downloads.h"
#include "ssx/launcher/mod_library.h"
#include "ssx/launcher/settings.h"
#include "ssx/platform/file_part.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/png.h"
#include "ssx/vfs/seven_zip.h"
#include "ssx/vfs/zip_reader.h"
#include "ssx/vfs/zip_writer.h"

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

#include <bit>
#include <chrono>
#include <cstring>
#include <format>
#include <future>
#include <string>
#include <thread>
#include <vector>

using namespace ssx;
using namespace ssx::launcher;

namespace {

std::string Folder(const char* name) {
  const std::string path = platform::JoinPath(platform::GetBasePath(), std::string("test_mods_") + name);
  platform::RemovePath(path);
  platform::CreateDirectories(path);
  return path;
}

u32 Crc(const std::string& data) {
  u32 crc = 0xFFFFFFFF;
  for (const char c : data) {
    crc ^= static_cast<u8>(c);
    for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (crc & 1 ? 0xEDB88320u : 0u);
  }
  return ~crc;
}

struct ZipFile {
  std::string name, data;
  bool deflate = false;
  int flags = 0;
  u32 unixMode = 0;
  int claims = -1;  // a size that isn't true
};

std::string Zip(const std::vector<ZipFile>& files) {
  std::string out, list;
  const auto put = [](std::string& to, u64 value, int bytes) {
    for (int i = 0; i < bytes; ++i) to += static_cast<char>(value >> (8 * i));
  };
  for (const ZipFile& f : files) {
    std::string packed = f.data;
    if (f.deflate) {
      int size = 0;
      std::string copy = f.data;
      unsigned char* z = stbi_zlib_compress(reinterpret_cast<unsigned char*>(copy.data()), static_cast<int>(copy.size()), &size, 8);
      packed.assign(reinterpret_cast<char*>(z) + 2, static_cast<size_t>(size) - 6);  // without zlib's own two ends
      free(z);
    }
    const size_t at = out.size();
    const size_t size = f.claims >= 0 ? static_cast<size_t>(f.claims) : f.data.size();
    std::string common;
    put(common, 20, 2), put(common, f.flags, 2), put(common, f.deflate ? 8 : 0, 2), put(common, 0, 4), put(common, Crc(f.data), 4);
    put(common, packed.size(), 4), put(common, size, 4), put(common, f.name.size(), 2), put(common, 0, 2);
    out += "PK\x03\x04" + common + f.name + packed;
    list += "PK\x01\x02";
    put(list, 20 | (f.unixMode ? 3 << 8 : 0), 2);
    list += common;
    put(list, 0, 6), put(list, u64{f.unixMode} << 16, 4), put(list, at, 4);
    list += f.name;
  }
  const size_t at = out.size();
  out += list + "PK\x05\x06";
  put(out, 0, 4), put(out, files.size(), 2), put(out, files.size(), 2), put(out, list.size(), 4), put(out, at, 4), put(out, 0, 2);
  return out;
}

const std::string kDetails = R"({"format": 1, "id": "powderhound.sharp-boards", "game": "ssx3", "name": "Sharp Boards", "author": "PowderHound",
  "version": "2.1.0", "type": "texture", "tags": ["Boards", " HD ", "boards", 7], "description": "Every board\nredrawn.", "later": {"x": [1, 2,]},})";

WorkshopMod ReadZip(const std::string& folder, const std::string& zip) {
  const std::string path = platform::JoinPath(folder, "mod.zip");
  platform::WriteFile(path, zip);
  return ReadMod(path);
}

// What the library says next about anything but its list, or that list.
ModLibrary::Done Wait(ModLibrary& library) {
  for (int i = 0; i < 2000; ++i) {
    if (auto done = library.Take(); !done.empty()) return done.front();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  CHECK(!"the library never answered");
  return {};
}

}  // namespace

SSX_TEST(JsonIsReadAndDamagedJsonIsRefused) {
  JsonValue v;
  std::string error;
  CHECK(ParseJson("\xEF\xBB\xBF{\"a\": [1, -2.5e1, true, null,], \"b\": \"x\\n\\u00e9\\ud83d\\ude00\\\"\", \"a\": 3}", v, error));
  CHECK(v.members.size() == 3 && v.members[0].second.items.size() == 4 && v.members[0].second.items[1].number == -25.0);
  CHECK(v.Find("a")->number == 3.0 && *v.Text("b") == "x\n\xC3\xA9\xF0\x9F\x98\x80\"" && !v.Text("a") && !v.Find("c"));
  for (const char* bad : {"", "{", "{\"a\"}", "{\"a\":}", "{\"a\":1 \"b\":2}", "[1 2]", "[,]", "nope", "{a:1}", "\"open", "\"a\nb\"", "\"\\x\"", "\"\\u12\"", "1 2", "inf", "-", "{} x"}) {
    CHECK(!ParseJson(bad, v, error) && !error.empty());
  }
  CHECK(!ParseJson("{\n\"a\": 1\n\"b\": 2}", v, error) && error.starts_with("line 3:"));
  CHECK(!ParseJson(std::string(100000, '['), v, error));
}

SSX_TEST(AModIsReadFromItsZip) {
  const std::string folder = Folder("read");
  const std::vector<ZipFile> files = {{"mod.json", kDetails, true}, {"files/DATA/a.ssh", std::string(5000, 'x'), true}, {"files/DATA/b.ssh", ""}, {"files/run.exe", "no"}, {"icon.png", "not a picture"}};
  WorkshopMod m = ReadZip(folder, Zip(files));
  CHECK_EQ(m.fault, std::string());
  CHECK(m.id == "powderhound.sharp-boards" && m.gameId == "ssx3" && m.name == "Sharp Boards" && m.author == "PowderHound" && m.version == "2.1.0");
  CHECK(m.kind == ModKind::Texture && m.about == "Every board redrawn." && m.files == 2 && m.iconPng && !m.picturePng);
  CHECK(m.tags == (std::vector<std::string>{"Boards", "HD"}));

  // The same with everything in one folder, as Windows packs one, and with its backslashes.
  std::vector<ZipFile> inFolder = files;
  for (ZipFile& f : inFolder) f.name = "Sharp Boards\\" + f.name;
  m = ReadZip(folder, Zip(inFolder));
  CHECK(m.fault.empty() && m.files == 2);

  // SSX Online takes outfits, boards and textures, but nothing that changes more of a game.
  CHECK(!m.onlyLooks && ReadZip(folder, Zip({{"mod.json", kDetails}, {"Outfits/Star/outfit.json", "{}"}})).onlyLooks);
  CHECK(ReadZip(folder, Zip({{"mod.json", kDetails}, {"boards/Star/board.json", "{}"}})).onlyLooks);
  CHECK(!ReadZip(folder, Zip({{"mod.json", kDetails}, {"Outfits/Star/outfit.json", "{}"}, {"Files/a.big", "x"}})).onlyLooks && !ReadZip(folder, Zip({{"mod.json", kDetails}})).onlyLooks);

  // Cut short or changed anywhere it is refused or read, and nothing worse.
  const std::string whole = Zip(files);
  for (size_t n = 0; n < whole.size(); n += 37) CHECK(!ReadZip(folder, whole.substr(0, n)).fault.empty());
  for (size_t n = 0; n < whole.size(); n += 11) {
    std::string changed = whole;
    changed[n] = static_cast<char>(changed[n] ^ 0xFF);
    CHECK(!ReadZip(folder, changed).name.empty());
  }
  platform::RemovePath(folder);
}

// What the Outfit Studio saves: whatever it is called, it has to be a mod that can be read again.
SSX_TEST(AnOutfitThatIsMadeIsAMod) {
  const std::string path = platform::JoinPath(Folder("made"), "made.zip");
  NewMod mod{.id = NewModId("Tester", "Mac \"Snow\" \xE9\x9B\xAA"), .gameId = "ssx", .name = "Mac \"Snow\" \xE9\x9B\xAA", .author = "Tester", .type = "outfit", .description = "Line\\"};
  mod.tags = {"Mac"};
  mod.files.push_back({"files/DATA/CHAR/TEXPS2/mac1_suit/0000.png", {1, 2, 3}});
  CHECK(WriteMod(path, mod));
  const WorkshopMod read = ReadMod(path);
  CHECK(read.fault.empty() && read.id == mod.id && read.gameId == "ssx" && read.name == mod.name && read.author == "Tester" && read.kind == ModKind::Outfit && read.files == 1 && read.tags == mod.tags);
  for (const char* name : {"", "\xE9\x9B\xAA", "- -", "A name that is much longer than any mod's id can be, whoever made it"}) CHECK(IsModId(NewModId(name, name)));
  CHECK(NewModId("a", "\xE9\x9B\xAA") != NewModId("a", "\xE5\xB1\xB1"));
}

SSX_TEST(HostileZipsAreRefused) {
  const std::string folder = Folder("hostile");
  const ZipFile details = {"mod.json", kDetails};
  for (const ZipFile& bad : std::vector<ZipFile>{{"../out.txt", "x"}, {"files/../../out.txt", "x"}, {"/out.txt", "x"}, {"C:/out.txt", "x"}, {"files\\..\\..\\out.txt", "x"}, {"files/a. ", "x"},
                                                 {"files//a", "x"}, {"files/\xFF", "x"}, {"MOD.JSON", "x"}, {"files/a", "x", false, 1}, {"files/a", "/etc/passwd", false, 0, 0xA1FF}}) {
    const WorkshopMod m = ReadZip(folder, Zip({details, bad}));
    CHECK(!m.fault.empty() && m.id == "zip:mod.zip");
  }
  // More than it says, or more than there may be, isn't unpacked.
  CHECK(!ReadZip(folder, Zip({{"mod.json", kDetails, true, 0, 0, 10}})).fault.empty());
  CHECK(!ReadZip(folder, Zip({{"mod.json", kDetails + std::string(1 << 20, ' '), true}})).fault.empty());

  // Details that are of no use, with the name still known where there is one.
  for (const char* bad : {"[]", "{\"format\": 1}", "{\"format\": 1, \"id\": \"Not An Id\", \"name\": \"N\", \"game\": \"ssx3\"}", "{\"format\": 1, \"id\": \"a.b\", \"name\": \"N\", \"game\": \"doom\"}",
                          "{\"format\": 1, \"id\": \"a.b\", \"name\": \" \", \"game\": \"ssx3\"}"}) {
    CHECK(!ReadZip(folder, Zip({{"mod.json", bad}})).fault.empty());
  }
  const WorkshopMod newer = ReadZip(folder, Zip({{"mod.json", "{\"format\": 3, \"id\": \"a.b\", \"name\": \"Newer\", \"game\": \"ssx3\"}"}}));
  CHECK(newer.name == "Newer" && newer.fault.find("newer version") != std::string::npos);
  platform::RemovePath(folder);
}

SSX_TEST(ThePlayersOrderOfModsHolds) {
  const auto mod = [](const char* id, const char* game, const char* fault = "") {
    WorkshopMod m;
    m.id = id, m.name = id, m.gameId = game, m.fault = fault;
    return m;
  };
  std::vector<WorkshopMod> mods = {mod("d", "ssx3"), mod("x", "tricky"), mod("zip:broken", "ssx3", "broken"), mod("a", "ssx3"), mod("b", "ssx3"), mod("c", "ssx3")};
  ArrangeMods(mods, "ssx3", {{"c", true}, {"gone", true}, {"a", false}});
  std::string order;
  for (const WorkshopMod& m : mods) order += m.id + (m.enabled ? "+ " : " ");
  CHECK_EQ(order, std::string("c+ x a b d zip:broken "));
  CHECK((ChoicesOf(mods, "ssx3") == std::vector<ModChoice>{{"c", true}, {"a", false}, {"b", false}, {"d", false}}));
  // What redoes a whole game goes to the top as it comes, and stays where the player moves it.
  const auto tagged = [&](const char* id, const char* tag) {
    WorkshopMod m = mod(id, "ssx3");
    m.tags = {tag};
    return m;
  };
  mods = {mod("a", "ssx3"), tagged("pack", kTexturePackTag), tagged("moved", kTexturePackTag), tagged("xbox", kXboxTag), mod("b", "ssx3")};
  ArrangeMods(mods, "ssx3", {{"b", true}, {"moved", true}});
  order.clear();
  for (const WorkshopMod& m : mods) order += m.id + (m.enabled ? "+ " : " ");
  CHECK_EQ(order, std::string("xbox pack b+ moved+ a "));
  // Edited by hand, what is wrong is left out.
  const Settings s = ParseSettings("mods.ssx3 = +a.b, c.d, -A, +../x, -e, +a.b,\nmods.No = +a\n");
  CHECK(s.mods.size() == 1 && s.mods.at("ssx3") == (std::vector<ModChoice>{{"a.b", true}, {"e", false}}));
}

SSX_TEST(ModsThatChangeTheSameAreFound) {
  using namespace launcher;
  // However a mod has it, it is the same place.
  CHECK_EQ(ChangedPlace("DATA/CHAR/MACTXP.BIG"), std::string("data/char/mactxp"));
  CHECK_EQ(ChangedPlace("Data/Char/MACTXP/board01.ssh/0002.png"), ChangedPlace("data/char/mactxp.big/board01/2.png"));
  CHECK_EQ(ChangedPlace("DATA/MODELS/SNOW/data/models/snow.ssh"), ChangedPlace("DATA/MODELS/SNOW.BIG/snow.ssh"));
  CHECK_EQ(ChangedPlace("DATA/MODELS/SNOW/data/models/snow/0001.png"), ChangedPlace("DATA/MODELS/SNOW/snow/0001.png"));
  // Texts and songs are told apart; a text may have lines of its own.
  const ModChanges texts = ChangedWithin("DATA/LOCALE/A.csv", "\xEF\xBB\xBFindex,hash,text\r\n1,,\"two\n3,,lines\"\r\n4,00AB,x\r\n");
  CHECK(texts == ModChanges({"data/locale/a.loc/1", "data/locale/a.loc/#00ab"}));
  CHECK(ChangedWithin("d/MUSIC.add.inf", " [Song]\nx=1\n[b]") == ModChanges({"d/music.inf/song", "d/music.inf/b"}));

  const auto mod = [](const char* id, ModChanges changes, bool on = true) {
    WorkshopMod m;
    m.id = m.name = id, m.gameId = "ssx3", m.enabled = on;
    m.changes = std::make_shared<const ModChanges>(std::move(changes));
    return m;
  };
  std::vector<WorkshopMod> mods = {mod("a.piece", {"x/arc/1", "x/arc/2"}), mod("b.whole", {"x/arc"}), mod("c.apart", {"x/arc2"}), mod("d.off", {"x/arc/1"}, false)};
  mods[2].requires_ = {"d.off", "e.gone"};
  ModRelating relating;
  std::vector<ModRelations> all = relating.Of(mods);
  CHECK(all[0].others.size() == 1 && all[0].others[0].wins && all[0].others[0].count == 2 && all[0].hidden);
  CHECK(all[1].others.size() == 1 && !all[1].others[0].wins && !all[1].hidden);
  CHECK(all[2].others.empty() && all[2].needs.size() == 2);
  CHECK(all[3].others.size() == 2 && !all[3].hidden);  // it would win
  std::swap(mods[0], mods[1]);
  all = relating.Of(mods);
  CHECK(!all[0].hidden && all[0].others[0].wins && !all[1].hidden);  // of the whole archive only a part is taken
  mods[1].pack = true;  // which goes with an archive that comes before it, but not with one that comes after
  all = relating.Of(mods);
  CHECK(all[0].others.empty() && all[1].others.empty());
  std::swap(mods[0], mods[1]);
  CHECK(relating.Of(mods)[0].hidden);
}

SSX_TEST(ModsAreAddedReplacedAndRemoved) {
  using What = ModLibrary::Done::What;
  const std::string folder = Folder("library"), from = platform::JoinPath(folder, "from");
  platform::CreateDirectories(from);
  const auto zip = [&](const char* file, const char* id, const char* version) {
    const std::string path = platform::JoinPath(from, file);
    platform::WriteFile(path, Zip({{"mod.json", std::string("{\"format\": 1, \"id\": \"") + id + "\", \"name\": \"N\", \"game\": \"ssx3\", \"version\": \"" + version + "\"}"}}));
    return path;
  };
  ModLibrary library(platform::JoinPath(folder, "Mods"), {"ssx3", "tricky"});
  const auto listed = [&] {
    library.Refresh();
    return Wait(library).mods;
  };
  CHECK(listed().empty());
  library.Add(zip("one.zip", "a.one", "1"), false);
  CHECK(library.Busy() && Wait(library).what == What::Added && !library.Busy());
  library.Add(zip("one.zip", "a.two", "1"), false);  // another mod in a file of the same name
  CHECK(Wait(library).mod.file == "one (2).zip");
  library.Add(zip("newer.zip", "a.one", "2"), false);
  const ModLibrary::Done asks = Wait(library);
  CHECK(asks.what == What::Exists && asks.had == "1" && asks.mod.version == "2" && listed().size() == 2);
  library.Add(asks.path, true);
  CHECK(Wait(library).what == What::Added);
  std::vector<WorkshopMod> mods = listed();
  CHECK(mods.size() == 2 && mods[0].file == "newer.zip" && mods[0].version == "2" && platform::PathExists(asks.path));

  // Put there by hand: broken, and the same mod twice.
  platform::WriteFile(platform::JoinPath(library.FolderOf("ssx3"), "zz.zip"), "junk");
  platform::CopyPath(asks.path, platform::JoinPath(library.FolderOf("ssx3"), "same.zip"));
  mods = listed();
  CHECK(mods.size() == 4 && mods[0].fault.empty() && mods[2].fault.find("newer.zip") != std::string::npos && !mods[3].fault.empty());

  // As a folder, for who makes one: it is copied whole, stands in for a zip of the same mod, and isn't deleted.
  const std::string made = platform::JoinPath(from, "being made");
  platform::CreateDirectories(platform::JoinPath(made, "files/DATA"));
  platform::WriteFile(platform::JoinPath(made, "mod.json"), "{\"format\": 1, \"id\": \"a.made\", \"name\": \"Made\", \"game\": \"tricky\"}");
  platform::WriteFile(platform::JoinPath(made, "files/DATA/a.txt"), "a");
  library.Add(made, false);
  CHECK(Wait(library).what == What::Added);
  const std::vector<WorkshopMod> withFolder = listed();
  CHECK(withFolder.size() == 5 && withFolder[4].folder && withFolder[4].fault.empty() && withFolder[4].files == 1);
  library.Add(made, true);
  CHECK(Wait(library).what == What::Refused);
  platform::WriteFile(platform::JoinPath(library.FolderOf("tricky"), "being made/files/DATA/a.txt"), "changed");
  CHECK(listed()[4].stamp != withFolder[4].stamp);
  library.Remove("tricky", "being made");
  CHECK(Wait(library).what == What::NotRemoved && listed().size() == 5);
  platform::RemovePath(library.FolderOf("tricky"));

  platform::WriteFile(platform::JoinPath(from, "bad.zip"), "junk");
  library.Add(platform::JoinPath(from, "bad.zip"), false);
  CHECK(Wait(library).what == What::Refused);
  for (const WorkshopMod& m : mods) {
    library.Remove(m.gameId, m.file);
    CHECK(Wait(library).what == What::Removed);
  }
  CHECK(listed().empty());
  platform::RemovePath(folder);
}

SSX_TEST(ModPicturesStayWithinTheMemory) {
  const std::string folder = Folder("pictures"), file = platform::JoinPath(folder, "big.png"), bad = platform::JoinPath(folder, "bad.png");
  std::vector<u8> pixels(256 * 128 * 4, 200);
  int size = 0;
  unsigned char* const made = stbi_write_png_to_mem(pixels.data(), 256 * 4, 256, 128, 4, &size);
  platform::CreateDirectories(folder);
  CHECK(platform::WriteFile(file, std::string(reinterpret_cast<char*>(made), static_cast<size_t>(size))) && platform::WriteFile(bad, "junk"));
  free(made);
  const auto load = [](host::PictureLoader& loader, host::PictureRequest request) {
    host::LoadedPicture p;
    loader.Ask(std::move(request));
    loader.Wait(20000);
    CHECK(loader.Take(p));
    return p;
  };
  // With room for it, at its own size, the edge repeated where the game's picture didn't fill its texture.
  host::PictureLoader wide(u64{1} << 30, true);
  host::LoadedPicture p = load(wide, {1, file, 1.0f, 0.5f, 0.5f, 64});
  CHECK(p.width == 256 && p.height == 256 && p.pixels.size() == 256 * 256 * 4 && p.pixels[0] == 200 && p.pixels[3] == 100 && p.pixels.back() == 100);
  CHECK(load(wide, {2, bad, 1, 1, 1, 64}).pixels.empty());
  // Without, smaller, and in the end the size of the game's own.
  const u64 room = host::PictureLoader::Bytes(256, 128) * 32;
  host::PictureLoader narrow(room, true);
  CHECK_EQ(load(narrow, {1, file, 1, 1, 1, 32}).width, 256u);
  CHECK_EQ(load(narrow, {2, file, 1, 1, 1, 32}).width, 128u);
  narrow.Forget(2, host::PictureLoader::Bytes(128, 64));
  narrow.Forget(1, host::PictureLoader::Bytes(256, 128));
  CHECK_EQ(load(narrow, {3, file, 1, 1, 1, 32}).width, 256u);
  host::PictureLoader none(0, true);
  CHECK_EQ(load(none, {1, file, 1, 1, 1, 32}).width, 32u);

  // Laid over the game's own: as much as it is solid, or all of it with its alpha.
  host::PictureRequest over{5, "", 1, 1, 0.5f, 64, {{file, false}}, 1.0f, {64, 32, std::vector<u8>(64 * 32 * 4, 100)}};
  p = load(wide, over);
  CHECK(p.width == 256 && p.height == 128 && p.pixels[0] == 178 && p.pixels[3] == 100);
  over.ticket = 6, over.layers = {{bad, true}, {file, true}};
  p = load(wide, over);
  CHECK(p.width == 256 && p.pixels[0] == 200 && p.pixels[3] == 100);

  // Packed ahead: much the same colours, all levels, and a file that is cut short is refused.
  Image image{256, 128, {}};
  for (u32 y = 0; y < 128; ++y) {
    for (u32 x = 0; x < 256; ++x) image.rgba.insert(image.rgba.end(), {static_cast<u8>(x), static_cast<u8>(y * 2), static_cast<u8>(255 - x), static_cast<u8>(x < 128 ? 255 : 0)});
  }
  std::vector<u8> packed = PackImage(image, 128);
  const std::string dds = platform::JoinPath(folder, "big.dds");
  CHECK(platform::WriteFile(dds, std::string(packed.begin(), packed.end())));
  p = load(wide, {3, dds, 1, 1, 0.5f, 64});
  CHECK(p.width == 256 && p.packedLevels == 6 && p.pixels.size() == packed.size() - kPackedHeader);
  Image back;
  UnpackImage(p.pixels, 256, 128, back);
  int worst = 0;
  for (size_t i = 0; i < back.rgba.size(); ++i) worst = std::max(worst, std::abs(int{back.rgba[i]} - (i % 4 == 3 ? (image.rgba[i] == 255 ? 128 : 0) : int{image.rgba[i]})));
  CHECK(worst <= 6);
  // Where the device doesn't take them, or the game's picture fills only a part, it is unpacked.
  host::PictureLoader plain(u64{1} << 30, false);
  CHECK(load(plain, {1, dds, 1, 1, 0.5f, 64}).pixels == back.rgba);
  CHECK_EQ(load(narrow, {4, dds, 1, 1, 1, 32}).packedLevels, 6u);  // a quarter of the memory
  packed.pop_back();
  CHECK(platform::WriteFile(dds, std::string(packed.begin(), packed.end())));
  CHECK(load(wide, {5, dds, 1, 1, 1, 64}).pixels.empty());
  platform::RemovePath(folder);
}

SSX_TEST(OnlyFairPngsAreRead) {
  std::vector<u8> pixels(6 * 4 * 4);
  for (size_t i = 0; i < pixels.size(); ++i) pixels[i] = static_cast<u8>(i * 5 + 40);
  int size = 0;
  unsigned char* const made = stbi_write_png_to_mem(pixels.data(), 6 * 4, 6, 4, 4, &size);
  std::vector<u8> png(made, made + size);
  free(made);
  Image image;
  CHECK(platform::DecodePng(png, 4096, image) && image.width == 6 && image.height == 4 && image.rgba == pixels);
  CHECK(!platform::DecodePng(png, 5, image) && image.Empty());
  for (size_t n = 0; n < png.size(); ++n) platform::DecodePng(std::span<const u8>(png).first(n), 4096, image);
  png[16] = 0x7F;  // a picture that says it is huge
  CHECK(!platform::DecodePng(png, 4096, image));
}

namespace {

// What the game would read of a file that mods change, by the list; empty for one they don't.
std::string Overlaid(const std::string& list, const std::string& path) {
  std::vector<u8> text;
  port::ModList mods;
  CHECK(platform::ReadFile(list, text) && port::read_mod_list(std::string(text.begin(), text.end()), mods));
  for (const port::ModFile& f : mods.files) {
    if (f.path != path) continue;
    std::string out(f.size, '\0');
    for (const port::ModPiece& p : f.pieces) {
      std::vector<u8> from;
      CHECK(platform::ReadFile(p.path, from) && p.offset + p.size <= from.size() && p.at + p.size <= f.size);
      std::copy_n(from.begin() + static_cast<std::ptrdiff_t>(p.offset), p.size, out.begin() + static_cast<std::ptrdiff_t>(p.at));
    }
    return out;
  }
  return {};
}

std::span<const u8> AsBytes(const std::string& s) { return {reinterpret_cast<const u8*>(s.data()), s.size()}; }

// A file in an archive ("(none)": there is none).
std::string InBig(const std::string& big, const char* name) {
  std::vector<games::common::BigMember> members;
  CHECK(games::common::ReadBigArchive(AsBytes(big), members) || games::common::ReadC0fbArchive(AsBytes(big), members));
  const games::common::BigMember* const m = games::common::FindBigMember(members, name);
  return m ? big.substr(m->offset, m->size) : "(none)";
}

std::string BigEndian(u64 v, int bytes) {
  std::string s;
  while (bytes-- > 0) s += static_cast<char>(v >> (8 * bytes));
  return s;
}
std::string LittleEndian(u64 v, int bytes) {
  std::string s;
  for (int i = 0; i < bytes; ++i) s += static_cast<char>(v >> (8 * i));
  return s;
}

// A BIGF archive, or one of the older kind, whose files follow the table with no room between.
std::string Big(const std::vector<std::pair<std::string, std::string>>& files, bool old = false) {
  const int width = old ? 3 : 4;
  size_t table = old ? 6 : 16;
  for (const auto& [name, data] : files) table += 2 * static_cast<size_t>(width) + name.size() + 1;
  std::string entries, bodies;
  for (const auto& [name, data] : files) {
    entries += BigEndian(table + bodies.size(), width) + BigEndian(data.size(), width) + name + '\0';
    bodies += data;
  }
  return (old ? "\xC0\xFB" + BigEndian(table - 4, 2) + BigEndian(files.size(), 2) : "BIGF" + LittleEndian(table + bodies.size(), 4) + BigEndian(files.size(), 4) + BigEndian(table, 4)) + entries + bodies;
}

// A texture file of 8x8 pictures of 32-bit colour, the second one packed.
std::string Shapes() {
  std::string pictures[2], file = "SHPS" + LittleEndian(0, 4) + LittleEndian(2, 4) + "GIMX";
  for (int i = 0; i < 2; ++i) {
    std::string pixels(8 * 8 * 4, static_cast<char>('a' + i));
    if (i == 1) {
      const std::vector<u8> packed = games::common::RefPackCompress(AsBytes(pixels));
      pixels.assign(packed.begin(), packed.end());
    }
    pictures[i] = static_cast<char>(i == 1 ? 0x85 : 5) + LittleEndian(pixels.size() + 16, 3) + LittleEndian(8, 2) + LittleEndian(8, 2) + std::string(8, '\0') + pixels + "p" + std::string(3, '\0') + "name" + '\0';
  }
  file += "one " + LittleEndian(32, 4) + "two " + LittleEndian(32 + pictures[0].size(), 4) + pictures[0] + pictures[1];
  return file;
}

}  // namespace

SSX_TEST(ModsLieOverTheInstall) {
  const std::string folder = Folder("overlay");
  const auto put = [&](const std::string& path, const std::string& data) {
    const std::string full = platform::JoinPath(folder, path);
    platform::CreateDirectories(full.substr(0, full.find_last_of("/\\")));
    CHECK(platform::WriteFile(full, data));
  };
  std::vector<u8> pixels(16 * 16 * 4, 200);
  int size = 0;
  unsigned char* const made = stbi_write_png_to_mem(pixels.data(), 16 * 4, 16, 16, 4, &size);
  const std::string png(reinterpret_cast<char*>(made), static_cast<size_t>(size));
  free(made);
  const std::vector<u8> packed = games::common::RefPackCompress(AsBytes(std::string(300, 'k')));

  put("install/DATA/PLAIN.TXT", "plain");
  put("install/DATA/KEEP.TXT", "keep");
  put("install/DATA/TEX.SSH", Shapes());
  put("install/DATA/CHAR.BIG", Big({{"a.txt", "aaaa"}, {"sub\\b.txt", "bb"}, {"tex.ssh", Shapes()}, {"packed.txt", std::string(packed.begin(), packed.end())}}));
  put("install/DATA/OLD.BIG", Big({{"a.txt", "aaaa"}, {"data/c.txt", "bb"}}, true));
  put("install/DATA/WORLD.BIG", Big({{"data/world.ssb", "a stream"}, {"data/world.sdb", "its index"}}));
  put("install/DATA/WHOLE.BIG", Big({{"a.txt", "aaaa"}, {"b.txt", "bb"}}));

  put("one/data/plain.txt", "changed by the first");
  put("one/DATA/new.txt", "new");
  put("one/DATA/CHAR/A.TXT", "a longer one");
  put("one/DATA/CHAR/sub/b.txt", "first");
  put("one/DATA/CHAR/sub/added.txt", "added");
  put("one/DATA/CHAR/packed.txt", std::string(5000, 'n'));
  put("one/DATA/CHAR/tex/0001.png", png);
  put("one/DATA/CHAR/tex/0009.png", png);
  put("one/DATA/OLD.BIG/C.TXT", "in a folder named in full");
  put("one/DATA/TEX.SSH/0000.png", png);
  put("one/DATA/NONE/0000.png", png);
  put("one/DATA/WORLD/textures/0123.png", png);
  put("one/DATA/WHOLE/a.txt", "gone with the whole one after it");
  put("two/DATA/PLAIN.TXT", "changed by the second");
  put("two/DATA/CHAR/sub/b.txt", "second");
  put("two/DATA/TEX/0001.png", "not a png");
  put("two/DATA/WHOLE.BIG", Big({{"a.txt", "whole"}, {"c.txt", "cc"}}));
  put("two/DATA/WHOLE/c.txt", "and into it");
  put("out/x", "");

  games::common::ModOverlay result;
  std::string error;
  const std::string out = platform::JoinPath(folder, "out"), list = platform::JoinPath(out, "files.txt");
  CHECK(games::common::BuildModOverlay(platform::JoinPath(folder, "install"), {platform::JoinPath(folder, "one"), platform::JoinPath(folder, "two")}, out, result, error));
  CHECK_EQ(result.pictures, 4);
  // One for a streamed course goes by its number, and leaves the archive alone.
  std::vector<u8> listed;
  port::ModList mods;
  CHECK(platform::ReadFile(list, listed) && port::read_mod_list(std::string(listed.begin(), listed.end()), mods));
  CHECK(mods.numbered.size() == 1 && mods.numbered[0].number == 123 && mods.numbered[0].archive == "data/world.big" && Overlaid(list, "data/world.big").empty());
  CHECK_EQ(result.notes.size(), size_t{3});  // no such picture, no such file, not a PNG
  CHECK_EQ(Overlaid(list, "data/plain.txt"), std::string("changed by the second"));
  CHECK_EQ(Overlaid(list, "data/new.txt"), std::string("new"));
  CHECK(Overlaid(list, "data/keep.txt").empty());

  const std::string big = Overlaid(list, "data/char.big");
  CHECK_EQ(InBig(big, "a.txt"), std::string("a longer one"));
  CHECK_EQ(InBig(big, "sub/b.txt"), std::string("second"));
  CHECK_EQ(InBig(big, "sub/added.txt"), std::string("added"));
  std::vector<u8> unpacked;
  CHECK(games::common::RefPackDecompress(AsBytes(InBig(big, "packed.txt")), unpacked) && unpacked == std::vector<u8>(5000, 'n'));
  const std::string old = Overlaid(list, "data/old.big");
  CHECK_EQ(InBig(old, "a.txt"), std::string("aaaa"));
  CHECK_EQ(InBig(old, "data/c.txt"), std::string("in a folder named in full"));
  const std::string whole = Overlaid(list, "data/whole.big");
  CHECK_EQ(InBig(whole, "a.txt"), std::string("whole"));
  CHECK_EQ(InBig(whole, "c.txt"), std::string("and into it"));
  CHECK_EQ(InBig(whole, "b.txt"), std::string("(none)"));

  // The pictures: the one that is replaced has a mark in its pixels, and the other is as it was.
  for (const auto& [file, marked] : {std::pair{Overlaid(list, "data/tex.ssh"), size_t{0}}, {InBig(big, "tex.ssh"), size_t{1}}}) {
    std::vector<games::common::ShapeImage> shapes;
    CHECK(games::common::ReadShapeFile(AsBytes(file), shapes) && shapes.size() == 2);
    const auto u32At = [&](size_t at) { return static_cast<size_t>(static_cast<u8>(file[at])) | static_cast<size_t>(static_cast<u8>(file[at + 1])) << 8; };
    for (size_t i = 0; i < 2; ++i) {
      const size_t at = u32At(16 + i * 8 + 4);
      std::vector<u8> texels(AsBytes(file).begin() + static_cast<std::ptrdiff_t>(at) + 16, AsBytes(file).end());
      if (i == 1) {
        std::vector<u8> plain;
        CHECK(games::common::RefPackDecompress(texels, plain));
        texels = plain;
      }
      CHECK((port::read_picture_mark(texels.data()) != 0) == (i == marked));
      CHECK_EQ(int{texels[100]}, i == 0 ? int{'a'} : int{'b'});
      CHECK_EQ(shapes[i].longName, std::string("name"));
    }
  }

  // Outfits: a good one, and some that are left out.
  put("install/DATA/CHAR/TEXPS2.BIG", Big({{"data/char/mac1_suit.ssh", Shapes()}, {"data/char/mac1_bord.ssh", Shapes()}}));
  put("wear/Star/OUTFIT.json", "{\"name\": \"Star\\n\", \"character\": \"mac\"}");
  put("wear/Star/suit.PNG", png);
  put("wear/Broken/outfit.json", "{\"name\": ");
  put("wear/Nobody/outfit.json", "{\"name\": \"x\", \"character\": \"..\"}");
  put("wear/Bare/outfit.json", "{\"name\": \"x\", \"character\": \"Mac Fraser\"}");
  put("wear/Fake/outfit.json", "{\"name\": \"x\", \"character\": \"Mac\"}");
  put("wear/Fake/Suit.png", "not a png");
  put("ride/Checks/Board.JSON", "{\"name\": \"Checks\", \"type\": \"alpine\"}");
  put("ride/Checks/board.png", png);
  put("ride/Wheels/board.json", "{\"name\": \"x\", \"type\": \"skate\"}");
  put("ride/Wheels/Board.png", png);
  put("ride/Bare/board.json", "{\"name\": \"x\", \"type\": \"BX\"}");
  const games::common::ModOutfits outfits{{{{"mac", "Mac Fraser"}}, "data/char/texps2.big", {{"Suit", "suit", true}}, {"BX", "Freestyle", "Alpine"}, false, {}, "mac1_bord"},
                                          {{"a-mod", platform::JoinPath(folder, "wear")}},
                                          {{"a-mod", platform::JoinPath(folder, "ride")}}};
  CHECK(games::common::BuildModOverlay(platform::JoinPath(folder, "install"), {}, out, result, error, nullptr, &outfits));
  CHECK(platform::ReadFile(list, listed) && port::read_mod_list(std::string(listed.begin(), listed.end()), mods));
  CHECK(mods.outfits.size() == 1 && mods.outfits[0].character == "mac" && mods.outfits[0].id == "a-mod/star" && mods.outfits[0].wears.size() == 1);
  if (mods.outfits.size() == 1) CHECK(InBig(Overlaid(list, "data/char/texps2.big"), mods.outfits[0].wears.begin()->second.c_str()).starts_with("SHPS"));

  CHECK(mods.boards.size() == 1 && mods.boards[0].type == 2 && mods.boards[0].id == "a-mod/checks" && mods.boards[0].name == "Checks");
  if (mods.boards.size() == 1) CHECK(InBig(Overlaid(list, "data/char/texps2.big"), mods.boards[0].file.c_str()).starts_with("SHPS"));

  // Where each piece is chosen, an outfit is one of those, painted, and nothing of the game's changes.
  put("pieces/Star/outfit.json", "{\"name\": \"Star\", \"character\": \"mac\", \"piece\": 75}");
  put("pieces/Star/piece.PNG", png);
  put("pieces/Star/Icon.png", png);
  put("pieces/None/outfit.json", "{\"name\": \"None\", \"character\": \"mac\", \"piece\": \"75\"}");
  put("pieces/None/Piece.png", png);
  put("over/Deck/board.json", "{\"name\": \"Deck\", \"type\": \"skateboard deck\"}");
  put("over/Deck/Board.png", png);
  const games::common::ModOutfits pieces{{{{"mac", "Mac Fraser"}}, "data/char/texps2.big", {{"Piece", "piece"}}, {"Snowboard", "Skateboard Deck"}, true, [](const games::common::FoundBoard& b) { return b.name + " icon"; }, {}},
                                         {{"b-mod", platform::JoinPath(folder, "pieces")}}, {{"b-mod", platform::JoinPath(folder, "over")}}};
  mods = {};
  CHECK(games::common::BuildModOverlay(platform::JoinPath(folder, "install"), {}, out, result, error, nullptr, &pieces));
  CHECK(platform::ReadFile(list, listed) && port::read_mod_list(std::string(listed.begin(), listed.end()), mods));
  CHECK(mods.outfits.empty() && mods.files.empty() && mods.items.size() == 1);
  if (mods.items.size() == 1) CHECK(mods.items[0].character == "mac" && mods.items[0].piece == 75 && mods.items[0].id == "b-mod/star" && mods.items[0].name == "Star" && mods.items[0].own("paint") && std::string(mods.items[0].own("paint")).ends_with("piece.PNG") && mods.items[0].own("icon") && !mods.items[0].own("model"));
  CHECK(mods.boards.size() == 1 && mods.boards[0].type == 1 && mods.boards[0].file.ends_with("Board.png") && mods.boards[0].icon == "Deck icon");
  std::vector<std::string> notes;
  const std::vector<games::common::FoundOutfit> found = games::common::FindOutfits(pieces.rules, pieces.folders[0], notes);
  CHECK(found.size() == 1 && found[0].piece == 75 && found[0].pictures.size() == 1 && found[0].pictures[0].second.ends_with("piece.PNG") && found[0].icon.ends_with("Icon.png") && notes.size() == 1);

  // Maps of a texture that gets a picture and of one that keeps its own, whose pixels are put back; and how bright a picture is to be.
  put("maps/DATA/TEX/0000.png", png);
  put("maps/DATA/TEX/0000_b.png", png);
  put("maps/DATA/TEX/0001_g.png", png);
  games::common::ModFiles maps{platform::JoinPath(folder, "maps")};
  maps.white = [](const std::string& archive, const std::string& file) { return archive.empty() && file == "data/tex.ssh" ? 128 : 255; };
  mods = {};
  CHECK(games::common::BuildModOverlay(platform::JoinPath(folder, "install"), {maps}, out, result, error));
  CHECK(platform::ReadFile(list, listed) && port::read_mod_list(std::string(listed.begin(), listed.end()), mods) && mods.pictures.size() == 2);
  int kept = 0;
  for (const port::ModPicture& p : mods.pictures) {
    if (!p.path.empty()) {
      CHECK(p.bump.ends_with("0000_b.png") && p.gloss.empty() && p.brightness > 0.50f && p.brightness < 0.51f);
      continue;
    }
    ++kept;
    CHECK(p.bump.empty() && p.gloss.ends_with("0001_g.png") && std::all_of(std::begin(p.own), std::end(p.own), [](u8 b) { return b == 'b'; }));
  }
  CHECK_EQ(kept, 1);

  // A damaged archive or texture file is left alone.
  put("install/DATA/CHAR.BIG", "BIGF" + std::string(12, '\xFF'));
  put("install/DATA/TEX.SSH", "SHPS" + LittleEndian(0, 4) + LittleEndian(5, 4) + "GIMX" + std::string(40, '\x7F'));
  CHECK(games::common::BuildModOverlay(platform::JoinPath(folder, "install"), {platform::JoinPath(folder, "one")}, out, result, error));
  CHECK(Overlaid(list, "data/char.big").empty() && Overlaid(list, "data/plain.txt") == "changed by the first");
  platform::RemovePath(folder);
}

namespace {

// Texts as the games have them; with hashes where there are any.
std::string Loc(const std::vector<std::string>& texts, const std::vector<u32>& hashes) {
  std::string table = "LOCT" + LittleEndian(16, 4) + LittleEndian(1, 4) + LittleEndian(0, 4), offsets, all;
  for (size_t i = 0; i < hashes.size(); ++i) table += LittleEndian(hashes[i], 4) + LittleEndian(i, 4);
  if (hashes.empty()) table.clear();
  for (const std::string& text : texts) {
    offsets += LittleEndian(16 + 4 * texts.size() + all.size(), 4);
    for (const char c : text) all += c, all += '\0';
    all += std::string(4, '\0');
  }
  return "LOCH" + LittleEndian(20, 4) + LittleEndian(0, 4) + LittleEndian(1, 4) + LittleEndian(20 + table.size(), 4) + table + "LOCL" + LittleEndian(16 + offsets.size() + all.size(), 4) +
         LittleEndian(0, 4) + LittleEndian(texts.size(), 4) + offsets + all;
}

std::string TextsOf(const std::string& loc) {
  games::common::LocFile file;
  if (!games::common::ReadLoc(AsBytes(loc), file)) return "(damaged)";
  std::string all;
  for (const auto& t : file.texts) all += t.text + "|";
  return all;
}

}  // namespace

SSX_TEST(TextsAndSongsAreChangedOneByOne) {
  using namespace games::common;
  const std::string loc = Loc({"Start", "Say \"go\", now", "End"}, {7, 9, 0x3F691951});
  LocFile file;
  CHECK(ReadLoc(AsBytes(loc), file) && file.hashed && file.texts.size() == 3);
  const std::string csv = LocToCsv(file);
  CHECK(csv.find("1,0x00000009,\"Say \"\"go\"\", now\"\r\n") != std::string::npos);
  const auto with = [&](std::string_view table, int useless) {
    std::vector<u8> bytes(loc.begin(), loc.end());
    CHECK_EQ(ApplyLocCsv(bytes, file, table), useless);
    return TextsOf(std::string(bytes.begin(), bytes.end()));
  };
  CHECK_EQ(with(csv, 0), std::string("Start|Say \"go\", now|End|"));
  CHECK_EQ(with("index,hash,text\n0,,D\xC3\xA9part\n99,0x3F691951,\"Two\nlines, \"\"here\"\"\"\n", 0), std::string("D\xC3\xA9part|Say \"go\", now|Two\nlines, \"here\"|"));
  CHECK_EQ(with("0;;Los\n5;;nowhere\n1;0x8;no such hash\n", 2), std::string("Los|Say \"go\", now|End|"));  // as Excel has it in some countries
  CHECK_EQ(with("not a table", -1), std::string("Start|Say \"go\", now|End|"));
  for (size_t cut = 0; cut < loc.size(); cut += 3) {  // damaged ones are refused or read, and no more
    std::vector<u8> bytes(loc.begin(), loc.begin() + static_cast<std::ptrdiff_t>(cut));
    ApplyLocCsv(bytes, file, csv);
  }

  const std::string songs = AddSongs("#one\r\n[Deep]\r\n BPM = 1\r\n[charsel]\r\n X = 1\r\n", "## new\n[New]\nBPM = 5\n\n# old\n[deep]\nBPM = 2\n");
  CHECK_EQ(songs, std::string("#one\r\n[deep]\r\nBPM = 2\r\n\r\n[New]\r\nBPM = 5\r\n\r\n[charsel]\r\n X = 1\r\n"));
  CHECK_EQ(AddToPlaylist("[SSX Mix]\r\nSONG = \"Deep\"\r\n\r\n", "SONG=\"deep\"\nSONG = \"New\"\n"), std::string("[SSX Mix]\r\nSONG = \"Deep\"\r\nSONG = \"New\"\r\n"));
}

SSX_TEST(ModsForSsxModManagerAreConverted) {
  const std::string folder = Folder("manager"), zip = platform::JoinPath(folder, "out.zip"), mod = platform::JoinPath(folder, "mod");
  const auto put = [&](const std::string& path, const std::string& data) {
    const std::string full = platform::JoinPath(folder, path);
    platform::CreateDirectories(full.substr(0, full.find_last_of("/\\")));
    CHECK(platform::WriteFile(full, data));
  };
  using games::common::ManagerMod;
  std::string why;
  const auto convert = [&](const std::string& path) { return why.clear(), games::common::ConvertManagerMod(path, zip, why); };
  const auto overlay = [&](const char* files) {  // as the game would get it
    const std::string out = platform::JoinPath(folder, "overlay");
    vfs::ZipReader reader;
    CHECK(reader.Open(zip, why));
    platform::RemovePath(platform::JoinPath(folder, "unpacked"));
    std::vector<u8> bytes;
    int count = 0;
    for (const auto& e : reader.Entries()) {
      if (!e.name.starts_with("files/")) continue;
      CHECK(reader.Read(e, 1 << 20, bytes));
      put("unpacked/" + e.name.substr(6), std::string(bytes.begin(), bytes.end()));
      ++count;
    }
    CHECK_EQ(std::to_string(count), std::string(files));
    platform::RemovePath(out);
    platform::CreateDirectories(out);
    games::common::ModOverlay result;
    CHECK(games::common::BuildModOverlay(platform::JoinPath(folder, "install"), {platform::JoinPath(folder, "unpacked")}, out, result, why) && result.notes.empty());
    return platform::JoinPath(out, "files.txt");
  };
  put("install/DATA/CHAR/MDLPS2.BIG", Big({{"data/char/mac.mpf", "old"}, {"data/char/zoe.mpf", "zoe"}}));
  put("install/DATA/MODELS/SNOW.BIG", Big({{"data/models/snow.pbd", "old"}}, true));
  put("install/DATA/AUDIO/MUSIC.BIG", Big({{"data\\audio\\go.mus", "go"}}));
  put("install/DATA/AUDIO/MUSIC2.BIG", Big({{"data\\audio\\yellow.mus", "yellow"}}));
  put("install/DATA/LANG/A.LOC", Loc({"one", "two"}, {}));
  put("install/DATA/CONFIG/PLAYLIST.INF", "SONG = \"Go\"\r\n");

  // One whose files lie over the unpacked game.
  const std::string info = "{\"ModPackVersion\": 3, \"Name\": \"Snow's Up!\", \"Game\": 2, \"Description\": \"Two\nlines\", \"Version\": \"v1.2\", \"Author\": \"Sam, Lee\", \"DownloadLink\": null, \"Tags\": null}";
  put("mod/ModInfo.json", info);
  put("mod/PCSX2Patch.txt", "x");
  CHECK(convert(mod) == ManagerMod::Refused && why.find("PCSX2") != std::string::npos);
  put("mod/data/models/snow.pbd", "new");
  put("mod/Snow by Sam.zip", "x");
  CHECK(convert(mod) == ManagerMod::Converted);
  const WorkshopMod m = ReadMod(zip);
  CHECK_EQ(m.fault, std::string());
  CHECK(m.id == "sam.snows-up" && m.gameId == "tricky" && m.name == "Snow's Up!" && m.version == "1.2" && m.kind == launcher::ModKind::Level && m.about == "Two lines" && m.files == 1);
  CHECK_EQ(InBig(Overlaid(overlay("1"), "data/models/snow.big"), "data/models/snow.pbd"), std::string("new"));
  // The same as a course of its own, where the game can have those.
  games::common::LevelRules rules;
  rules.courses = {{"snow", "Snowdream", ""}}, rules.folder = "data/models/";
  CHECK(games::common::ConvertManagerMod(mod, zip, why, {{"tricky", rules}}) == ManagerMod::Converted && ReadMod(zip).levels == 1 && ReadMod(zip).changes->empty());
  {
    vfs::ZipReader levels;
    CHECK(levels.Open(zip, why) && std::any_of(levels.Entries().begin(), levels.Entries().end(), [](const auto& e) { return e.name == "Levels/Snow's Up!/snow.pbd"; }));
  }

  put("board.zip", Zip({{"ModInfo.json", info}, {"ModInstructions.txt", "Big Insert,Mod\\M,Game\\DATA\\CHAR\\MDLPS2.BIG\r\n"}, {"M/DATA/CHAR/board.mpf", "new"}, {"M/DATA/CHAR/mac1_bord.ssh", "new"}}));
  CHECK(convert(platform::JoinPath(folder, "board.zip")) == ManagerMod::Converted);
  CHECK(ReadMod(zip).kind == launcher::ModKind::Board);

  // One with instructions, in a zip with everything in one folder.
  const std::string steps =
      "Big Insert,Mod\\MDL,Game\\DATA\\CHAR\\MDLPS2.BIG\r\nBig Extract,Game\\DATA\\AUDIO\\MUSIC.BIG,Game\\DATA\\Songs\r\nCopy,Mod\\MUS,Game\\DATA\\Songs\r\n"
      "BigF Make,Game\\DATA\\Songs,Game\\DATA\\AUDIO\\MUSIC.BIG\r\nDelete,Game\\DATA\\Songs,\r\nLoc Insert,Mod\\t.txt,Game\\DATA\\LANG\\A.LOC\r\nSSX3 Playlist Insert,Mod\\p.inf,Game\\DATA\\CONFIG\\playlist.inf\r\n\r\n";
  const std::vector<ZipFile> files = {{"My Mod/ModInfo.json", info}, {"My Mod/ModInstructions.txt", steps}, {"My Mod/MDL/DATA/CHAR/mac.mpf", "new"}, {"My Mod/MUS/yellow.mus", "blue"}, {"My Mod/MUS/new.mus", "new"},
                                      {"My Mod/t.txt", "###1###\r\nzwei"}, {"My Mod/p.inf", "SONG = \"New\"\n"}};
  put("mod.zip", Zip(files));
  CHECK(convert(platform::JoinPath(folder, "mod.zip")) == ManagerMod::Converted);
  const std::string list = overlay("5");
  const std::string models = Overlaid(list, "data/char/mdlps2.big"), one = Overlaid(list, "data/audio/music.big"), two = Overlaid(list, "data/audio/music2.big");
  CHECK(InBig(models, "data/char/mac.mpf") == "new" && InBig(models, "data/char/zoe.mpf") == "zoe");
  CHECK(InBig(one, "data/audio/yellow.mus") == "(none)" && InBig(two, "data/audio/yellow.mus") == "blue");  // in the half that has it
  CHECK(InBig(one, "data/audio/new.mus") == "new" && InBig(two, "data/audio/new.mus") == "new");
  CHECK_EQ(TextsOf(Overlaid(list, "data/lang/a.loc")), std::string("one|zwei|"));
  CHECK_EQ(Overlaid(list, "data/config/playlist.inf"), std::string("SONG = \"Go\"\r\nSONG = \"New\"\r\n"));

  // What can't be done is said, and never half done.
  put("mod/ModInstructions.txt", "Copy,Game\\DATA\\a.txt,Game\\DATA\\b.txt");
  CHECK(convert(mod) == ManagerMod::Refused);
  put("mod/ModInstructions.txt", "Copy,Mod\\data,Game\\..\\..\\data");  // out of the folder: the zip that comes of it isn't read
  CHECK(convert(mod) != ManagerMod::Converted || !ReadMod(zip).fault.empty());
  put("mod/ModInfo.json", "{\"ModPackVersion\": 9, \"Name\": \"a\", \"Game\": 2}");
  CHECK(convert(mod) == ManagerMod::Refused);
  platform::RemovePath(platform::JoinPath(mod, "ModInfo.json"));
  CHECK(convert(mod) == ManagerMod::NotOne);
  platform::RemovePath(folder);
}

SSX_TEST(A7zIsRead) {
  // Two files, packed as one with LZMA2.
  std::vector<u8> bytes = {55,122,188,175,39,28,0,4,74,98,83,47,42,0,0,0,0,0,0,0,94,0,0,0,0,0,0,0,106,210,151,187,224,2,250,0,34,93,0,41,155,137,231,168,23,153,195,5,131,43,127,67,191,15,73,118,221,93,123,252,219,76,220,125,121,190,201,175,58,210,0,2,82,0,1,4,6,0,1,9,42,0,7,11,1,0,1,33,33,1,8,12,130,251,0,8,13,2,9,130,248,10,1,59,0,153,99,14,132,79,203,0,0,5,2,17,49,0,109,0,111,0,100,0,47,0,111,0,110,0,101,0,46,0,116,0,120,0,116,0,0,0,109,0,111,0,100,0,47,0,116,0,119,0,111,0,46,0,116,0,120,0,116,0,0,0,0,0};
  const std::string folder = Folder("seven"), path = platform::JoinPath(folder, "a.7z");
  std::string error;
  const auto read = [&](const std::vector<u8>& file, std::vector<std::string>& out) {
    platform::WriteFile(path, {reinterpret_cast<const char*>(file.data()), file.size()});
    vfs::SevenZipReader zip;
    return zip.Open(path, error) && zip.ReadAll([](const auto&) { return true; }, [&](const auto& e, std::span<const u8> d) { return out.push_back(e.name + ":" + std::string(d.begin(), d.end())), true; }, error);
  };
  std::vector<std::string> files;
  CHECK(read(bytes, files) && files.size() == 2 && files[0].size() == 12 + 760 && files[1] == "mod/two.txt:ice");
  // Damaged anywhere it is refused, or what is in it still comes out right: everything has a sum.
  const std::vector<std::string> whole = files;
  for (size_t n = 8; n < bytes.size(); ++n) {
    bytes[n] ^= 0x55, files.clear();
    CHECK(!read(bytes, files) || files == whole);
    bytes[n] ^= 0x55;
  }
  platform::RemovePath(folder);
}

// A pack made for PCSX2, from its zip to what is shown in place of a texture.
SSX_TEST(APcsx2PackShowsItsPictures) {
  using namespace games::common;
  const std::string folder = Folder("pack"), install = platform::JoinPath(folder, "install"), zip = platform::JoinPath(folder, "Sharp Snow.zip"), ours = platform::JoinPath(folder, "ours.zip");
  platform::CreateDirectories(platform::JoinPath(install, "DATA"));
  const std::string shapes = Shapes();
  platform::WriteFile(platform::JoinPath(install, "DATA/TEX.SSH"), shapes);
  const std::string cache = platform::JoinPath(folder, "list");
  const std::vector<IndexedTexture> textures = IndexTextures(install, nullptr, cache, "1");
  const std::vector<IndexedTexture> again = IndexTextures("none", nullptr, cache, "1");  // from the cache
  CHECK(!textures.empty() && textures.size() == again.size() && textures[0].file == "data/tex.ssh" && again[0].key == textures[0].key && again[0].names == textures[0].names);
  if (textures.empty()) return;

  const IndexedTexture& t = textures[0];
  const Image sharp{64, 64, std::vector<u8>(64 * 64 * 4, 255)};
  const std::vector<u8> dds = PackImage(sharp, 128);
  const u32 bits = (static_cast<u32>(std::bit_width(t.width) - 1) << 6) | (static_cast<u32>(std::bit_width(t.height) - 1) << 10) | 19;
  const std::string name = t.names[0].palette ? std::format("{:016x}-{:016x}-{:08x}.dds", t.names[0].pixels, t.names[0].palette, bits) : std::format("{:016x}-{:08x}.dds", t.names[0].pixels, bits);
  const std::string data(dds.begin(), dds.end());
  std::string error;
  const auto write = [&](const std::string& serial) { platform::WriteFile(zip, Zip({{"SSX/" + serial + "/replacements/" + name, data}, {"SSX/" + serial + "/replacements/readme.txt", "x"}})); };
  write("SLUS-20326");
  CHECK(ConvertTexturePack(zip, ours, error) == TexturePack::Converted);
  vfs::ZipReader made;
  CHECK(made.Open(ours, error) && std::ranges::any_of(made.Entries(), [](const auto& e) { return e.name == kPictureList && e.size > 40; }));
  const WorkshopMod m = ReadMod(ours);
  CHECK(m.fault.empty() && m.name == "Sharp Snow" && m.gameId == "tricky" && m.kind == ModKind::Texture && m.files == 1 && m.onlyLooks && m.textures && !m.wears && m.pack);
  // Without the tag that it got, such pictures are of no use to a mod.
  platform::WriteFile(ours + "3", Zip({{"mod.json", kDetails}, {"replacements/" + name, data}}));
  CHECK(!ReadMod(ours + "3").pack && !ReadMod(ours + "3").fault.empty());
  write("SLES-00000");
  CHECK(ConvertTexturePack(zip, ours + "2", error) == TexturePack::Refused);
  platform::WriteFile(zip, Zip({{"mod.json", kDetails}}));
  CHECK(ConvertTexturePack(zip, ours + "2", error) == TexturePack::NotOne);

  // It lies in our zip so that it can be read in place.
  vfs::ZipReader reader;
  u64 at = 0;
  CHECK(reader.Open(ours, error));
  const auto entry = std::find_if(reader.Entries().begin(), reader.Entries().end(), [&](const auto& e) { return e.name.ends_with(".dds"); });
  CHECK(entry != reader.Entries().end() && reader.Place(*entry, at));
  if (entry == reader.Entries().end()) return;
  const std::string place = platform::NameOfPart(ours, at, entry->size);
  const std::vector<ReplacedTexture> replaced = MatchReplacements(textures, {{*ReadReplacementName(name), place, true}});
  CHECK(!replaced.empty() && replaced[0].texture == 0);

  // Over a mod that has a file of its own there it isn't shown, unless that is the game's again.
  ModFiles pack(std::string{});
  pack.pictures.push_back({"", "data/tex.ssh", t.number, place});
  for (const bool same : {true, false}) {
    const std::string other = platform::JoinPath(folder, same ? "same" : "other"), out = other + "_out";
    platform::CreateDirectories(platform::JoinPath(other, "DATA"));
    platform::CreateDirectories(out);
    std::string file = shapes;
    if (!same) file.back() ^= 1;
    platform::WriteFile(platform::JoinPath(other, "DATA/TEX.SSH"), file);
    ModOverlay made;
    CHECK(BuildModOverlay(install, {ModFiles(other), pack}, out, made, error) && made.pictures == (same ? 1 : 0));
  }

  // What reads the texture gets the game's pixels as ever, and the other picture beside them.
  std::promise<std::shared_ptr<const ShownPictures>> shown;
  shown.set_value(std::make_shared<ShownPictures>(ShownPictures{{t.key, {place}}}));
  SetShownPictures(shown.get_future().share());
  std::vector<ShapeImage> with, without;
  CHECK(ReadShapeFile(AsBytes(shapes), with));
  SetShownPictures({});
  CHECK(ReadShapeFile(AsBytes(shapes), without));
  const ShapeImage& own = with[t.number];
  CHECK(own.image.detail && !without[t.number].image.detail && own.image.rgba == without[t.number].image.rgba);
  if (own.image.detail) {
    const Image pixels = DetailPixels(*own.image.detail);
    CHECK(pixels.width == 64 && std::abs(int{pixels.rgba[0]} - 255) <= 2 && pixels.rgba[3] >= 254);  // solid, as it is shown
  }
  platform::RemovePath(folder);
}

// A course among a mod's files replaces the game's: of two, the later one's. It is no course beside those.
SSX_TEST(ModsReplaceTheGamesCourses) {
  const std::string folder = Folder("courses");
  const auto put = [&](const std::string& path, std::string_view bytes) {
    const std::string file = platform::JoinPath(folder, path);
    platform::CreateDirectories(file.substr(0, file.find_last_of("/\\")));
    CHECK(platform::WriteFile(file, bytes));
  };
  put("install/DATA/MODELS/GARI.BIG", Big({{"data/models/gari.pbd", "ground"}, {"data/models/gari.ssf", "things"}, {"data/models/gari.adl", "sounds"}}, true));
  put("all/DATA/MODELS/gari.adl", "other sounds");
  put("one/DATA/MODELS/gari.pbd", "the first's");
  put("one/DATA/new.txt", "for the whole game");
  put("two/DATA/MODELS/GARI.BIG", Big({{"data/models/gari.pbd", "whole"}, {"data/models/gari.ssf", "whole too"}, {"data/models/gari.adl", "whole as well"}}, true));
  put("two/DATA/MODELS/GARI/gari.pbd", "the second's");
  put("out/x", "");
  const auto at = [&](const char* name) { return platform::JoinPath(folder, name); };
  games::common::ModOverlay result;
  std::string error;
  CHECK(games::common::BuildModOverlay(at("install"), {at("two"), at("one"), at("all")}, at("out"), result, error) && result.courses == 0 && result.notes.empty());
  const std::string list = platform::JoinPath(at("out"), "files.txt");
  std::vector<u8> listed;
  port::ModList mods;
  CHECK(platform::ReadFile(list, listed) && port::read_mod_list(std::string(listed.begin(), listed.end()), mods));
  const std::string game = Overlaid(list, "data/models/gari.big");
  CHECK(mods.courses.empty() && InBig(game, "data/models/gari.pbd") == "the first's" && InBig(game, "data/models/gari.adl") == "other sounds" && InBig(game, "data/models/gari.ssf") == "whole too");
  CHECK_EQ(Overlaid(list, "data/new.txt"), std::string("for the whole game"));
}

namespace {
// A camera file with one script, and a camera or not.
std::string CameraFile(bool camera) {
  std::string d(32 + 32 + 0x374 + (camera ? 32 + 0x174 : 0), '\0');
  const auto put = [&](size_t at, u32 v) { for (size_t i = 0; i < 4; ++i) d[at + i] = static_cast<char>(v >> (8 * i)); };
  for (size_t i = 0; i < 7; ++i) put(4 + i * 4, ~0u);
  const auto record = [&](size_t kind, size_t at, const char* name) {
    put(4 + kind * 4, static_cast<u32>(at)), put(at, ~0u), put(at + 4, ~0u), put(at + 8, static_cast<u32>(at + 32));
    d.replace(at + 16, std::strlen(name), name);
  };
  record(2, 32, "Script");
  d.replace(64, 3, "Cam");
  put(64 + 0x370, 1);
  if (camera) record(0, 64 + 0x374, "Cam");
  return d;
}
}  // namespace

SSX_TEST(ModsBringLevelsInFolders) {
  const std::string folder = Folder("levels");
  const auto put = [&](const std::string& path, std::string_view bytes) {
    const std::string file = platform::JoinPath(folder, path);
    platform::CreateDirectories(file.substr(0, file.find_last_of("/\\")));
    CHECK(platform::WriteFile(file, bytes));
  };
  const std::string banks = "[GLOBAL]\n BASEPATH = \"|data\\audio\\\"\n[ELYSIUM]\n MAIN = \"m.bnk\"\n BANK = \"e.bnk\"\n SWAP = \"a.bnk\"\n[GARI]\n MAIN = \"g.bnk\"\n";
  put("install/DATA/MODELS/ELYSIUM.BIG", Big({{"data/models/elysium.pbd", "ground"}, {"data/models/elysiu_L.ssh", "light"}, {"data/models/elysium_sky.ssh", "sky"}}, true));
  put("install/DATA/CONFIG/BANKS.INF", banks);
  put("install/DATA/CAMERA/ELYSIUM.CML", CameraFile(true));
  put("mod/Mine/level.json", R"({"base": "elysium alps", "name": "Mine", "location": "Here", "bank": "sounds.inf", "mapMarker": [0.25, 0.5], "voidColour": "#FF8000",
    "showoff": {"time": 90, "medals": [300, 200, 100]}, "length": 5})");
  put("mod/Mine/whatever.pbd", "my ground");
  put("mod/Mine/other_L.SSH", "my light");
  put("mod/Mine/sounds.inf", "BANK = \"My.bnk\"\nnonsense\n");
  put("mod/Mine/My.bnk", std::string("BNKl\5\0\0\0\x14\0\0\0\0\0\0\0\0\0\0\0", 20));
  put("mod/Mine/camera.cml", CameraFile(false));
  put("mod/Bare/level.json", R"({"base": "elysium"})");
  put("mod/Lost/level.json", R"({"base": "Nowhere", "name": "Lost"})");
  put("over/DATA/MODELS/elysium.pbd", "another course");  // in the game's place, which the levels hear nothing of
  put("out/x", "");
  games::common::LevelRules rules{{{"elysium", "Elysium Alps", "data/camera/elysium.cml"}}, "data/models/", "data/audio/", "data/audio/audio.big", "data/config/banks.inf",
                                  games::tricky::CheckCameraFile, games::tricky::MergeBankList};
  std::vector<std::string> notes;
  games::common::ModFiles mod(platform::JoinPath(folder, "none"));
  mod.levels = games::common::FindLevels(rules, {"a.b", platform::JoinPath(folder, "mod")}, notes);
  CHECK(mod.levels.size() == 2 && notes.size() == 2);  // the length isn't a text, and there is no such base
  CHECK(mod.levels[0].name == "Elysium Alps" && mod.levels[1].id == "a.b/mine");
  games::common::ModOverlay result;
  std::string error;
  CHECK(games::common::BuildModOverlay(platform::JoinPath(folder, "install"), {platform::JoinPath(folder, "over"), mod}, platform::JoinPath(folder, "out"), result, error, nullptr, nullptr, &rules));
  CHECK(result.courses == 2 && result.notes.size() == 1);  // the nonsense
  const std::string list = platform::JoinPath(folder, "out/files.txt");
  std::vector<u8> listed;
  port::ModList mods;
  CHECK(platform::ReadFile(list, listed) && port::read_mod_list(std::string(listed.begin(), listed.end()), mods) && mods.courses.size() == 2);
  CHECK(InBig(Overlaid(list, mods.courses[0].file), "data/models/elysium.pbd") == "ground" && InBig(Overlaid(list, "data/models/elysium.big"), "data/models/elysium.pbd") == "another course" && mods.courses[0].swaps.empty() && !mods.courses[0].own("location"));
  const port::ModCourse& mine = mods.courses[1];
  const std::string archive = Overlaid(list, mine.file);
  CHECK(InBig(archive, "data/models/elysium.pbd") == "my ground" && InBig(archive, "data/models/elysiu_l.ssh") == "my light" && InBig(archive, "data/models/elysium_sky.ssh") == "sky");
  CHECK(std::string(mine.own("location")) == "Here" && std::string(mine.own("marker")) == "0.2500 0.5000" && std::string(mine.own("void")) == "255 128 0");
  CHECK(std::string(mine.own("showoff_time")) == "9000" && std::string(mine.own("showoff_medals")) == "300 200 100");
  std::map<std::string, std::string> swaps(mine.swaps.begin(), mine.swaps.end());
  CHECK(swaps.contains("data/audio/my.bnk") && swaps["data/camera/base.cml"] == "data/camera/elysium.cml" && swaps.contains("data/camera/elysium.cml"));
  const std::string merged = Overlaid(list, swaps["data/config/banks.inf"]);
  CHECK(merged.find("\"My.bnk\"") != std::string::npos && merged.find("\"m.bnk\"") != std::string::npos && merged.find("\"a.bnk\"") != std::string::npos);
  CHECK(merged.find("\"e.bnk\"") == std::string::npos && merged.find("\"g.bnk\"") != std::string::npos);

  // Damaged camera files are refused: cut short, one with too many cues and one that goes round in a ring.
  const auto check = [](const std::string& file) { return games::tricky::CheckCameraFile({reinterpret_cast<const u8*>(file.data()), file.size()}); };
  std::string cues = CameraFile(true);
  cues[64 + 0x370] = 21;
  CHECK(check(CameraFile(true)).empty() && check(CameraFile(false)).empty() && !check(cues).empty());
  for (size_t cut = 0; cut < CameraFile(true).size(); cut += 7) CHECK(!check(CameraFile(true).substr(0, cut)).empty());
  std::string ring = CameraFile(true);
  ring[32] = 32, ring[33] = ring[34] = ring[35] = 0;
  CHECK(!check(ring).empty());
}

// Mods for OpenTricky are known by how their pictures are called. Nothing else is taken out of them.
SSX_TEST(OpenTrickyModsAreConverted) {
  using games::tricky::HubMod;
  const std::string folder = Folder("hub"), in = platform::JoinPath(folder, "in.zip"), out = platform::JoinPath(folder, "out.zip");
  const u8 pixels[16] = {10, 20, 30, 255, 1, 2, 3, 255, 1, 2, 3, 255, 1, 2, 3, 255};
  std::vector<u8> png;
  stbi_write_png_to_func([](void* to, void* data, int size) { static_cast<std::vector<u8>*>(to)->insert(static_cast<std::vector<u8>*>(to)->end(), static_cast<u8*>(data), static_cast<u8*>(data) + size); }, &png, 2, 2, 4, pixels, 8);
  const auto convert = [&](const std::vector<std::pair<std::string, std::string>>& files, const games::tricky::HubListing& listing, std::string& error) {
    vfs::ZipWriter zip;
    zip.Open(in);
    for (const auto& [name, text] : files) zip.Add(name, text.empty() ? std::span<const u8>(png) : std::span<const u8>(reinterpret_cast<const u8*>(text.data()), text.size()));
    zip.Close();
    return games::tricky::ConvertHubMod(in, listing, [&](const Image& image) { return std::vector<u8>(image.rgba.begin(), image.rgba.begin() + 4); }, out, error);
  };
  const auto read = [&](const std::string& name) {
    vfs::ZipReader zip;
    std::string why;
    std::vector<u8> bytes;
    zip.Open(out, why);
    for (const auto& e : zip.Entries()) {
      if (e.name == name) zip.Read(e, 1000, bytes);
    }
    return bytes;
  };
  const games::tricky::HubListing listing{"hub.a", "Outfit for Mac", "A", "1", "D"};
  std::string error;
  // "mallora" is nobody, so the picture is for whom another one names; ReTricky's half only tells what it is called.
  CHECK(convert({{"x/OpenTricky/suit/mallora_suit_suit.png", ""}, {"x/OpenTricky/suit/mallora_suit_st_b.png", ""}, {"x/OpenTricky/boots/elise1_boot_boot.png", ""}, {"x/OpenTricky/Thumbs.db", "no"}, {"x/ReTricky/mac1_helm.png", ""}, {"x/ReTricky/texture.json", R"({"title":"Mallora","items":[]})"}}, listing, error) == HubMod::Converted);
  const auto text = [&](const std::string& name) { const auto b = read(name); return std::string(b.begin(), b.end()); };
  CHECK(text("Outfits/Mallora/outfit.json").find("Elise") != std::string::npos && text("mod.json").find("\"hub.a\"") != std::string::npos);
  const auto colour = read("Outfits/Mallora/Suit.png"), bump = read("Outfits/Mallora/Suit_b.png");
  CHECK(colour.size() == 4 && bump.size() == 4 && bump[0] == 255 - colour[0] && bump[1] == 255 - colour[1] && bump[2] == colour[2]);
  CHECK(!read("Outfits/Mallora/Boots.png").empty() && read("Outfits/Mallora/Headwear.png").empty());
  // One picture under any name, and one for two types of boards.
  CHECK(convert({{"IMG_1.png", ""}}, listing, error) == HubMod::Converted && text("Outfits/Outfit/outfit.json").find("Mac Fraser") != std::string::npos);
  CHECK(convert({{"OpenTricky/bx and freestyle.png", ""}}, {}, error) == HubMod::Converted && !read("Boards/in BX/Board.png").empty() && !read("Boards/in Freestyle/Board.png").empty());
  // What isn't one, and what is damaged or has nothing in it.
  CHECK(convert({{"a.png", ""}}, {}, error) == HubMod::NotOne);
  CHECK(convert({{"OpenTricky/mac_suit.png", "no picture"}}, listing, error) == HubMod::Refused && !error.empty());
  CHECK(convert({{"camera.toml", "x"}}, listing, error) == HubMod::Refused);
}

// The list of mods to download comes from a server, which has it from others: what is wrong in it is left out alone.
SSX_TEST(ListsOfModsToDownloadAreRead) {
  const std::string sum(64, 'a');
  const auto entry = [&](const std::string& source, const std::string& id, const std::string& url, const std::string& size, const std::string& sha, const std::string& day = "2027-01-01") {
    return std::format(R"({{"source":"{}","id":"{}","game":"ssx3","type":"board","name":"N {}","author":"A","version":"1","description":"D","updated":"{}","file":{{"url":"{}","size":{},"sha256":"{}"}}}})", source, id, id, day, url, size, sha);
  };
  const std::string ok = "https://example.com/a.zip";
  const std::string json = R"({"format":2,"sources":[{"id":"one","name":"One","url":"https://example.com"},{"id":"two","name":"Two"},{"id":"two","name":"Again"},{"id":"?","name":"Bad"},{"id":"else","name":"Else","works":false}],"mods":[)" + entry("else", "z", ok, "5", sum) + "," + entry("one", "a.b", ok, "5", sum) + "," + entry("two", "a.b", ok, "5", sum, "2027-01-02") + "," +
                           entry("one", "a.b", ok, "7", sum) + "," + entry("three", "c", ok, "5", sum) + "," + entry("one", "../c", ok, "5", sum) + "," + entry("one", "d", "http://example.com/a.zip", "5", sum) + "," + entry("one", "e", "file:///c:/a.zip", "5", sum) + "," +
                           entry("one", "f", ok, "-5", sum) + "," + entry("one", "g", ok, "1e300", sum) + "," + entry("one", "h", ok, "5", "aa") + "," + entry("one", "i", "http://127.0.0.1:1/a.zip", "5", sum) + ",7]}";
  ModCatalog list;
  std::string error;
  CHECK(ReadModCatalog(json, false, list, error));
  CHECK(list.sources.size() == 2 && list.Source("two")->name == "Two" && list.mods.size() == 2 && list.leftOut == 10);
  CHECK(list.mods[0].source == "two" && list.mods[1].source == "one" && list.mods[1].size == 5 && list.mods[1].kind == ModKind::Board);  // the same id of two sources, the newest first
  CHECK(ReadModCatalog(json, true, list, error) && list.mods.size() == 3);
  // One for another program, whose importer is there: what it can't take isn't listed, and the size may be missing.
  const std::string other = R"({"format":2,"sources":[{"id":"hub","name":"Hub","works":false,"import":"k"}],"mods":[{"source":"hub","id":"a","game":"ssx3","type":"board","name":"A","for":["P"],"picture":"https://example.com/a.png","file":{"url":"https://example.com/a"}},{"source":"hub","id":"b","game":"ssx3","type":"music","name":"B","picture":"file:///c:/a.png","file":{"url":"https://example.com/b"}}]})";
  const std::vector<ModImporter> importers = {{"k", [](const ListedMod& m) { return m.kind == ModKind::Board; }, {}}};
  CHECK(ReadModCatalog(other, false, list, error) && list.sources.empty() && list.mods.empty());
  CHECK(ReadModCatalog(other, false, list, error, importers) && list.mods.size() == 1 && list.leftOut == 0);
  CHECK(list.mods[0].id == "hub.a" && list.mods[0].importer == "k" && list.mods[0].size == 0 && list.mods[0].picture == "https://example.com/a.png" && list.mods[0].madeFor == std::vector<std::string>{"P"});
  for (const char* bad : {"", "[]", "{}", R"({"format":1,"sources":[],"mods":[]})", R"({"format":2,"mods":[]})", R"({"format":2,"sources":[],"mods":{}})"}) CHECK(!ReadModCatalog(bad, false, list, error) && !error.empty());
}

SSX_TEST(XboxTexturesAreRead) {
  const auto file = [](u8 type, int width, int height, const std::string& pixels, const std::string& palette = {}) {
    const auto record = [](u8 kind, int w, int h, const std::string& data, bool last) {
      return static_cast<char>(kind) + LittleEndian(last ? 0 : data.size() + 16, 3) + LittleEndian(static_cast<u64>(w), 2) + LittleEndian(static_cast<u64>(h), 2) + std::string(8, '\0') + data;
    };
    return "SHPX" + LittleEndian(0, 4) + LittleEndian(1, 4) + "GIMX" + "st_b" + LittleEndian(24, 4) + record(type, width, height, pixels, palette.empty()) + (palette.empty() ? "" : record(42, 256, 1, palette, true));
  };
  std::vector<games::common::XboxShape> out;
  // A block of red and blue with the two between them, a row each.
  const std::string block = LittleEndian(0xF800, 2) + LittleEndian(0x001F, 2) + std::string("\x00\x55\xAA\xFF", 4);
  CHECK(games::common::ReadXboxShapeFile(AsBytes(file(96, 4, 4, block)), out) && out.size() == 1 && out[0].name == "st_b" && out[0].image.width == 4);
  const auto at = [&](size_t x, size_t y) { return std::vector<int>(out[0].image.rgba.begin() + static_cast<std::ptrdiff_t>((y * out[0].image.width + x) * 4), out[0].image.rgba.begin() + static_cast<std::ptrdiff_t>((y * out[0].image.width + x) * 4 + 4)); };
  CHECK(at(0, 0) == std::vector<int>({255, 0, 0, 255}) && at(3, 1) == std::vector<int>({0, 0, 255, 255}) && at(0, 2) == std::vector<int>({170, 0, 85, 255}) && at(0, 3) == std::vector<int>({85, 0, 170, 255}));
  // Indexed, in the Xbox's order of pixels: 0 1 4 5 and 2 3 6 7 are its rows.
  std::string palette;
  for (int i = 0; i < 256; ++i) palette += LittleEndian(static_cast<u64>(i) | 0x80000000u, 4);
  CHECK(games::common::ReadXboxShapeFile(AsBytes(file(123, 4, 2, std::string("\0\1\2\3\4\5\6\7", 8), palette)), out) && !out[0].image.Empty());
  CHECK(at(1, 0) == std::vector<int>({0, 0, 1, 128}) && at(2, 0)[2] == 4 && at(0, 1)[2] == 2 && at(3, 1)[2] == 7);
  // Cut short anywhere, it is refused or has no picture.
  const std::string whole = file(123, 4, 2, std::string(8, 'x'), palette);
  for (size_t n = 0; n < whole.size(); n += 7) CHECK(!games::common::ReadXboxShapeFile(AsBytes(whole.substr(0, n)), out) || out[0].image.Empty());
}
