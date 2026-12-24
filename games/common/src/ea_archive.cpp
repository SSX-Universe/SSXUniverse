#include "ssx/games/common/ea_archive.h"

#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <utility>

namespace ssx::games::common {
namespace {

constexpr size_t kHeader = 16;
constexpr u32 kMostTable = 16u << 20;  // of an archive's own list of files; the largest in SSX 3 takes 40 KB
constexpr size_t kPackedMark = 5;      // what IsRefPack looks at

std::string Fold(std::string_view name) {
  std::string out(name);
  for (char& c : out) {
    if (c == '\\') c = '/';
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return out;
}

}  // namespace

struct EaArchive::Stream {
  const File* file = nullptr;  // null for the archive itself
  platform::FileReader reader;
};

EaArchive::EaArchive() = default;
EaArchive::~EaArchive() = default;
EaArchive::EaArchive(EaArchive&&) noexcept = default;
EaArchive& EaArchive::operator=(EaArchive&&) noexcept = default;

void EaArchive::Close() {
  open_ = false;
  folder_.clear();
  streams_.clear();
  names_.clear();
  packed_.clear();
  files_.clear();
}

bool EaArchive::Open(const std::string& path, std::string* error) {
  Close();
  constexpr std::string_view kEnding = ".big";
  const bool named = path.size() > kEnding.size() && Fold(path).ends_with(kEnding);
  if (!(named && OpenFolder(path.substr(0, path.size() - kEnding.size()))) && !OpenArchive(path, error)) {
    Close();
    return false;
  }
  packed_.assign(files_.size(), Packed::Unknown);
  for (size_t i = 0; i < files_.size(); ++i) names_.try_emplace(Fold(files_[i].path), i);  // the first of a name, as the games find it
  open_ = true;
  return true;
}

bool EaArchive::OpenFolder(const std::string& folder) {
  if (!platform::IsDirectory(folder)) return false;
  folder_ = folder;
  AddFolder({}, 0);
  std::sort(files_.begin(), files_.end(), [](const File& a, const File& b) { return a.path < b.path; });
  return true;
}

void EaArchive::AddFolder(const std::string& inside, int depth) {
  constexpr int kDeepest = 16;  // archives' names go two folders deep; this ends a folder that links to itself
  const std::string prefix = inside.empty() ? inside : inside + "/";
  for (const platform::DirectoryEntry& e : platform::ListDirectory(platform::JoinPath(folder_, inside))) {
    if (e.isDirectory) {
      if (depth < kDeepest) AddFolder(prefix + e.name, depth + 1);
    } else if (e.size <= UINT32_MAX) {
      files_.push_back({prefix + e.name, static_cast<u32>(e.size), 0});
    }
  }
}

bool EaArchive::OpenArchive(const std::string& path, std::string* error) {
  const auto fail = [&](const char* why) {
    if (error) *error = why;
    return false;
  };
  Stream& archive = streams_.emplace_back();
  if (!archive.reader.Open(path)) return fail("it isn't there");
  std::vector<u8> table(kHeader);
  if (!archive.reader.ReadAt(0, table.data(), table.size())) return fail("not a BIGF/BIG4 archive");
  // The table ends where the header says; what a wrong one leaves out is noticed below.
  const u32 tableBytes = u32{table[12]} << 24 | u32{table[13]} << 16 | u32{table[14]} << 8 | u32{table[15]};
  table.resize(static_cast<size_t>(std::min<u64>(std::clamp<u32>(tableBytes, kHeader, kMostTable), archive.reader.Size())));
  std::vector<BigMember> members;
  if (!archive.reader.ReadAt(0, table.data(), table.size()) || !ReadBigArchive(table, members, error, archive.reader.Size())) return false;
  for (BigMember& m : members) files_.push_back({std::move(m.path), m.size, m.offset});
  return true;
}

const EaArchive::File* EaArchive::Find(std::string_view name) const {
  const auto it = names_.find(Fold(name));
  return it == names_.end() ? nullptr : &files_[it->second];
}

bool EaArchive::ReadStored(const File& file, u64 offset, void* dst, size_t size) {
  if (offset > file.size || size > file.size - offset) return false;
  if (size == 0) return true;
  if (folder_.empty()) return streams_.front().reader.ReadAt(file.offset + offset, dst, size);
  const auto open = std::find_if(streams_.begin(), streams_.end(), [&](const Stream& s) { return s.file == &file; });
  if (open != streams_.end()) {
    streams_.splice(streams_.begin(), streams_, open);
  } else {
    if (streams_.size() >= kMostOpen) streams_.pop_back();
    Stream& stream = streams_.emplace_front();
    stream.file = &file;
    if (!stream.reader.Open(platform::JoinPath(folder_, file.path))) {
      streams_.pop_front();
      return false;
    }
  }
  return streams_.front().reader.ReadAt(offset, dst, size);
}

bool EaArchive::Read(const File& file, std::vector<u8>& out) {
  out.resize(file.size);
  if (!ReadStored(file, 0, out.data(), out.size())) {
    out.clear();
    return false;
  }
  if (!IsRefPack(out)) return true;
  std::vector<u8> unpacked;
  const bool whole = RefPackDecompress(out, unpacked);
  out = whole ? std::move(unpacked) : std::vector<u8>();
  return whole;
}

bool EaArchive::ReadAt(const File& file, u64 offset, void* dst, size_t size) {
  Packed& packed = packed_[static_cast<size_t>(&file - files_.data())];
  if (packed == Packed::Unknown) {
    u8 mark[kPackedMark] = {};
    const size_t have = std::min<size_t>(file.size, sizeof(mark));
    if (!ReadStored(file, 0, mark, have)) return false;
    packed = IsRefPack(std::span<const u8>(mark, have)) ? Packed::Yes : Packed::No;
  }
  return packed == Packed::No && ReadStored(file, offset, dst, size);
}

}  // namespace ssx::games::common
