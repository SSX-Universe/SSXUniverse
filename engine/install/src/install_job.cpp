#include "ssx/install/install_job.h"

#include "ssx/core/log.h"
#include "ssx/core/sha1.h"
#include "ssx/install/kept_files.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/vfs/iso9660.h"

#include <algorithm>
#include <format>
#include <vector>

namespace ssx::install {
namespace {

std::string Gigabytes(u64 bytes) { return std::format("{:.1f} GB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0)); }

// Out of the way at once; deleted later (RemoveLeftovers).
void Discard(const InstallPaths& paths, const std::string& path) {
  if (platform::PathExists(path) && SetAside(paths, path).empty()) platform::RemovePath(path);
}

}  // namespace

InstallJob::InstallJob(InstallRequest request) : request_(std::move(request)) {}

InstallJob::~InstallJob() {
  cancel_ = true;
  if (thread_.joinable()) thread_.join();
}

void InstallJob::Start() { thread_ = std::thread([this] { Run(); }); }

JobStatus InstallJob::Status() const {
  std::lock_guard lock(mutex_);
  return status_;
}

std::optional<Manifest> InstallJob::Result() const {
  std::lock_guard lock(mutex_);
  return result_;
}

void InstallJob::SetStage(JobStage stage, std::string message) {
  std::lock_guard lock(mutex_);
  status_.stage = stage;
  status_.progress = 0.0f;
  status_.message = std::move(message);
}

void InstallJob::SetProgress(float progress) {
  std::lock_guard lock(mutex_);
  status_.progress = std::clamp(progress, 0.0f, 1.0f);
}

void InstallJob::Fail(std::string message) {
  log::Error("Install of {} failed: {}", request_.importer ? request_.importer->GameName() : "?", message);
  std::lock_guard lock(mutex_);
  status_.stage = cancel_ ? JobStage::Cancelled : JobStage::Failed;
  status_.message = cancel_ ? std::string("Cancelled.") : std::move(message);
}

bool InstallJob::Copy(const InstallPaths& paths, Manifest& manifest) {
  vfs::DiscReader source;  // so the working copy is a plain .iso whatever the player's image is
  bool opened = false;
  if (request_.sourceIsDevice) {
    auto device = std::make_unique<platform::FileReader>();
    opened = platform::OpenOpticalDevice(*device, request_.sourcePath) && source.Open(std::move(device));
  } else {
    opened = source.Open(request_.sourcePath);
  }
  if (!opened) {
    Fail(request_.sourceIsDevice ? "The disc could not be read." : "The disc image could not be opened.");
    return false;
  }
  const u64 size = source.Size();

  // Room for the kept image plus the unpacked files (estimated as the image size).
  SetStage(JobStage::CheckingSpace);
  const u64 needed = size * 2 + (256ull << 20);
  const u64 freeBytes = platform::FreeDiskSpace(paths.root);
  if (freeBytes < needed) {
    Fail(std::format("Not enough disk space: needs about {}, {} free.", Gigabytes(needed), Gigabytes(freeBytes)));
    return false;
  }

  SetStage(JobStage::Copying, "Copying the disc to the working folder");
  platform::FileWriter out;
  if (!out.Open(paths.imagePart)) {
    Fail(std::format("Could not create {}.", paths.imagePart));
    return false;
  }
  Sha1 sha;
  constexpr size_t kChunk = 8u << 20;
  std::vector<u8> buffer(kChunk);
  for (u64 offset = 0; offset < size;) {
    if (cancel_) {
      out.Close();
      platform::RemovePath(paths.imagePart);
      Fail("Cancelled.");
      return false;
    }
    const size_t n = static_cast<size_t>(std::min<u64>(kChunk, size - offset));
    if (!source.ReadAt(offset, buffer.data(), n)) {
      out.Close();
      platform::RemovePath(paths.imagePart);
      Fail(std::format("Read error at {} of {}.", Gigabytes(offset), Gigabytes(size)));
      return false;
    }
    sha.Update(buffer.data(), n);
    if (!out.Write(buffer.data(), n)) {
      out.Close();
      platform::RemovePath(paths.imagePart);
      Fail("Could not write the working copy (is the drive full?).");
      return false;
    }
    offset += n;
    SetProgress(static_cast<float>(static_cast<double>(offset) / static_cast<double>(size)));
  }
  if (!out.Close()) {
    platform::RemovePath(paths.imagePart);
    Fail("Could not finish writing the working copy.");
    return false;
  }
  platform::RemovePath(paths.unpacked);  // of the image before
  platform::RemovePath(paths.image);
  if (!platform::RenamePath(paths.imagePart, paths.image)) {
    Fail("Could not move the working copy into place.");
    return false;
  }

  manifest.imageSha1 = Sha1::ToHex(sha.Finish());
  manifest.imageSize = size;
  const auto& known = request_.version.sha1;
  manifest.knownGoodDump = std::find(known.begin(), known.end(), manifest.imageSha1) != known.end();
  log::Info("Working copy of {} written: {} (SHA-1 {}, {})", request_.importer->GameName(), paths.image, manifest.imageSha1,
            manifest.knownGoodDump ? "matches a known good dump" : "no reference dump recorded for it");
  return true;
}

bool InstallJob::Unpack(const InstallPaths& paths, const Manifest& manifest) {
  SetStage(JobStage::Unpacking, "Unpacking game files");
  vfs::IsoImage image;
  std::string error;
  if (!image.Open(paths.image, &error)) {
    Fail(std::format("The working copy could not be read: {}", error));
    return false;
  }
  Discard(paths, paths.filesPart);
  Discard(paths, paths.artPart);
  if (!platform::CreateDirectories(paths.filesPart) || !platform::CreateDirectories(paths.artPart)) {
    Fail(std::format("Could not create {}.", paths.filesPart));
    return false;
  }
  const platform::FileStamp disc = platform::StampOf(paths.image).value_or(platform::FileStamp{});
  KeptFiles kept(paths.unpacked, paths.files, std::format("{} {} {} unpack {}", manifest.imageSha1, disc.size, disc.time, request_.importer->UnpackVersion()));
  ImportContext ctx{image, paths.filesPart, cancel_,
                    [this](u64 done, u64 total) {
                      SetProgress(total ? static_cast<float>(static_cast<double>(done) / static_cast<double>(total)) : 1.0f);
                    },
                    {},
                    paths.artPart,
                    &kept};
  if (!request_.importer->Unpack(ctx)) {
    Discard(paths, paths.filesPart);
    Discard(paths, paths.artPart);
    Fail(ctx.error.empty() ? std::string("Unpacking failed.") : ctx.error);
    return false;
  }

  // Swap the new files in only once they are complete.
  SetStage(JobStage::Finishing, "Finishing");
  // The old ones step aside in one go rather than being deleted first: where one is in use (the game runs in another copy
  // of the launcher), nothing is lost and the install stays as it was. They are deleted once the game can be played.
  std::string old;
  const bool had = platform::PathExists(paths.files);
  if (had) old = SetAside(paths, paths.files);
  const bool aside = !had || !old.empty();
  if (!aside || !platform::RenamePath(paths.filesPart, paths.files)) {
    if (!old.empty()) platform::RenamePath(old, paths.files);
    Discard(paths, paths.filesPart);
    Discard(paths, paths.artPart);
    Fail(aside ? "Could not move the unpacked files into place."
               : "The game's files are in use, so they were left as they are. Close other copies of SSX Universe and start it again.");
    return false;
  }
  if (!kept.Save()) log::Warn("Could not write {}: the next rebuild unpacks every file", paths.unpacked);
  log::Info("{}: {} files, {} of them kept as they were", request_.importer->GameName(), kept.Count(), kept.Kept());
  // The same for the art, which the launcher may be reading at this moment.
  std::string oldArt;
  const bool hadArt = platform::PathExists(paths.art);
  if (hadArt) oldArt = SetAside(paths, paths.art);
  if ((hadArt && oldArt.empty()) || !platform::RenamePath(paths.artPart, paths.art)) {
    if (!oldArt.empty()) platform::RenamePath(oldArt, paths.art);
    Discard(paths, paths.artPart);
    log::Warn("Could not move the launcher art into place ({})", paths.art);  // cosmetic: keep going
  }
  return true;
}

void InstallJob::Run() {
  if (!request_.importer) {
    Fail("No importer.");
    return;
  }
  const InstallPaths paths = InstallPaths::For(request_.libraryRoot, request_.importer->GameId(), request_.version.versionId);
  if (!platform::CreateDirectories(paths.root)) {
    Fail(std::format("Could not create the library folder {}.", paths.root));
    return;
  }

  Manifest manifest;
  manifest.gameId = request_.importer->GameId();
  manifest.versionId = request_.version.versionId;
  manifest.bootSerial = request_.version.bootSerial;
  manifest.importerVersion = request_.importer->ImporterVersion();

  if (request_.kind == JobKind::Install) {
    manifest.sourceName = request_.sourceName;
    // The manifest describes a finished install; remove it until this one finishes.
    platform::RemovePath(paths.manifest);
    if (!Copy(paths, manifest)) return;
  } else {
    std::vector<u8> bytes;
    std::optional<Manifest> old;
    if (platform::ReadFile(paths.manifest, bytes)) {
      old = ParseManifest(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    }
    if (!old || !platform::PathExists(paths.image)) {
      Fail("The kept disc image is missing. Install the game again from its disc or ISO.");
      return;
    }
    manifest.sourceName = old->sourceName;
    manifest.imageSha1 = old->imageSha1;
    manifest.imageSize = old->imageSize;
    manifest.knownGoodDump = old->knownGoodDump;
  }

  if (!Unpack(paths, manifest)) return;

  if (!platform::WriteFile(paths.manifest, SerializeManifest(manifest))) {
    Fail("Could not write the install record.");
    return;
  }
  log::Info("{} {} finished ({})", request_.importer->GameName(), request_.kind == JobKind::Install ? "install" : "rebuild",
            paths.root);
  std::lock_guard lock(mutex_);
  result_ = manifest;
  status_.stage = JobStage::Done;
  status_.progress = 1.0f;
  status_.message = "Installed";
}

}  // namespace ssx::install
