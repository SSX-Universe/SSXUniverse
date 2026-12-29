#include "replays.h"

#include "ssx/core/log.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <format>

namespace ssx::app {
namespace {

constexpr std::string_view kEnding = ".replay";

// Only the start of the file: there can be a lot of them, of several MB each.
bool ReadInfo(const std::string& path, online::ReplayInfo& info) {
  platform::FileReader file;
  if (!file.Open(path)) return false;
  std::vector<u8> start(static_cast<size_t>(std::min<u64>(file.Size(), online::kReplayInfo)));
  return file.ReadAt(0, start.data(), start.size()) && online::ReadReplayInfo(start, info);
}

}  // namespace

std::string Replays::FolderOf(bool kept) const { return kept ? platform::JoinPath(folder_, "Kept") : folder_; }

bool Replays::Refresh() {
  std::vector<std::string> files;
  std::vector<std::pair<std::string, bool>> paths;
  for (const bool kept : {false, true}) {
    for (const platform::DirectoryEntry& e : platform::ListDirectory(FolderOf(kept))) {
      if (e.isDirectory || !e.name.ends_with(kEnding)) continue;
      paths.emplace_back(platform::JoinPath(FolderOf(kept), e.name), kept);
      files.push_back(std::format("{} {} {}", paths.back().first, e.size, e.modifiedUnix));
    }
  }
  if (files == seen_) return false;
  seen_ = std::move(files);
  entries_.clear();
  for (auto& [path, kept] : paths) {
    if (online::ReplayInfo info; ReadInfo(path, info)) entries_.push_back({std::move(path), kept, std::move(info)});
    else log::Warn("SSX Online: {} is no replay that this version can show", path);
  }
  std::stable_sort(entries_.begin(), entries_.end(), [](const Entry& a, const Entry& b) {
    return a.info.when != b.info.when ? a.info.when > b.info.when : platform::FileName(a.path) < platform::FileName(b.path);  // the same place wherever it is kept
  });
  return true;
}

bool Replays::Add(const online::Replay& replay) {
  const std::vector<u8> file = online::WriteReplay(replay);
  std::string course = replay.run.courseId;
  for (char& c : course) {
    if (std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos || static_cast<unsigned char>(c) < 0x20) c = '-';
  }
  platform::CreateDirectories(folder_);
  const std::string path = platform::JoinPath(folder_, std::format("{}_{}{}", replay.run.when, course, kEnding));
  if (!platform::WriteFile(path, {reinterpret_cast<const char*>(file.data()), file.size()})) {
    log::Warn("SSX Online: the replay can't be written to {}", path);
    return false;
  }
  log::Info("SSX Online: the race is kept as a replay, {} steps in {:.1f} MB: {}", replay.run.inputs.size(), static_cast<double>(file.size()) / (1 << 20), path);
  DropOldest();
  return true;
}

void Replays::DropOldest() {
  Refresh();
  size_t last = 0;
  std::vector<std::string> old;
  for (const Entry& e : entries_) {
    if (!e.kept && ++last > kLast) old.push_back(e.path);
  }
  for (const std::string& path : old) platform::RemovePath(path);
  if (!old.empty()) Refresh();
}

bool Replays::Keep(const std::string& path, bool on) {
  const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.path == path; });
  if (it == entries_.end() || it->kept == on) return false;
  platform::CreateDirectories(FolderOf(on));
  const std::string to = platform::JoinPath(FolderOf(on), platform::FileName(path));
  if (platform::PathExists(to) || !platform::RenamePath(path, to)) return false;
  Refresh();
  return true;
}

bool Replays::Remove(const std::string& path) {
  if (std::none_of(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.path == path; })) return false;
  const bool gone = platform::RemovePath(path);
  Refresh();
  return gone;
}

}  // namespace ssx::app
