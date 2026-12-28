#pragma once

#include "ssx/install/importer.h"
#include "ssx/install/library.h"

#include <atomic>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace ssx::install {

enum class JobKind {
  Install,  // copy the source into the working folder, then unpack
  Rebuild,  // unpack again from the kept working copy (importer changed, or repair)
};

enum class JobStage { Queued, CheckingSpace, Copying, Unpacking, Finishing, Done, Failed, Cancelled };

struct JobStatus {
  JobStage stage = JobStage::Queued;
  float progress = 0.0f;  // 0..1 within the current stage
  std::string message;    // player-facing; the reason on failure
  bool Finished() const { return stage == JobStage::Done || stage == JobStage::Failed || stage == JobStage::Cancelled; }
};

struct InstallRequest {
  JobKind kind = JobKind::Install;
  const GameImporter* importer = nullptr;
  KnownVersion version;
  std::string libraryRoot;
  std::string sourcePath;   // Install: an image file, or an optical device when sourceIsDevice
  bool sourceIsDevice = false;
  std::string sourceName;   // recorded in the manifest
};

// Runs one install or rebuild on a worker thread. Order is fixed (see AGENTS.md rule 8a):
// copy into the working folder first, then unpack from that copy, then record the result.
// The player's source is only ever read.
class InstallJob {
public:
  explicit InstallJob(InstallRequest request);
  ~InstallJob();  // cancels and waits
  InstallJob(const InstallJob&) = delete;
  InstallJob& operator=(const InstallJob&) = delete;

  void Start();
  void Cancel() { cancel_ = true; }
  JobStatus Status() const;
  const InstallRequest& Request() const { return request_; }
  // The manifest written on success.
  std::optional<Manifest> Result() const;

  // Run synchronously on the calling thread (tests).
  void RunNow() { Run(); }

private:
  void Run();
  bool Copy(const InstallPaths& paths, Manifest& manifest);
  bool Unpack(const InstallPaths& paths, const Manifest& manifest);
  void SetStage(JobStage stage, std::string message = {});
  void SetProgress(float progress);
  void Fail(std::string message);

  InstallRequest request_;
  mutable std::mutex mutex_;
  JobStatus status_;
  std::optional<Manifest> result_;
  std::atomic<bool> cancel_{false};
  std::thread thread_;
};

}  // namespace ssx::install
