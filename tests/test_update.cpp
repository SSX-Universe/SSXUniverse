// Updates of SSX Universe itself: what is let in, and that a program is never left half new (docs/adr/0011-self-update.md).
#include "test_framework.h"

#include "ssx/core/sha256.h"
#include "ssx/install/update.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/vfs/zip_writer.h"

#include <filesystem>
#include <format>
#include <random>

using namespace ssx;
using namespace ssx::install;

namespace {

struct Folder {
  std::string path = (std::filesystem::temp_directory_path() / ("ssx_universe_test_" + std::to_string(std::random_device{}()))).string();
  ~Folder() { platform::RemovePath(path); }
  std::string At(const std::string& name) const { return platform::JoinPath(path, name); }
  void Put(const std::string& name, const std::string& text) const {
    const std::string to = At(name);
    platform::CreateDirectories(to.substr(0, to.find_last_of("/\\")));
    platform::WriteFile(to, text);
  }
  std::string Get(const std::string& name) const {
    std::vector<u8> bytes;
    return platform::ReadFile(At(name), bytes) ? std::string(bytes.begin(), bytes.end()) : "(none)";
  }
};

std::string HashOf(const std::string& bytes) { return Sha256::ToHex(Sha256::Of(bytes.data(), bytes.size())); }

std::string Described(const std::string& files, const std::string& version = "0.0.2") {
  return std::format(R"({{"format":1,"channel":"test","version":"{}","date":"2026-12-29","notes":"One\nTwo","party":32,"importers":{{"a":3}},
"packages":[{{"platform":"windows-x64","url":"https://example.invalid/a.zip","size":10,"sha256":"{}","files":[{}]}}]}})", version, std::string(64, 'a'), files);
}
std::string File(const std::string& path) { return std::format(R"({{"path":"{}","size":1,"sha256":"{}"}})", path, std::string(64, 'B')); }

}  // namespace

SSX_TEST(OnlyOurOwnUpdatesAreBelieved) {
  CHECK_EQ(HashOf("abc"), std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
  CHECK_EQ(HashOf(std::string(1000000, 'a')), std::string("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));

  const auto key = ParseUpdateKey("04f4322fc252825b66dd4c8f05433a3306f7768daaa8461a3c9fad9d15822c1ca159a266c9fcf1579da64ed1abb0443cc2df9e5f21d4635015524f6a89dd5447c1\n");
  CHECK(key.has_value());
  const std::string signature = "k6dFpYk5OXGTXXtR8LTAh1JY38L+d1ugY1dJTsUrz2BMniCTFckD9PJlQPFsnMdIss5I90pljFFqb/y5Ay8LXw==";
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
  CHECK(SignedUpdate("{\"format\":1}", signature + "\r\n", std::span(&*key, 1)));
#endif
  CHECK(!SignedUpdate("{\"format\":2}", signature, std::span(&*key, 1)));
  CHECK(!SignedUpdate("{\"format\":1}", "A" + signature.substr(1), std::span(&*key, 1)));
  CHECK(!SignedUpdate("{\"format\":1}", "", std::span(&*key, 1)));
  CHECK(!SignedUpdate("{\"format\":1}", signature, {}));
  CHECK(!ParseUpdateKey("04f432"));

  CHECK(*ParseVersion("0.10.0") > *ParseVersion("0.9.12"));
  for (const char* no : {"", "1", "1.2", "1.2.3.4", "1.2.3 ", "v1.2.3", "1..3", "-1.2.3", "9999999.0.0"}) CHECK(!ParseVersion(no));

  UpdateInfo info;
  std::string error;
  CHECK(ReadUpdate(Described(File("SSX Universe.exe") + "," + File("modules/a.dll")), "windows-x64", "test", info, error));
  CHECK(info.files.size() == 2 && info.files[0].sha256 == std::string(64, 'b') && info.notes == "One\nTwo" && info.importers.size() == 1);
  CHECK(!ReadUpdate(Described(File("a")), "windows-x64", "stable", info, error));
  CHECK(!ReadUpdate(Described(File("a")), "linux-x64", "test", info, error));
  CHECK(!ReadUpdate(Described(File("a"), "2"), "windows-x64", "test", info, error));
  CHECK(!ReadUpdate(Described(File("a.dll") + "," + File("A.DLL")), "windows-x64", "test", info, error));
  CHECK(!ReadUpdate("[]", "windows-x64", "test", info, error));
  // Never out of the folder, and never what is the player's.
  for (const char* no : {"", "/a", "a/", "../a", "a/../b", "./a", "C:/a", "a:b", "a\\b", "portable.ini", "Portable.INI", "Data/settings.cfg", "data", "nul", "modules/COM1.dll", "a.", "a /b", ".ssx-update/journal.txt", "a//b"}) CHECK(!UpdatePath(no));
}

SSX_TEST(AnUpdateGoesInWholeOrNotAtAll) {
  Folder f;
  const std::atomic<bool> stop{false};
  UpdateInfo info;
  info.version = "0.0.2";
  const std::string program = "new program", module = std::string(5000, 'm'), extra = "extra";
  const auto start = [&] {
    platform::RemovePath(f.path);
    f.Put("P.exe", "old program");
    f.Put("modules/a.dll", "old module");
    f.Put("portable.ini", "");
    f.Put("Data/settings.cfg", "mine");
    vfs::ZipWriter zip;
    zip.Open(f.At("u.zip"));
    for (const auto& [name, bytes] : {std::pair<std::string, std::string>{"P.exe", program}, {"modules/a.dll", module}, {"modules/b.dll", extra}, {"Data/settings.cfg", "theirs"}}) {
      zip.Add(name, std::span(reinterpret_cast<const u8*>(bytes.data()), bytes.size()));
    }
    zip.Close();
    std::vector<u8> bytes;
    platform::ReadFile(f.At("u.zip"), bytes);
    info.size = bytes.size(), info.sha256 = Sha256::ToHex(Sha256::Of(bytes.data(), bytes.size()));
    info.files = {{"P.exe", program.size(), HashOf(program)}, {"modules/a.dll", module.size(), HashOf(module)}, {"modules/b.dll", extra.size(), HashOf(extra)}};
  };
  const auto old = [&] { return f.Get("P.exe") == "old program" && f.Get("modules/a.dll") == "old module" && f.Get("modules/b.dll") == "(none)" && f.Get("Data/settings.cfg") == "mine" && platform::PathExists(f.At("portable.ini")); };
  const auto fresh = [&] { return f.Get("P.exe") == program && f.Get("modules/a.dll") == module && f.Get("modules/b.dll") == extra && f.Get("Data/settings.cfg") == "mine" && platform::PathExists(f.At("portable.ini")); };
  const auto tidy = [&] { return !platform::PathExists(UpdateFolder(f.path)); };
  std::string error;
  const auto swap = [&] { return UnpackUpdate(f.At("u.zip"), info, f.path, stop, error) && SwapUpdate(info, "0.0.1", "P.exe", f.path, error); };

  // It goes in, and the old one goes once the new one works.
  start();
  CHECK(swap() && fresh());
  CHECK(StartAfterUpdate(f.path, "0.0.2").what == UpdateStart::New);
  CHECK(ConfirmUpdate(f.path) && fresh() && tidy());
  CHECK(StartAfterUpdate(f.path, "0.0.2").what == UpdateStart::Nothing);

  // The new one never comes up: after its tries the old one is back, says so once, and all is as it was.
  start();
  CHECK(swap());
  CHECK(StartAfterUpdate(f.path, "0.0.2").what == UpdateStart::New);
  CHECK(StartAfterUpdate(f.path, "0.0.2").what == UpdateStart::New);
  CHECK(StartAfterUpdate(f.path, "0.0.2").what == UpdateStart::GoBack);
  CHECK(old());
  CHECK(StartAfterUpdate(f.path, "0.0.1").what == UpdateStart::Undone);
  CHECK(old() && tidy());
  CHECK(StartAfterUpdate(f.path, "0.0.1").what == UpdateStart::Nothing);

  // The power goes at any point of it: the program comes last, so the old one starts and puts everything back.
  for (int reached = 0; reached <= 4; ++reached) {
    start();
    CHECK(swap());
    const std::string work = UpdateFolder(f.path);
    const auto back = [&](const std::string& name, bool before) {
      platform::RenamePath(f.At(name), platform::JoinPath(work, "new/" + name));
      if (before) platform::RenamePath(platform::JoinPath(work, "old/" + name), f.At(name));
    };
    back("P.exe", true);
    if (reached < 4) back("modules/b.dll", false);
    if (reached < 3) back("modules/a.dll", true);
    if (reached == 2) platform::RenamePath(f.At("modules/a.dll"), platform::JoinPath(work, "old/modules/a.dll"));  // between its two steps
    CHECK(StartAfterUpdate(f.path, "0.0.1").what == UpdateStart::Undone);
    CHECK(old() && tidy());
  }

  // An AppImage: the download is the program itself.
  start();
  const UpdateInfo zipped = info;
  f.Put("u.zip", program);
  info.size = program.size(), info.sha256 = HashOf(program), info.files = {{"P.exe", program.size(), HashOf(program)}};
  CHECK(info.OneFile() && !zipped.OneFile());
  CHECK(swap() && f.Get("P.exe") == program && f.Get("modules/a.dll") == "old module");
  CHECK(ConfirmUpdate(f.path) && tidy());
  f.Put("u.zip", "other bytes");
  CHECK(!UnpackUpdate(f.At("u.zip"), info, f.path, stop, error));

  // A download that isn't what it was said to be, or lacks a file, changes nothing.
  start();
  info.files[1].sha256 = HashOf("other");
  CHECK(!swap() && old());
  start();
  info.files.push_back({"modules/c.dll", 1, HashOf("c")});
  CHECK(!swap() && old());
  start();
  info.sha256 = HashOf("other");
  CHECK(!swap() && old());
  DropUpdate(f.path);
  CHECK(tidy());
}
