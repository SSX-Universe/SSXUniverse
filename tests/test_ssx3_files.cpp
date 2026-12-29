// The files SSX 3's port reads (games/ssx3/port/vfs/game_files.h), with archives that are folders. Made-up files only.
#include "vfs/game_files.h"
#include "test_framework.h"

#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <thread>
#include <vector>

// The port logs through its host; here nobody listens.
namespace port {
void log(int, const char*, ...) {}
}  // namespace port

namespace {

struct Folder {
  std::filesystem::path path;
  explicit Folder(const char* name) : path(std::filesystem::temp_directory_path() / (name + std::to_string(std::random_device{}()))) { std::filesystem::remove_all(path); }
  ~Folder() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
  void Add(const std::string& file, const std::string& text) {
    std::filesystem::create_directories((path / file).parent_path());
    std::ofstream(path / file, std::ios::binary) << text;
  }
};

std::string ReadAll(port::GameFiles& files, port::GameFile* file) {
  if (!file) return "(none)";
  std::string text(file->size, '\0');
  text.resize(files.read(*file, 0, text.data(), text.size()));
  return text;
}

}  // namespace

SSX_TEST(Ssx3FoldersStandInForArchives) {
  Folder disc("ssx_test_ssx3_folders");
  disc.Add("DATA/CHAR/MDLPS2/Mac_TopA.mpf", "top");
  disc.Add("DATA/AUDIO/MUSIC/data/audio/bep.mus", "song");
  disc.Add("DATA/UI/FE.BIG", "a file");
  std::filesystem::create_directories(disc.path / "DATA/MISSIONS/PLAYBACK");  // an empty archive
  port::GameFiles files;
  CHECK(files.open(disc.path.string()));

  const std::string models = files.find_archive("cdrom0:\\DATA\\CHAR\\MDLPS2.BIG;1");
  CHECK(models == files.find_archive("data/char/mdlps2.big"));
  CHECK(!models.empty());
  CHECK(!files.find_archive("data/missions/playback.big").empty());
  CHECK(files.find_archive("data/ui/fe.big").empty());  // still a file
  CHECK(files.find_archive("data/char/mdlps2").empty());
  CHECK(files.find_archive(".big").empty());

  CHECK(ReadAll(files, files.find_member(models, "mac_topa.MPF")) == "top");
  const std::string music = files.find_archive("data/audio/music.big");
  CHECK(ReadAll(files, files.find_member(music, "data\\audio\\BEP.mus")) == "song");
  CHECK(files.find_member(music, "bep.mus") == nullptr);
  CHECK(files.find_member(music, "/data/audio/bep.mus") == nullptr);
  CHECK(files.find_member(music, "") == nullptr);
  CHECK(files.find_member(models, "..\\..\\ui\\fe.big") == nullptr);
  CHECK(files.find_member("", "data/ui/fe.big") == nullptr);
}

SSX_TEST(Ssx3KeepsOnlySomeFilesOpen) {
  Folder disc("ssx_test_ssx3_open_files");
  const int count = static_cast<int>(port::GameFiles::kMaxOpen) * 3;
  for (int i = 0; i < count; ++i) disc.Add("DATA/MANY/" + std::to_string(i), "file " + std::to_string(i));
  port::GameFiles files;
  CHECK(files.open(disc.path.string()));
  const std::string many = files.find_archive("data/many.big");

  // Read from several threads at once, each in an order of its own.
  std::vector<int> wrong(4, 0);
  std::vector<std::thread> threads;
  for (int t = 0; t < 4; ++t) {
    threads.emplace_back([&, t] {
      for (int i = 0; i < count * 2; ++i) {
        const int n = (i * (t * 2 + 1) + t * 97) % count;
        if (ReadAll(files, files.find_member(many, std::to_string(n).c_str())) != "file " + std::to_string(n)) ++wrong[t];
      }
    });
  }
  for (std::thread& thread : threads) thread.join();
  for (int n : wrong) CHECK(n == 0);
  CHECK(files.open_streams() > 0);
  CHECK(files.open_streams() <= port::GameFiles::kMaxOpen + threads.size());
  files.close_streams();
  CHECK(files.open_streams() == 0);
}
