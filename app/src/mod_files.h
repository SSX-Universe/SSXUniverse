#pragma once

#include "ssx/games/common/shown_pictures.h"
#include "ssx/install/importer.h"
#include "ssx/launcher/mod_downloads.h"
#include "ssx/launcher/mod_library.h"
#include "ssx/online/content.h"

#include <atomic>
#include <functional>
#include <future>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace ssx::app {

// For launcher::ModDownloads: what turns the mods of sources that make them for other programs into ours.
std::vector<launcher::ModImporter> ModImporters();

// For launcher::ModLibrary: turns mods made for SSX Mod Manager or OpenTricky, and texture packs made for PCSX2, into ours.
launcher::Conversion ConvertOtherMods(const std::string& path, const std::string& zip, std::string& error, const std::function<bool(float)>& say, const std::map<std::string, std::string>& installs);

// The same for a disc of another console that one of the games has a use for (install::GameImporter::Extras).
launcher::Conversion ConvertExtraDisc(const std::vector<const install::GameImporter*>& games, const std::string& path, const std::string& zip, std::string& error, const std::function<bool(float)>& say,
                                      const std::map<std::string, std::string>& installs);

// For launcher::ModLibrary: the places of a texture pack's pictures among an installed game's textures. `cache` is the folder that
// ModsAhead has one of its own in.
std::vector<std::string> PlacesOf(const std::string& cache, const std::string& gameId, const std::string& files, const std::string& pack, const std::atomic<bool>& stop);

// Writes the texts of an installed game (its .LOC files) as tables that a mod can have, by the same paths. Returns how many.
int ExportTexts(const std::string& files, const std::string& to);

// Writes the pictures of an installed game's texture files as PNGs, by the paths and numbers that a mod has them under; SSX 3's
// courses' too. White is 255 in all of them, as in a mod of "format" 2. Returns how many.
int ExportTextures(const std::string& gameId, const std::string& files, const std::string& to);

// Makes the mods of a game that are on ready for it, on a thread of its own: each is unpacked once into the cache, and what
// they change is worked out (games::common::BuildModOverlay). Mods that are off or gone leave the cache.
// Outfits of theirs are for SSX (2000) and SSX Tricky.
// Large PNGs are packed for the graphics card there too (ssx/core/packed_image.h), if `pack`: they are read many times.
class ModsAhead {
public:
  // `mods` is the folder with the game's zips, `files` its installed files and `cache` a folder that is this one's alone.
  ModsAhead(std::string gameId, std::string versionId, std::vector<launcher::ModChoice> choices, std::string mods, std::string files, std::string cache, bool pack);
  ~ModsAhead();  // gives up what is under way

  // Waits up to so many seconds; true once it is done.
  bool Wait(double seconds) const;
  std::string Doing() const;  // for the player, meanwhile
  const std::string& GameId() const { return gameId_; }

  // Once it is done: the list for the game (empty: no mod is on), or what is wrong.
  const std::string& List() const { return list_; }
  const std::string& Error() const { return error_; }

private:
  void Work();
  bool Unpack(const std::string& zip, const std::string& name, const std::string& to);
  bool PackPictures(const std::string& list, const std::set<std::string>& packed);  // but for those, which are already
  void Say(std::string doing);

  const std::string gameId_, versionId_;
  const std::vector<launcher::ModChoice> choices_;
  const std::string mods_, files_, cache_;
  const bool pack_;
  std::string list_, error_;
  mutable std::mutex mutex_;
  std::string doing_;
  std::atomic<bool> stop_{false};
  std::future<void> done_;
};

// The outfits and boards that SSX Online has from mods: from those on in its own list (launcher::kOnlineMods), which change nothing but looks.
class OnlineOutfits {
public:
  // `mods` has a folder with mods for each game; `cache` is a folder that is this one's alone.
  OnlineOutfits(std::string mods, std::string cache) : mods_(std::move(mods)), cache_(std::move(cache)) {}

  // Those of one game's characters. They are read again when the list or one of its mods changed.
  std::vector<online::ModOutfit> Of(const std::string& gameId, const std::vector<launcher::ModChoice>& choices);
  std::vector<online::ModBoard> Boards(const std::string& gameId, const std::vector<launcher::ModChoice>& choices);

private:
  void Look(const std::vector<launcher::ModChoice>& choices);

  static constexpr size_t kLongestId = 380;  // so that an outfit's text has room for one of each
  const std::string mods_, cache_;
  std::string wanted_, signature_;
  std::map<std::string, std::vector<online::ModOutfit>> outfits_;  // by game
  std::map<std::string, std::vector<online::ModBoard>> boards_;
};

// The pictures that SSX Online shows in place of the games' textures (games::common::ShownPictures): of the mods on in its own list
// that have any, and that change nothing but what is seen (WorkshopMod::onlyLooks). They are looked up on a thread of its own.
class OnlinePictures {
public:
  struct Install {
    std::string gameId, files;
  };
  // `mods` has a folder with mods for each game; `cache` is a folder that is this one's alone, beside those of the games.
  OnlinePictures(std::string mods, std::string cache, bool pack) : mods_(std::move(mods)), cache_(std::move(cache)), pack_(pack) {}
  ~OnlinePictures();

  // Starts anew when the list, one of its mods or an install changed. To be called before a game's content is read.
  void Look(const std::vector<launcher::ModChoice>& choices, const std::vector<Install>& installs);

private:
  std::shared_ptr<const games::common::ShownPictures> Make(const std::vector<std::string>& wanted, const std::vector<std::pair<Install, launcher::ModPlace>>& places);

  const std::string mods_, cache_;
  const bool pack_;
  std::string signature_;
  std::atomic<bool> stop_{false};
  std::shared_future<std::shared_ptr<const games::common::ShownPictures>> pictures_;
};

}  // namespace ssx::app
