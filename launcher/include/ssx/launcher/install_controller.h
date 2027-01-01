#pragma once

#include "ssx/install/identify.h"
#include "ssx/install/install_job.h"
#include "ssx/install/library.h"
#include "ssx/launcher/game_catalog.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace ssx::launcher {

// A supported game disc found in an optical drive.
struct DetectedDisc {
  std::string root;        // e.g. "E:\\"
  std::string devicePath;  // e.g. "\\\\.\\E:"
  install::IdentifyResult identify;
};

// Owns the game library and the install jobs, and tells the launcher what state each game
// is in. Runs one job at a time; rebuilds queued at start-up run first.
class InstallController {
public:
  InstallController(std::string libraryRoot, std::vector<const install::GameImporter*> importers);
  ~InstallController();

  // Scans the library, queues rebuilds for installs made by an older importer, and (if
  // asked) starts watching the optical drives.
  void Start(bool watchDiscs);

  // Call every frame: advances jobs and writes install states into the catalog.
  void Update(std::vector<GameEntry>& entries);

  const install::GameImporter* ImporterFor(std::string_view gameId) const;
  const std::vector<const install::GameImporter*>& Importers() const { return importers_; }
  const std::string& LibraryRoot() const { return library_.Root(); }
  bool IsInstalled(std::string_view gameId) const { return library_.Find(gameId) != nullptr; }
  // The installed version of a game, or null.
  const install::Manifest* InstalledVersion(std::string_view gameId) const { return library_.Find(gameId); }

  install::IdentifyResult IdentifyFile(const std::string& path) const;
  void Install(const install::IdentifyResult& identify, const std::string& sourcePath, bool sourceIsDevice,
               const std::string& sourceName);
  void CancelCurrent();
  // Deletes every installed version of a game (files, art and the kept disc image) on a
  // worker thread. Refused (false) while an install or another uninstall is running, or if
  // the game is not installed. The result arrives through TakeFinished.
  bool Uninstall(std::string_view gameId);
  // Bytes that the kept copies of a game's disc image take, 0 without one. As of the last scan of the library.
  u64 KeptImageBytes(std::string_view gameId) const;
  // Deletes those copies, for the space: the game is played from its unpacked files. Without one, unpacking it again as a
  // later version may need takes the player's disc or image (TakeWithoutImage). Refused (false, with `error`) while an install
  // or an uninstall is running, or if a copy is in use.
  bool ClearKeptImage(std::string_view gameId, std::string& error);
  // Names of games found at the start that this version would unpack again, but whose image was cleared. Each only once.
  std::vector<std::string> TakeWithoutImage() { return std::exchange(withoutImage_, {}); }
  // Game id being uninstalled, empty if none.
  const std::string& RemovingGameId() const { return removingId_; }
  bool Busy() const { return job_ != nullptr || !queue_.empty() || !removingId_.empty(); }
  // Whether this game's files are being changed, or are about to be: it can't be played until that is done. The others can.
  bool Working(std::string_view gameId) const;
  // Game id of the running job, empty if none.
  std::string BusyGameId() const;
  install::JobStatus CurrentStatus() const;

  // Supported discs currently in a drive.
  std::vector<DetectedDisc> Discs() const;
  // A supported disc that appeared since the last call (including one present at start).
  std::optional<DetectedDisc> TakeInsertedDisc();

  struct Finished {
    std::string gameId;
    bool ok = false;
    bool cancelled = false;
    bool uninstall = false;  // an uninstall finished, not an install
    std::string message;
  };
  std::optional<Finished> TakeFinished();

  struct DiscWatchState;  // implementation detail, shared with the watcher threads
  struct RemoveState;     // implementation detail, shared with the uninstall thread

private:
  bool Queued(std::string_view gameId) const;
  void StartNext();
  void StopCleaning();
  void RefreshArt();  // re-reads which installed games have extracted logos, and what their kept images take
  const install::KnownVersion* VersionFor(const install::GameImporter* importer, std::string_view versionId) const;

  std::vector<const install::GameImporter*> importers_;
  install::Library library_;
  std::unique_ptr<install::InstallJob> job_;
  std::deque<install::InstallRequest> queue_;
  std::optional<Finished> finished_;
  std::vector<std::pair<std::string, std::string>> logos_;  // gameId -> full logo path

  std::vector<std::pair<std::string, u64>> images_;         // gameId -> size of a kept disc image
  std::vector<std::string> withoutImage_;

  // Uninstall runs on a joinable thread: deleting a few GB can take a while, and shutdown
  // waits for it rather than leaving a half-deleted folder behind.
  std::string removingId_;
  std::shared_ptr<RemoveState> removeState_;
  std::thread removeThread_;

  // Deletes the files that installs have replaced, while there is nothing else to do: thousands of them take a hard disk
  // minutes, which nobody should have to wait for. Stops between two files.
  std::thread cleaner_;
  std::atomic<bool> stopCleaning_{false};

  // Disc watching runs on detached threads that share this state, so a drive that blocks
  // inside the OS can never stall the UI or shutdown.
  std::shared_ptr<DiscWatchState> discState_;
};

}  // namespace ssx::launcher
