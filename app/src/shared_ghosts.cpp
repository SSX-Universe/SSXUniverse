#include "shared_ghosts.h"

#include "ssx/core/log.h"
#include "ssx/launcher/settings.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cctype>
#include <format>

namespace ssx::app {
namespace {

constexpr const char* kEnding = ".ghost";
constexpr u64 kLargest = 16u << 20;  // bytes; the longest run there can be is a good deal smaller

bool IsGhostFile(const std::string& name) {
  const std::string_view ending(kEnding);
  return name.size() > ending.size() && std::equal(ending.begin(), ending.end(), name.end() - static_cast<std::ptrdiff_t>(ending.size()), [](char a, char b) { return a == std::tolower(static_cast<unsigned char>(b)); });
}

bool Read(const std::string& path, online::Ghost& run, std::string* error) {
  std::vector<u8> file;
  if (!platform::ReadFile(path, file)) {
    if (error) *error = "the file can't be read";
    return false;
  }
  return online::ReadGhost(file, run, error);
}

SharedGhosts::Entry EntryOf(const std::string& path, online::Ghost run) {
  run.inputs = {}, run.marks = {};
  return {path, launcher::SanitizeUsername(run.player), std::move(run)};
}

// What a file can be called on every system.
std::string FileNameOf(const std::string& name) {
  std::string out;
  for (const char c : name) out += static_cast<unsigned char>(c) < 0x20 || std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos ? '-' : c;
  return out;
}

// One that nothing is called yet.
std::string FreePath(const std::string& folder, const std::string& stem) {
  std::string path = platform::JoinPath(folder, stem + kEnding);
  for (int i = 2; platform::PathExists(path); ++i) path = platform::JoinPath(folder, std::format("{} ({}){}", stem, i, kEnding));
  return path;
}

}  // namespace

bool SharedGhosts::IsGhost(const std::string& path) { return IsGhostFile(path); }

bool SharedGhosts::Refresh() {
  std::vector<std::pair<std::string, i64>> files;
  for (const platform::DirectoryEntry& e : platform::ListDirectory(folder_)) {
    if (!e.isDirectory && e.size <= kLargest && IsGhostFile(e.name)) files.emplace_back(e.name, e.modifiedUnix * 31 + static_cast<i64>(e.size));
  }
  std::sort(files.begin(), files.end());
  if (files == seen_) return false;
  seen_ = std::move(files);
  entries_.clear();
  for (const auto& [name, state] : seen_) {
    std::string error;
    if (online::Ghost run; Read(platform::JoinPath(folder_, name), run, &error)) entries_.push_back(EntryOf(platform::JoinPath(folder_, name), std::move(run)));
    else log::Warn("SSX Online: {} is no ghost: {}", name, error);
  }
  std::stable_sort(entries_.begin(), entries_.end(), [](const Entry& a, const Entry& b) {
    if (a.run.rules.kind != b.run.rules.kind) return a.run.rules.kind < b.run.rules.kind;
    if (a.run.rules.kind == online::EventKind::Slopestyle && a.run.points != b.run.points) return a.run.points > b.run.points;
    return a.run.time < b.run.time;
  });
  return true;
}

std::optional<SharedGhosts::Entry> SharedGhosts::Add(const std::string& path, std::string* error) {
  online::Ghost run;
  if (!Read(path, run, error)) return std::nullopt;
  std::vector<u8> file;
  platform::ReadFile(path, file);
  // One that is there already stays as it is.
  for (const Entry& e : entries_) {
    if (std::vector<u8> there; platform::ReadFile(e.path, there) && there == file) return e;
  }
  std::string stem = platform::FileName(path);
  stem.resize(stem.size() - std::min(stem.size(), std::string_view(kEnding).size()));
  const std::string to = FreePath(folder_, FileNameOf(stem));
  platform::CreateDirectories(folder_);
  if (!platform::WriteFile(to, {reinterpret_cast<const char*>(file.data()), file.size()})) {
    if (error) *error = "it can't be copied to the Ghosts folder";
    return std::nullopt;
  }
  Refresh();
  return EntryOf(to, std::move(run));
}

bool SharedGhosts::Remove(const std::string& path) {
  if (std::none_of(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.path == path; })) return false;
  const bool gone = platform::RemovePath(path);
  Refresh();
  return gone;
}

std::string SharedGhosts::Export(const std::string& ghost, const std::string& name, const std::string& player) const {
  online::Ghost run;
  std::string error;
  if (!Read(ghost, run, &error)) {
    log::Warn("SSX Online: {} can't be handed on: {}", ghost, error);
    return {};
  }
  run.player = player;
  const std::vector<u8> file = online::WriteGhost(run);
  const std::string folder = platform::JoinPath(folder_, "Exported");
  platform::CreateDirectories(folder);
  const std::string to = FreePath(folder, FileNameOf(name));
  return platform::WriteFile(to, {reinterpret_cast<const char*>(file.data()), file.size()}) ? to : std::string();
}

}  // namespace ssx::app
