#include "test_framework.h"

#include "ssx/core/json.h"
#include "../games/common/port/mod_files.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/mod_overlay.h"
#include "ssx/launcher/mod_library.h"
#include "ssx/launcher/settings.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/png.h"
#include "ssx/vfs/zip_reader.h"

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

#include <chrono>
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
  const WorkshopMod newer = ReadZip(folder, Zip({{"mod.json", "{\"format\": 2, \"id\": \"a.b\", \"name\": \"Newer\", \"game\": \"ssx3\"}"}}));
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
  // Edited by hand, what is wrong is left out.
  const Settings s = ParseSettings("mods.ssx3 = +a.b, c.d, -A, +../x, -e, +a.b,\nmods.No = +a\n");
  CHECK(s.mods.size() == 1 && s.mods.at("ssx3") == (std::vector<ModChoice>{{"a.b", true}, {"e", false}}));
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
  CHECK_EQ(result.pictures, 3);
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

  // At its own size, and with the edge repeated where the game's picture didn't fill its texture.
  std::vector<u8> texture;
  int width = 0, height = 0;
  const auto load = [&](const char*, u32, u32, u8* rgba) { return std::copy(pixels.begin(), pixels.end(), rgba), true; };
  CHECK(port::make_mod_texture({16, 16, ""}, load, 8, 4, 8, 8, texture, width, height) && width == 16 && height == 32 && texture.size() == 16 * 32 * 4);
  CHECK(texture[0] == 200 && texture[3] == 100 && texture.back() == 100);

  // A damaged archive or texture file is left alone.
  put("install/DATA/CHAR.BIG", "BIGF" + std::string(12, '\xFF'));
  put("install/DATA/TEX.SSH", "SHPS" + LittleEndian(0, 4) + LittleEndian(5, 4) + "GIMX" + std::string(40, '\x7F'));
  CHECK(games::common::BuildModOverlay(platform::JoinPath(folder, "install"), {platform::JoinPath(folder, "one")}, out, result, error));
  CHECK(Overlaid(list, "data/char.big").empty() && Overlaid(list, "data/plain.txt") == "changed by the first");
  platform::RemovePath(folder);
}
