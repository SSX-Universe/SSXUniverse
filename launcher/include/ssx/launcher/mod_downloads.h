#pragma once

#include "ssx/core/types.h"
#include "ssx/launcher/mod_library.h"
#include "ssx/launcher/mod_pictures.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace ssx::launcher {

// A project that lists mods. There can be any number of them, each as good as the next: the server gathers their lists into one
// (ADR 0004), and nothing here knows any of them by name.
struct ModSource {
  std::string id, name;
  std::string url;  // its page; may be empty
  std::string importer = {};  // what its mods need to become ours (ModImporter::kind); empty: nothing, they are
};

// A mod that one of them lists. The mod itself stays with whoever made it, and is downloaded from there.
struct ListedMod {
  std::string source;  // the id of a ModSource. Two sources can have the same mod id, so a listed mod is known by both
  // (from a source with an importer, "<source>.<its id there>", as the mod is called here once it is one of ours)
  std::string id, gameId, name, author, version, about;
  std::string importer;              // its source's
  std::vector<std::string> madeFor;  // the programs, where that isn't this one
  std::string updated;  // the day, as 2027-01-31
  ModKind kind = ModKind::Other;
  std::string picture;  // the address of one that shows it, from where the mod is; may be empty
  std::string url;
  u64 size = 0;        // 0: not known, which only sources with an importer may leave open
  std::string sha256;  // small letters; empty: the same
  bool operator==(const ListedMod&) const = default;
};

// Makes mods for another program into ours, for a kind of source that the server says needs it. Sources whose importer isn't here
// are left out of the list.
struct ModImporter {
  std::string kind;
  std::function<bool(const ListedMod&)> takes;  // whether it knows what to do with such a one; the others aren't shown
  // Writes it to `zip`, with the listed mod's id and game; what is wrong goes in `error`, for the player. On the downloads' thread.
  std::function<bool(const ListedMod& mod, const std::string& path, const std::string& zip, std::string& error)> convert;
};

struct ModCatalog {
  std::vector<ModSource> sources;
  std::vector<ListedMod> mods;
  int leftOut = 0;  // entries with something wrong
  const ModSource* Source(std::string_view id) const;
};

// Reads the list as the server sends it. Nothing in it is trusted: an entry with something wrong is left out alone. `thisMachine`
// lets through downloads from this machine without https (testing).
bool ReadModCatalog(std::string_view json, bool thisMachine, ModCatalog& out, std::string& error, const std::vector<ModImporter>& importers = {});

// Gets that list and the mods the player picks, on a thread of its own. It asks nobody for anything before it is told to.
class ModDownloads {
public:
  struct Setup {
    std::string list;          // the list's address; empty: this build has none
    bool thisMachine = false;  // that is on this machine, without https (testing)
    std::string folder;        // for what is being downloaded; everything in it is deleted again
    std::vector<ModImporter> importers = {};
  };
  explicit ModDownloads(Setup setup);
  ~ModDownloads();
  ModDownloads(const ModDownloads&) = delete;
  ModDownloads& operator=(const ModDownloads&) = delete;

  enum class State { None, Asking, Here, Failed };
  void AskForList();                // what is there stays until the new one is
  void Get(const ListedMod& mod);   // one after another
  void Cancel(const ListedMod& mod);

  // Called every frame: takes over what has come since.
  void Update();
  State Now() const { return state_; }
  const std::string& Error() const { return error_; }
  const ModCatalog& Catalog() const { return catalog_; }
  ModPictures& Pictures() { return pictures_; }

  enum class Step { None, Waiting, Loading, Checking };
  struct Progress {
    Step step = Step::None;
    float part = 0.0f;  // 0 to 1, while Loading; below 0 if nobody knows how much there is
    u64 got = 0;        // bytes so far
  };
  Progress Of(const ListedMod& mod) const;
  bool Busy() const;

  struct Done {
    ListedMod mod;
    std::string path;  // the zip, checked; empty if it didn't work
    bool same = false;  // it says itself that it is the mod that was listed, and not one made for another program
    std::string why;
  };
  std::vector<Done> Take();
  void Forget(const std::string& path);  // a zip that Take gave is no longer needed

private:
  void Work();
  Done Load(const ListedMod& mod);

  const Setup setup_;
  ModPictures pictures_;
  // The caller's:
  State state_ = State::None;
  std::string error_;
  ModCatalog catalog_;

  mutable std::mutex mutex_;
  std::condition_variable wake_;
  bool ask_ = false, answered_ = false, quit_ = false;
  std::string answerError_;
  ModCatalog answer_;
  std::deque<ListedMod> waiting_;
  ListedMod loading_;  // no id: none
  std::vector<Done> done_;
  std::vector<std::string> forget_;
  std::atomic<bool> stop_{false};  // the one that is being downloaded, or everything
  std::atomic<bool> checking_{false};
  std::atomic<u64> got_{0};
  int number_ = 0;  // of the thread's folders
  std::thread thread_;
};

}  // namespace ssx::launcher
