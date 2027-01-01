#include "ssx/install/prepare.h"

#include "ssx/install/identify.h"
#include "ssx/install/install_job.h"
#include "ssx/install/library.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <format>
#include <thread>

namespace ssx::install {
namespace {

std::string OneLine(std::string text) {
  std::replace_if(text.begin(), text.end(), [](char c) { return c == '\n' || c == '\r'; }, ' ');
  return text;
}

}  // namespace

bool MarkPrepared(const std::string& libraryRoot) {
  return platform::CreateDirectories(libraryRoot) && platform::WriteFile(platform::JoinPath(libraryRoot, kPreparedFile), "The games in this folder are ready to play.\n");
}

int Prepare(const std::string& libraryRoot, const std::vector<const GameImporter*>& importers, const std::vector<PrepareDisc>& discs,
            const std::function<void(const std::string&)>& say) {
  say("progress 0.01 Checking your games");
  Library library(libraryRoot);
  library.Scan(importers);

  std::vector<InstallRequest> work;
  const auto add = [&](JobKind kind, const GameImporter* importer, const KnownVersion& version, const std::string& source) {
    InstallRequest r;
    r.kind = kind, r.importer = importer, r.version = version, r.libraryRoot = libraryRoot, r.sourcePath = source;
    r.sourceName = source.substr(source.find_last_of("/\\") + 1);
    work.push_back(std::move(r));
  };
  for (const PrepareDisc& disc : discs) {
    const auto asked = std::find_if(importers.begin(), importers.end(), [&](const GameImporter* i) { return disc.gameId == i->GameId(); });
    const bool any = disc.gameId == kAnyGame;
    // Not a disc but where RecompLauncher found that the game is there (`into` in recomplauncher.json), so it asked for none.
    if (platform::IsDirectory(disc.path) && (any ? !library.Installed().empty() : library.Find(disc.gameId) != nullptr)) continue;
    if (asked == importers.end() && !any) return say("There is no game called " + OneLine(disc.gameId) + "."), 2;
    const IdentifyResult found = IdentifyFile(disc.path, importers);
    if (found.status != IdentifyStatus::Supported || (!any && found.importer != *asked)) {
      const std::string why = OneLine(found.importer && !any ? std::format("This is {}. Choose your copy of {}.", found.importer->GameName(), (*asked)->GameName()) : found.message);
      say(std::format("wrong-input {} {}", disc.gameId, why));
      say(why);
      return 1;
    }
    const std::vector<Manifest> there = library.FindAll(found.importer->GameId());
    const auto same = std::find_if(there.begin(), there.end(), [&](const Manifest& m) { return m.versionId == found.version->versionId; });
    const InstallPaths paths = InstallPaths::For(libraryRoot, found.importer->GameId(), found.version->versionId);
    const bool whole = same != there.end() && platform::PathExists(paths.files);
    if (whole && (same->importerVersion >= found.importer->ImporterVersion() || platform::PathExists(paths.image))) continue;  // ready, or see below
    const bool twice = std::any_of(work.begin(), work.end(), [&](const InstallRequest& r) { return r.importer == found.importer && r.version.versionId == found.version->versionId; });
    if (!twice) add(JobKind::Install, found.importer, *found.version, disc.path);
  }
  for (const Manifest& m : library.Installed()) {
    for (const GameImporter* importer : importers) {
      if (m.gameId != importer->GameId() || m.importerVersion >= importer->ImporterVersion()) continue;
      const InstallPaths paths = InstallPaths::For(libraryRoot, m.gameId, m.versionId);
      if (!platform::PathExists(paths.image)) continue;  // cleared by the player: what there is stays and can be played
      for (const KnownVersion& v : importer->Versions()) {
        const bool listed = std::any_of(work.begin(), work.end(), [&](const InstallRequest& r) { return r.importer == importer && r.version.versionId == v.versionId; });
        if (v.versionId == m.versionId && !listed) add(JobKind::Rebuild, importer, v, {});
      }
    }
  }

  const std::string ready = platform::JoinPath(libraryRoot, kPreparedFile);
  const auto finish = [&] {
    if (MarkPrepared(libraryRoot)) return true;
    say(std::format("Could not write in {}.", libraryRoot));
    return false;
  };
  if (work.empty()) {
    if (library.Installed().empty()) {
      platform::RemovePath(ready);
      return say("No game is set up yet. Choose your disc."), 1;
    }
    // Always anew: RecompLauncher can have put a disc there under that name (`into` in recomplauncher.json). WriteFile puts a
    // new file in its place, so a link to the player's image is only taken away, never written through.
    if (!finish()) return 1;
    say("progress 1 Already built");
    return 0;
  }

  platform::RemovePath(ready);
  for (size_t i = 0; i < work.size(); ++i) {
    const bool copies = work[i].kind == JobKind::Install;
    const std::string name = work[i].importer->GameName();
    InstallJob job(work[i]);
    job.Start();
    int told = -1;
    bool again = false;
    while (!again) {
      const JobStatus status = job.Status();
      if (status.stage == JobStage::Done) break;
      if (status.Finished()) {
        // A kept image that can't be unpacked any more is made anew from the player's, where there is one.
        const auto disc = std::find_if(discs.begin(), discs.end(), [&](const PrepareDisc& d) {
          return d.gameId == work[i].importer->GameId() || (d.gameId == kAnyGame && IdentifyFile(d.path, importers).importer == work[i].importer);
        });
        if (copies || disc == discs.end()) return say(OneLine(status.message)), 1;
        work[i].kind = JobKind::Install, work[i].sourcePath = disc->path;
        work[i].sourceName = disc->path.substr(disc->path.find_last_of("/\\") + 1);
        again = true;
        continue;
      }
      const bool unpacks = status.stage == JobStage::Unpacking || status.stage == JobStage::Finishing;
      const float part = status.stage == JobStage::Finishing ? 1.0f : status.progress;
      const float done = !copies ? part : unpacks ? 0.5f + 0.5f * part : 0.5f * part;
      const float whole = (static_cast<float>(i) + done) / static_cast<float>(work.size());
      if (const int percent = static_cast<int>(whole * 100.0f); percent > told) {
        told = percent;
        say(std::format("progress {:.2f} {} {}", std::clamp(whole, 0.01f, 0.99f), unpacks ? "Unpacking" : copies ? "Copying" : "Preparing", name));
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    if (again) --i;
  }
  if (!finish()) return 1;
  std::atomic<bool> stop{false};
  RemoveLeftovers(libraryRoot, importers, stop);
  say("progress 1 Ready to play");
  return 0;
}

}  // namespace ssx::install
