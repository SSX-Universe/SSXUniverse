#include "ssx/vfs/file_set.h"

#include "ssx/platform/filesystem.h"

#include <algorithm>

namespace ssx::vfs {
namespace {

void Walk(const std::string& folder, const std::string& inside, const std::function<void(const std::string&, const platform::DirectoryEntry&)>& with, int depth) {
  if (depth > 32) return;
  std::vector<platform::DirectoryEntry> entries = platform::ListDirectory(folder);
  std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) { return a.name < b.name; });
  for (const platform::DirectoryEntry& e : entries) {
    if (e.isDirectory) Walk(platform::JoinPath(folder, e.name), inside + e.name + "/", with, depth + 1);
    else with(inside + e.name, e);
  }
}

bool SameName(const std::string& a, const std::string& b) {
  const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [&](char x, char y) { return lower(x) == lower(y); });
}

}  // namespace

void WalkFolder(const std::string& folder, const std::function<void(const std::string&, const platform::DirectoryEntry&)>& with) { Walk(folder, "", with, 0); }

bool FileSet::Open(const std::string& path, std::string& error) {
  if (!platform::IsDirectory(path)) return zip_.Open(path, error);
  folder_ = path;
  WalkFolder(path, [&](const std::string& name, const platform::DirectoryEntry& e) { files_.push_back({.name = name, .size = e.size}); });
  return true;
}

const FileSet::Entry* FileSet::Find(const std::string& name) const {
  for (const Entry& e : Entries()) {
    if (SameName(e.name, name)) return &e;
  }
  return nullptr;
}

bool FileSet::Read(const Entry& e, u64 most, std::vector<u8>& out) {
  if (folder_.empty()) return zip_.Read(e, most, out);
  platform::FileReader file;
  if (e.size > most || !file.Open(platform::JoinPath(folder_, e.name)) || file.Size() > most) return false;
  out.resize(static_cast<size_t>(file.Size()));
  return out.empty() || file.ReadAt(0, out.data(), out.size());
}

}  // namespace ssx::vfs
