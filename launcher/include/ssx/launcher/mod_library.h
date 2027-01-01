#pragma once

#include "ssx/core/types.h"
#include "ssx/launcher/mod_overlap.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace ssx::launcher {

// What a mod is mostly about, which says on which page of the Workshop it is beside the list of all.
enum class ModKind { Outfit, Board, Music, Level, Texture, Other };
const char* ModKindName(ModKind kind);

// The tag of a texture pack made for PCSX2. Only a mod with it has pictures in a folder "replacements", by that emulator's names: this
// is how packs that were converted come, not a part of how mods are made (the owner's decision). In any letters, capital or small.
inline constexpr const char* kTexturePackTag = "PCSX2 Texture Pack";
// The tag of what was made from a game's Xbox disc (docs/plans/xbox-textures.md).
inline constexpr const char* kXboxTag = "Xbox";

struct WorkshopMod {
  std::string id;
  std::string gameId;
  std::string name;
  std::string author;
  std::string version;
  std::string about;
  ModKind kind = ModKind::Other;
  std::vector<std::string> tags = {};  // its maker's own words for what it does
  std::string icon = {};     // a square picture file, for the list; empty for none
  std::string picture = {};  // and a wide one, for cards and beside the list. Each stands in for the other
  int files = 0;           // of the game's that it changes
  // It changes nothing but what is seen: it brings outfits, boards or pictures of textures, and no other file of the game's. SSX
  // Online takes only such ones. This is by the files that are in it, whatever it says of itself.
  bool onlyLooks = false;
  bool wears = false;      // it has outfits or boards
  bool trueColours = false;  // white is 255 in its pictures, whatever the game has ("format" 2)
  bool textures = false;   // it has pictures of textures: PNGs, texture files, or a pack made for PCSX2
  std::string listedFrom = {}, listedFromName = {};  // in SSX Online's list: the game whose list it is from
  bool enabled = false;

  // --- Of one read from a zip ---
  std::vector<std::string> gameVersions = {};  // the discs it was made for; empty for all
  std::vector<std::string> requires_ = {};     // the ids of other mods that it needs ("requires")
  std::shared_ptr<const ModChanges> changes = nullptr;  // what it changes, to compare with others (mod_overlap.h)
  int levels = 0;                             // how many courses it brings, in folders of their own
  bool pack = false;                          // it has pictures of a texture pack for PCSX2, and the tag (kTexturePackTag)
  // The names of its pictures in a texture pack for PCSX2, which only the game's textures tell the places of. Null once they are in `changes`.
  std::shared_ptr<const std::vector<std::string>> unplaced = nullptr;
  std::string fault = {};                      // why it can't be used, for the player; empty if it can
  std::string file = {};                       // the name of the zip, or of the folder it is instead, in its game's folder
  bool folder = false;                         // one that is being made: used as it is, and never deleted from here
  // The two pictures as they are in the zip (PNG), and what tells them from an older one's.
  std::shared_ptr<const std::vector<u8>> iconPng = nullptr, picturePng = nullptr;
  std::string stamp = {};
};

// What the player has chosen about a game's mods: which are on, in the order they are used in.
struct ModChoice {
  std::string id;
  bool enabled = false;
  bool operator==(const ModChoice&) const = default;
};
using ModChoices = std::map<std::string, std::vector<ModChoice>>;  // by game, and kOnlineMods
// SSX Online's own list: the outfit and board mods of all games, switched on there apart from in their games.
inline constexpr const char* kOnlineMods = "online";

// Small letters, digits, '.' and '-', beginning and ending with a letter or digit, up to 64 of them.
bool IsModId(std::string_view id);

// Puts a game's mods in the player's order and switches them on as they chose. Ones they have no choice of yet come after, by
// name, and are off, but for those with a BaseOrder, which go to the top; ones that can't be used come last. Mods of other games stay where they are.
// Mods that redo a whole game are what all others go over, as the one further down wins: 0 for what was made from its Xbox
// disc, 1 for a texture pack for PCSX2, and 2 for any other.
int BaseOrder(const WorkshopMod& mod);
void ArrangeMods(std::vector<WorkshopMod>& mods, const std::string& gameId, const std::vector<ModChoice>& choices);
std::vector<ModChoice> ChoicesOf(const std::vector<WorkshopMod>& mods, const std::string& gameId);

// Programs and libraries, by their name: mods never bring any, so those in one are left alone.
bool IsModProgram(const std::string& name);

// Reads a mod's mod.json, pictures and list of files (docs/plans/mod-format.md) from a zip or a folder. What is wrong with one
// is in `fault`: it always has an id and a name to show it by.
WorkshopMod ReadMod(const std::string& path);

// A mod made here, and what is in it by their names in the zip. The pictures are PNGs and may be empty.
struct NewMod {
  std::string id, gameId, name, author, type, description;
  std::vector<std::string> tags;
  std::vector<u8> icon, picture;
  std::vector<std::pair<std::string, std::vector<u8>>> files;
};
// An id for one of that name. The same for the same two, whatever letters they are in.
std::string NewModId(std::string_view author, std::string_view name);
bool WriteMod(const std::string& path, const NewMod& mod);
// Writes a mod's zip `from` anew to `path`, with these files as well, which are all in `folder` ("Outfits/Night/"). What has that
// folder there already is replaced if it is the same but for its pictures; otherwise these get a number after its name.
bool AddToMod(const std::string& from, const std::string& path, const std::string& folder, const std::vector<std::pair<std::string, std::vector<u8>>>& files);

// What is in a game's mods folder: its zips and folders, folders first, each part by name. `stamp` changes with anything in one.
struct ModPlace {
  std::string path, name;
  bool folder = false;
  std::string stamp;
};
std::vector<ModPlace> FindMods(const std::string& folder);

// Turns a mod made for another program into a zip of ours, if it is one. Refused says why in `error`, for the player.
enum class Conversion { NotOne, Converted, Refused };
// `say` hears how far it is, 0 to 1, and says whether to go on. `installs`: where each installed game's files are, by its id.
using ConvertMod = std::function<Conversion(const std::string& path, const std::string& zip, std::string& error, const std::function<bool(float)>& say, const std::map<std::string, std::string>& installs)>;

// Which of a game's textures the pictures of a pack (the path of its zip or folder) are for: paths as a mod has them ("data/char/mactxp.big/board01.ssh/2.png").
// `files` is where the game is installed. It can take half a minute once, is remembered from then on, and gives up once `stop` is true.
using PlacePictures = std::function<std::vector<std::string>(const std::string& gameId, const std::string& files, const std::string& pack, const std::atomic<bool>& stop)>;

// The mods folder: a folder of zips (and folders, for who makes a mod) for each game, `<root>/<game id>/`. Reads and copies on a thread of its own, as a zip can be
// big and the disk slow.
class ModLibrary {
public:
  // `convert`: for mods made for another program, tried on what is added.
  ModLibrary(std::string root, std::vector<std::string> gameIds, ConvertMod convert = {}, PlacePictures place = {});
  ~ModLibrary();  // a copy under way is given up
  ModLibrary(const ModLibrary&) = delete;
  ModLibrary& operator=(const ModLibrary&) = delete;

  std::string FolderOf(const std::string& gameId) const;

  void SetInstalls(std::map<std::string, std::string> files);  // where each installed game's files are, by its id

  // What was asked for comes back from Take once it is done.
  void Refresh();                                    // looks at the folders again; zips that haven't changed aren't read again
  void Add(const std::string& path, bool replace);   // copies a zip or a folder into its game's folder
  void Remove(const std::string& gameId, const std::string& file);  // deletes a zip there
  bool Busy() const { return adding_ > 0; }          // copying
  float Converted() const { return converted_; }     // how far one made for another program is, 0 to 1

  struct Done {
    enum class What { Listed, Added, Exists, Refused, Removed, NotRemoved };
    What what = What::Listed;
    std::vector<WorkshopMod> mods;  // Listed: all there are
    WorkshopMod mod;                // the one it is about
    std::string had;                // Exists: the version that is there
    std::string path;               // the file that was to be added
    std::string why;                // Refused, NotRemoved
  };
  std::vector<Done> Take();

private:
  struct Job {
    enum class What { Refresh, Add, Remove } what = What::Refresh;
    std::string path, gameId, file;
    bool replace = false;
  };
  void Work();
  void Ask(Job job);
  // On the thread:
  std::vector<WorkshopMod> List();
  bool Place(const std::vector<WorkshopMod>& mods);  // the pictures of packs, where there is something to compare them with. Whether it did any
  Done AddNow(const Job& job);
  void StopAhead();
  bool Copy(const std::string& from, const std::string& to);

  const std::string root_;
  const std::vector<std::string> gameIds_;
  const ConvertMod convert_;
  const PlacePictures place_;
  std::map<std::string, WorkshopMod> read_;  // by path, with their stamps; the thread's
  int adding_ = 0;                            // the caller's
  bool refreshing_ = false;
  std::atomic<float> converted_{0.0f};

  std::mutex mutex_;
  std::condition_variable wake_;
  std::deque<Job> jobs_;
  std::vector<Done> done_;
  std::map<std::string, std::string> installs_;
  std::atomic<bool> stop_{false};
  std::set<std::string> placed_;     // the stamps of the packs that were looked through ahead
  std::atomic<bool> stopAhead_{false};
  std::future<void> ahead_;          // looks through packs, beside everything else: it can take half a minute
  std::thread thread_;
};

}  // namespace ssx::launcher
