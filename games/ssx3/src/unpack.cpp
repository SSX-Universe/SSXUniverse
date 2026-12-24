#include "unpack.h"

#include "ssx/core/log.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::games::ssx3 {
namespace {

constexpr size_t kChunk = 8u << 20;
constexpr u32 kMostTable = 16u << 20;   // of an archive's list of files; the largest here takes 40 KB
constexpr u32 kMostPacked = 64u << 20;  // of a RefPack file, which is unpacked in memory; the largest here is under 1 MB
constexpr std::string_view kEnding = ".BIG";

struct Archive {
  const vfs::IsoEntry* entry;
  std::string folder;  // on the disc's terms: "DATA/CHAR/MDLPS2"
  std::vector<common::BigMember> members;
};

std::string Upper(std::string_view text) {
  std::string out(text);
  for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return out;
}

// The member's path with '/', or "" if it can't be a file of its own within the folder on every system.
std::string FilePath(const std::string& member) {
  std::string path = member;
  std::replace(path.begin(), path.end(), '\\', '/');
  if (path.empty() || std::any_of(path.begin(), path.end(), [](char c) { return static_cast<unsigned char>(c) < ' ' || std::string_view("*?:<>\"|").find(c) != std::string_view::npos; })) return {};
  for (size_t start = 0; start <= path.size();) {
    const size_t end = std::min(path.find('/', start), path.size());
    const std::string_view part(path.data() + start, end - start);
    if (part.empty() || part.back() == '.' || part.back() == ' ') return {};
    // Windows keeps these names for devices, with any ending.
    const std::string stem = Upper(part.substr(0, part.find('.')));
    if (stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL" || (stem.size() == 4 && (stem.starts_with("COM") || stem.starts_with("LPT")) && std::isdigit(static_cast<unsigned char>(stem[3])))) return {};
    start = end + 1;
  }
  return path;
}

bool ReadTable(vfs::IsoImage& image, const vfs::IsoEntry& entry, std::vector<common::BigMember>& members, std::string& error) {
  u8 head[16];
  if (entry.size < sizeof(head) || !image.ReadFileRange(entry, 0, head, sizeof(head))) {
    error = "it is cut short";
    return false;
  }
  const u32 bytes = std::clamp<u32>(u32{head[12]} << 24 | u32{head[13]} << 16 | u32{head[14]} << 8 | u32{head[15]}, sizeof(head), kMostTable);
  std::vector<u8> table(static_cast<size_t>(std::min<u64>(bytes, entry.size)));
  if (!image.ReadFileRange(entry, 0, table.data(), table.size())) {
    error = "it can't be read";
    return false;
  }
  return common::ReadBigArchive(table, members, &error, entry.size);
}

// Writes a member's data to `path`, unpacked if it is packed.
bool WriteMember(install::ImportContext& ctx, const Archive& archive, const common::BigMember& member, const std::string& path,
                 std::vector<u8>& buffer, const std::function<void(u64)>& moved) {
  platform::FileWriter writer;
  if (!writer.Open(path)) {
    ctx.error = std::format("Could not create {}.", path);
    return false;
  }
  const auto write = [&](std::span<const u8> bytes) {
    if (bytes.empty() || writer.Write(bytes.data(), bytes.size())) return true;
    ctx.error = std::format("Could not write {} (is the drive full?).", path);
    return false;
  };
  for (u64 offset = 0; offset < member.size;) {
    if (ctx.cancel) {
      ctx.error = "Cancelled.";
      return false;
    }
    // A packed file is taken whole, anything else in pieces.
    size_t n = static_cast<size_t>(std::min<u64>(kChunk, member.size - offset));
    if (buffer.size() < n) buffer.resize(n);
    if (!ctx.image.ReadFileRange(*archive.entry, member.offset + offset, buffer.data(), n)) {
      ctx.error = std::format("Could not read {} from the disc image.", archive.entry->path);
      return false;
    }
    if (offset == 0 && member.size <= kMostPacked && common::IsRefPack(std::span(buffer).first(n))) {
      if (n < member.size) {
        buffer.resize(member.size);
        if (!ctx.image.ReadFileRange(*archive.entry, u64{member.offset} + n, buffer.data() + n, member.size - n)) {
          ctx.error = std::format("Could not read {} from the disc image.", archive.entry->path);
          return false;
        }
        n = member.size;
      }
      std::vector<u8> unpacked;
      const bool whole = common::RefPackDecompress(std::span(buffer).first(n), unpacked);
      if (!whole) log::Warn("SSX 3: {} in {} is damaged and stays packed", member.path, archive.entry->path);
      if (!write(whole ? std::span<const u8>(unpacked) : std::span<const u8>(buffer).first(n))) return false;
    } else if (!write(std::span(buffer).first(n))) {
      return false;
    }
    offset += n;
    moved(n);
  }
  if (!writer.Close()) {
    ctx.error = std::format("Could not finish writing {}.", path);
    return false;
  }
  return true;
}

}  // namespace

bool UnpackDisc(install::ImportContext& ctx, const std::function<bool(const vfs::IsoEntry&)>& include) {
  std::vector<Archive> archives;
  std::set<std::string> asFolder, names;  // archives by their path; everything the disc has, in capitals
  u64 total = 0, inArchives = 0;
  for (const vfs::IsoEntry& e : ctx.image.Entries()) {
    names.insert(Upper(e.path));
    if (e.isDirectory || (include && !include(e))) continue;
    total += e.size;
    if (e.path.size() <= kEnding.size() || !Upper(e.path).ends_with(kEnding)) continue;
    Archive archive{&e, e.path.substr(0, e.path.size() - kEnding.size()), {}};
    std::string error;
    if (!ReadTable(ctx.image, e, archive.members, error)) {
      log::Warn("SSX 3: {} stays an archive: {}", e.path, error);
      continue;
    }
    asFolder.insert(e.path);
    inArchives += e.size;
    archives.push_back(std::move(archive));
  }
  for (const Archive& a : archives) {
    if (names.contains(Upper(a.folder))) {
      ctx.error = std::format("The disc has both {} and something called {}.", a.entry->path, a.folder);
      return false;
    }
  }
  // Packed files grow, by 0.2 GB on the NTSC-U disc; 0 is a drive that doesn't say.
  constexpr u64 kSpare = 512ull << 20;
  if (const u64 room = platform::FreeDiskSpace(ctx.outputDir); room != 0 && room < total + kSpare) {
    constexpr double kGigabyte = 1024.0 * 1024.0 * 1024.0;
    ctx.error = std::format("Not enough disk space: needs about {:.1f} GB, {:.1f} GB free.", static_cast<double>(total + kSpare) / kGigabyte, static_cast<double>(room) / kGigabyte);
    return false;
  }

  const u64 loose = total - inArchives;
  install::ImportContext plain{ctx.image, ctx.outputDir, ctx.cancel, [&](u64 done, u64) { if (ctx.progress) ctx.progress(done, total); }, {}, {}};
  if (!install::ExtractFiles(plain, [&](const vfs::IsoEntry& e) { return (!include || include(e)) && !asFolder.contains(e.path); })) {
    ctx.error = plain.error;
    return false;
  }

  std::vector<u8> buffer;
  u64 before = loose;
  size_t files = 0;
  for (const Archive& a : archives) {
    const std::string folder = platform::JoinPath(ctx.outputDir, a.folder);
    if (!platform::CreateDirectories(folder)) {  // an archive with nothing in it is still asked for
      ctx.error = std::format("Could not create {}.", folder);
      return false;
    }
    std::set<std::string> written;
    u64 done = 0;
    for (const common::BigMember& m : a.members) {
      const std::string path = FilePath(m.path);
      if (path.empty()) {
        ctx.error = std::format("{} has a file that can't be unpacked ({}).", a.entry->path, m.path);
        return false;
      }
      if (!written.insert(Upper(path)).second) continue;  // the game finds the first of a name
      const auto moved = [&](u64 bytes) {
        done += bytes;
        if (ctx.progress) ctx.progress(before + std::min<u64>(done, a.entry->size), total);
      };
      if (!WriteMember(ctx, a, m, platform::JoinPath(folder, path), buffer, moved)) return false;
      ++files;
    }
    before += a.entry->size;
  }
  if (ctx.progress) ctx.progress(total, total);
  log::Info("SSX 3: {} archives unpacked into {} files", archives.size(), files);
  return true;
}

}  // namespace ssx::games::ssx3
