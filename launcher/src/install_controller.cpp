#include "ssx/launcher/install_controller.h"

#include "ssx/core/log.h"
#include "ssx/install/prepare.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <set>

namespace ssx::launcher {

struct InstallController::DiscWatchState {
  std::mutex mutex;
  std::condition_variable wake;
  bool stop = false;
  std::vector<const install::GameImporter*> importers;
  std::map<std::string, DetectedDisc> discs;  // supported discs by drive root
  std::set<std::string> probing;              // drives with a probe still running
  std::set<std::string> seenKeys;             // "root|serial" of discs already offered
  std::set<std::string> unresponsive;         // drives already reported as not answering
  std::optional<DetectedDisc> inserted;
};

struct InstallController::RemoveState {
  std::atomic<bool> done{false};
  bool ok = true;  // written by the thread before `done`
  std::string error;
};

namespace {

// Checks one drive. Runs on its own detached thread because the OS call can block.
void ProbeDrive(std::shared_ptr<InstallController::DiscWatchState> st, platform::OpticalDrive drive) {
  platform::ProbeOpticalDrive(drive);
  std::optional<DetectedDisc> found;
  if (drive.hasMedia) {
    // The OS mounts the disc's filesystem; SYSTEM.CNF is enough to identify a PS2 disc
    // without reading the raw device.
    install::DiscIdentity id;
    id.volumeId = drive.volumeLabel;
    std::vector<u8> cnf;
    if (platform::ReadFile(platform::JoinPath(drive.root, "SYSTEM.CNF"), cnf) && cnf.size() <= 4096) {
      id.systemId = "PLAYSTATION";
      id.bootSerial = install::ParseSystemCnfBootSerial(std::string_view(reinterpret_cast<const char*>(cnf.data()), cnf.size()));
    }
    std::vector<const install::GameImporter*> importers;
    {
      std::lock_guard lock(st->mutex);
      importers = st->importers;
    }
    install::IdentifyResult r = install::Match(id, importers);
    if (r.status == install::IdentifyStatus::Supported) {
      platform::FileReader device;  // only for the size shown before installing
      if (platform::OpenOpticalDevice(device, drive.devicePath)) r.disc.imageSize = device.Size();
      found = DetectedDisc{drive.root, drive.devicePath, std::move(r)};
    }
  }

  std::lock_guard lock(st->mutex);
  st->probing.erase(drive.root);
  if (drive.timedOut && st->unresponsive.insert(drive.root).second) {
    log::Warn("Disc drive {} did not answer in time; will keep trying quietly", drive.root);
  }
  if (!found) {
    st->discs.erase(drive.root);
    std::erase_if(st->seenKeys, [&](const std::string& k) { return k.rfind(drive.root + "|", 0) == 0; });
    return;
  }
  const std::string key = drive.root + "|" + found->identify.disc.bootSerial;
  if (!st->seenKeys.contains(key)) {  // newly inserted (a removed and re-inserted disc counts again)
    log::Info("Found {} disc in {}", found->identify.importer->GameName(), drive.root);
    st->seenKeys.insert(key);
    st->inserted = *found;
  }
  st->discs[drive.root] = std::move(*found);
}

void WatchDiscs(std::shared_ptr<InstallController::DiscWatchState> st) {
  for (;;) {
    const std::vector<platform::OpticalDrive> drives = platform::ListOpticalDrives();
    std::unique_lock lock(st->mutex);
    if (st->stop) return;
    std::erase_if(st->discs, [&](const auto& kv) {
      return std::none_of(drives.begin(), drives.end(), [&](const platform::OpticalDrive& d) { return d.root == kv.first; });
    });
    for (const platform::OpticalDrive& d : drives) {
      if (st->probing.contains(d.root)) continue;  // still stuck from last time: don't pile up
      st->probing.insert(d.root);
      std::thread(ProbeDrive, st, d).detach();
    }
    st->wake.wait_for(lock, std::chrono::seconds(3), [&] { return st->stop; });
    if (st->stop) return;
  }
}

}  // namespace

InstallController::InstallController(std::string libraryRoot, std::vector<const install::GameImporter*> importers)
    : importers_(std::move(importers)), library_(std::move(libraryRoot)), discState_(std::make_shared<DiscWatchState>()) {
  discState_->importers = importers_;
}

InstallController::~InstallController() {
  {
    std::lock_guard lock(discState_->mutex);
    discState_->stop = true;
  }
  discState_->wake.notify_all();
  StopCleaning();
  job_.reset();  // cancels and joins
  if (removeThread_.joinable()) removeThread_.join();
}

bool InstallController::Uninstall(std::string_view gameId) {
  if (Busy()) return false;
  std::vector<install::Manifest> versions = library_.FindAll(gameId);
  if (versions.empty()) return false;
  StopCleaning();
  removingId_ = std::string(gameId);
  removeState_ = std::make_shared<RemoveState>();
  removeThread_ = std::thread([state = removeState_, root = library_.Root(), versions = std::move(versions)] {
    for (const install::Manifest& m : versions) {
      if (!install::RemoveInstall(root, m, state->error)) {
        state->ok = false;
        break;
      }
    }
    state->done.store(true, std::memory_order_release);
  });
  return true;
}

u64 InstallController::KeptImageBytes(std::string_view gameId) const {
  u64 bytes = 0;
  for (const auto& [id, size] : images_) {
    if (id == gameId) bytes += size;
  }
  return bytes;
}

bool InstallController::ClearKeptImage(std::string_view gameId, std::string& error) {
  if (Busy()) {
    error = "Wait for the install to finish, then try again.";
    return false;
  }
  StopCleaning();
  bool ok = true;
  for (const install::Manifest& m : library_.FindAll(gameId)) {
    const auto paths = install::InstallPaths::For(library_.Root(), m.gameId, m.versionId);
    if (!platform::PathExists(paths.image)) continue;
    // Out of the way at once, and deleted on the cleaner's thread: a file of gigabytes can take a while.
    if (install::SetAside(paths, paths.image).empty()) ok = false;
    else log::Info("Cleared the kept disc image of {} {}", m.gameId, m.versionId);
  }
  if (!ok) error = "It is in use. Close other copies of SSX Universe and try again.";
  RefreshArt();
  StartNext();
  return ok;
}

void InstallController::RefreshArt() {
  logos_.clear();
  images_.clear();
  for (const install::Manifest& m : library_.Installed()) {
    const auto paths = install::InstallPaths::For(library_.Root(), m.gameId, m.versionId);
    const std::string logo = platform::JoinPath(paths.art, install::kArtLogoFull);
    if (platform::PathExists(logo)) logos_.emplace_back(m.gameId, logo);
    if (const auto image = platform::StampOf(paths.image)) images_.emplace_back(m.gameId, image->size);
  }
}

void InstallController::Start(bool watchDiscs) {
  library_.Scan(importers_);
  RefreshArt();
  log::Info("Game library: {} ({} installed)", library_.Root(), library_.Installed().size());

  // "Keep a copy so the files can be rebuilt": an older importer's output is rebuilt from
  // the kept disc image, no disc needed.
  for (const install::Manifest& m : library_.Installed()) {
    const install::GameImporter* importer = ImporterFor(m.gameId);
    const install::KnownVersion* version = VersionFor(importer, m.versionId);
    if (!importer || !version || m.importerVersion >= importer->ImporterVersion()) continue;
    if (KeptImageBytes(m.gameId) == 0) {  // cleared by the player: what is installed stays as it is
      log::Warn("{} was installed by importer v{}, current v{}, and has no kept disc image to rebuild it from", importer->GameName(), m.importerVersion, importer->ImporterVersion());
      withoutImage_.push_back(importer->GameName());
      continue;
    }
    log::Info("Rebuilding {} (installed by importer v{}, current v{})", importer->GameName(), m.importerVersion,
              importer->ImporterVersion());
    install::InstallRequest r;
    r.kind = install::JobKind::Rebuild;
    r.importer = importer;
    r.version = *version;
    r.libraryRoot = library_.Root();
    queue_.push_back(std::move(r));
  }
  StartNext();

  if (watchDiscs) std::thread(WatchDiscs, discState_).detach();
}

const install::GameImporter* InstallController::ImporterFor(std::string_view gameId) const {
  for (const install::GameImporter* i : importers_) {
    if (gameId == i->GameId()) return i;
  }
  return nullptr;
}

const install::KnownVersion* InstallController::VersionFor(const install::GameImporter* importer,
                                                         std::string_view versionId) const {
  if (!importer) return nullptr;
  for (const install::KnownVersion& v : importer->Versions()) {
    if (v.versionId == versionId) return &v;
  }
  return nullptr;
}

install::IdentifyResult InstallController::IdentifyFile(const std::string& path) const {
  return install::IdentifyFile(path, importers_);
}

void InstallController::Install(const install::IdentifyResult& identify, const std::string& sourcePath, bool sourceIsDevice,
                                const std::string& sourceName) {
  if (identify.status != install::IdentifyStatus::Supported || !identify.importer || !identify.version) return;
  install::InstallRequest r;
  r.kind = install::JobKind::Install;
  r.importer = identify.importer;
  r.version = *identify.version;
  r.libraryRoot = library_.Root();
  r.sourcePath = sourcePath;
  r.sourceIsDevice = sourceIsDevice;
  r.sourceName = sourceName;
  queue_.push_back(std::move(r));
  StartNext();
}

void InstallController::CancelCurrent() {
  if (job_) job_->Cancel();
}

bool InstallController::Queued(std::string_view gameId) const {
  return std::any_of(queue_.begin(), queue_.end(), [&](const install::InstallRequest& r) { return gameId == r.importer->GameId(); });
}

bool InstallController::Working(std::string_view gameId) const { return removingId_ == gameId || BusyGameId() == gameId || Queued(gameId); }

std::string InstallController::BusyGameId() const { return job_ ? job_->Request().importer->GameId() : std::string(); }

install::JobStatus InstallController::CurrentStatus() const { return job_ ? job_->Status() : install::JobStatus{}; }

void InstallController::StopCleaning() {
  if (!cleaner_.joinable()) return;
  stopCleaning_ = true;
  cleaner_.join();
  stopCleaning_ = false;
}

void InstallController::StartNext() {
  if (job_ || !removingId_.empty()) return;
  StopCleaning();
  if (queue_.empty()) {
    cleaner_ = std::thread([this, root = library_.Root()] { install::RemoveLeftovers(root, importers_, stopCleaning_); });
    return;
  }
  job_ = std::make_unique<install::InstallJob>(std::move(queue_.front()));
  queue_.pop_front();
  job_->Start();
}

void InstallController::Update(std::vector<GameEntry>& entries) {
  if (job_) {
    const install::JobStatus status = job_->Status();
    if (status.Finished()) {
      Finished f;
      f.gameId = job_->Request().importer->GameId();
      f.ok = status.stage == install::JobStage::Done;
      f.cancelled = status.stage == install::JobStage::Cancelled;
      f.message = status.message;
      if (f.ok && !platform::RecompLauncherDataPath().empty()) install::MarkPrepared(library_.Root());
      finished_ = std::move(f);
      job_.reset();
      library_.Scan(importers_);
      RefreshArt();
      StartNext();
    }
  }
  if (removeState_ && removeState_->done.load(std::memory_order_acquire)) {
    removeThread_.join();
    Finished f;
    f.gameId = removingId_;
    f.uninstall = true;
    f.ok = removeState_->ok;
    f.message = removeState_->error;
    if (!f.ok) log::Error("Uninstall of {} failed: {}", removingId_, f.message);
    finished_ = std::move(f);
    removeState_.reset();
    removingId_.clear();
    library_.Scan(importers_);
    RefreshArt();
    StartNext();
  }

  const std::string busy = BusyGameId();
  const install::JobStatus status = CurrentStatus();
  for (GameEntry& e : entries) {
    const install::GameImporter* importer = ImporterFor(e.id);
    if (!importer) continue;
    if (!removingId_.empty() && removingId_ == e.id) {
      e.state = InstallState::Removing;
    } else if (!busy.empty() && busy == e.id) {
      const bool unpacking = status.stage == install::JobStage::Unpacking || status.stage == install::JobStage::Finishing;
      e.state = unpacking ? InstallState::Unpacking : InstallState::Copying;
      e.progress = status.stage == install::JobStage::Finishing ? 1.0f : status.progress;
    } else if (Queued(e.id)) {  // also one that is installed: its files are from before and about to be replaced
      e.state = InstallState::Queued;
      e.progress = 0.0f;
    } else if (const install::Manifest* m = library_.Find(e.id)) {
      e.state = InstallState::Installed;
      const install::KnownVersion* v = VersionFor(importer, m->versionId);
      e.versionLabel = v ? v->label : m->versionId;
      e.logoPath.clear();
      for (const auto& [id, path] : logos_) {
        if (id == e.id) e.logoPath = path;
      }
      e.artDir = install::InstallPaths::For(library_.Root(), m->gameId, m->versionId).art;
      e.keptImageBytes = KeptImageBytes(e.id);
    } else {
      e.state = InstallState::NotInstalled;
      e.versionLabel.clear();
      e.logoPath.clear();
      e.artDir.clear();
      e.keptImageBytes = 0;
    }
  }
}

std::vector<DetectedDisc> InstallController::Discs() const {
  std::lock_guard lock(discState_->mutex);
  std::vector<DetectedDisc> out;
  for (const auto& [root, disc] : discState_->discs) out.push_back(disc);
  return out;
}

std::optional<DetectedDisc> InstallController::TakeInsertedDisc() {
  std::lock_guard lock(discState_->mutex);
  auto d = std::move(discState_->inserted);
  discState_->inserted.reset();
  return d;
}

std::optional<InstallController::Finished> InstallController::TakeFinished() {
  auto f = std::move(finished_);
  finished_.reset();
  return f;
}

}  // namespace ssx::launcher
