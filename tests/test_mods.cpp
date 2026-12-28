#include "test_framework.h"

#include "ssx/core/json.h"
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
