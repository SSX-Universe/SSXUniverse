#pragma once

#include "ssx/launcher/mod_library.h"

#include <atomic>
#include <future>
#include <mutex>
#include <string>
#include <vector>

namespace ssx::app {

// For launcher::ModLibrary: turns mods made for SSX Mod Manager into ours.
launcher::Conversion ConvertOtherMods(const std::string& path, const std::string& zip, std::string& error);

// Writes the texts of an installed game (its .LOC files) as tables that a mod can have, by the same paths. Returns how many.
int ExportTexts(const std::string& files, const std::string& to);

// Makes the mods of a game that are on ready for it, on a thread of its own: each is unpacked once into the cache, and what
// they change is worked out (games::common::BuildModOverlay). Mods that are off or gone leave the cache.
class ModsAhead {
public:
  // `mods` is the folder with the game's zips, `files` its installed files and `cache` a folder that is this one's alone.
  ModsAhead(std::string gameId, std::string versionId, std::vector<launcher::ModChoice> choices, std::string mods, std::string files, std::string cache);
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
  void Say(std::string doing);

  const std::string gameId_, versionId_;
  const std::vector<launcher::ModChoice> choices_;
  const std::string mods_, files_, cache_;
  std::string list_, error_;
  mutable std::mutex mutex_;
  std::string doing_;
  std::atomic<bool> stop_{false};
  std::future<void> done_;
};

}  // namespace ssx::app
