#include "ssx/vfs/zip_reader.h"

#include <algorithm>
#include <cstring>
#include <unordered_set>

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
// Its inflate and CRC: the rest is switched off in it. Everything of it is private to this file.
#define MINIZ_USE_UNALIGNED_LOADS_AND_STORES 0
#include "miniz.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace ssx::vfs {
namespace {

u16 Read16(const u8* p) { return static_cast<u16>(p[0] | (p[1] << 8)); }
u32 Read32(const u8* p) { return p[0] | (u32{p[1]} << 8) | (u32{p[2]} << 16) | (u32{p[3]} << 24); }

// Whether every part of a path is a plain name that any of our systems can have.
bool SafeName(const std::string& name) {
  if (name.empty() || name.size() > 160) return false;
  for (size_t at = 0; at <= name.size();) {
    const size_t end = std::min(name.find('/', at), name.size());
    const std::string part = name.substr(at, end - at);
    // Windows drops a dot or a space at the end, so that such a name is another one's.
    if (part.empty() || part.back() == '.' || part.back() == ' ') return false;
    at = end + 1;
  }
  return std::none_of(name.begin(), name.end(), [](char c) { return static_cast<u8>(c) < 32 || std::strchr(":*?\"<>|", c) != nullptr; });
}

bool ValidUtf8(const std::string& s) {
  for (size_t i = 0; i < s.size();) {
    const u8 c = static_cast<u8>(s[i]);
    const size_t more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : 9;
    if (more == 9 || s.size() - i <= more) return false;
    for (size_t k = 1; k <= more; ++k) {
      if ((static_cast<u8>(s[i + k]) & 0xC0) != 0x80) return false;
    }
    i += more + 1;
  }
  return true;
}

}  // namespace

bool ZipReader::Open(const std::string& path, std::string& error) {
  entries_.clear();
  const auto fail = [&](const char* why) {
    entries_.clear();
    file_.Close();
    error = why;
    return false;
  };
  if (!file_.Open(path)) return fail("The file can't be opened.");
  constexpr u64 kEnd = 22;
  const u64 size = file_.Size();
  if (size < kEnd) return fail("This isn't a zip file.");

  // The end record is last, but for a comment of up to 64 KB.
  std::vector<u8> tail(static_cast<size_t>(std::min<u64>(size, kEnd + 0xFFFF)));
  if (!file_.ReadAt(size - tail.size(), tail.data(), tail.size())) return fail("The file can't be read.");
  size_t end = tail.size() - kEnd + 1;
  while (end > 0) {
    --end;
    if (Read32(tail.data() + end) == 0x06054B50 && end + kEnd + Read16(tail.data() + end + 20) == tail.size()) break;
    if (end == 0) return fail("This isn't a zip file, or it isn't all there.");
  }
  const u8* const record = tail.data() + end;
  const u32 count = Read16(record + 10), length = Read32(record + 12);
  directory_ = Read32(record + 16);
  if (count == 0xFFFF || length == 0xFFFFFFFF || directory_ == 0xFFFFFFFF) return fail("The zip is too big: it can have 4 GB and 65,000 files.");
  if (Read16(record + 4) != 0 || Read16(record + 6) != 0 || Read16(record + 8) != count) return fail("The zip is in several parts.");
  if (directory_ + length > size - tail.size() + end) return fail("The zip is damaged.");

  std::vector<u8> list(length);
  if (length > 0 && !file_.ReadAt(directory_, list.data(), list.size())) return fail("The file can't be read.");
  std::unordered_set<std::string> names;
  size_t at = 0;
  for (u32 i = 0; i < count; ++i) {
    if (list.size() - at < 46 || Read32(list.data() + at) != 0x02014B50) return fail("The zip is damaged.");
    const u8* const h = list.data() + at;
    const size_t nameLength = Read16(h + 28), whole = 46 + nameLength + Read16(h + 30) + Read16(h + 32);
    if (list.size() - at < whole) return fail("The zip is damaged.");
    at += whole;
    Entry e;
    e.name.assign(reinterpret_cast<const char*>(h) + 46, nameLength);
    std::replace(e.name.begin(), e.name.end(), '\\', '/');  // some Windows tools write those
    const bool folder = e.name.ends_with('/');
    if (folder) e.name.pop_back();
    // What macOS adds of its own.
    if (e.name.starts_with("__MACOSX") || e.name.ends_with(".DS_Store")) continue;
    if (!ValidUtf8(e.name) || !SafeName(e.name)) return fail("The zip has a file name in it that can't be used here.");
    if (folder) continue;
    if (Read16(h + 8) & 1) return fail("The zip has a password.");
    if (h[5] == 3 && (Read32(h + 38) >> 28) == 0xA) return fail("The zip has links in it.");  // made on Unix
    const u16 method = Read16(h + 10);
    if (method != 0 && method != 8) return fail("The zip is packed in a way that isn't supported. Make it with the usual (Deflate) one.");
    e.deflated = method == 8;
    e.crc = Read32(h + 16), e.packed = Read32(h + 20), e.size = Read32(h + 24), e.header = Read32(h + 42);
    if (e.header + 30 + nameLength + e.packed > directory_ || (!e.deflated && e.packed != e.size)) return fail("The zip is damaged.");
    std::string lower = e.name;
    for (char& c : lower) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    if (!names.insert(std::move(lower)).second) return fail("The zip has two files of the same name.");
    // Deflate makes nothing smaller than a 1032nd of what it was: one that says so would only fill the memory.
    if (e.size > e.packed * 1032 + 64) return fail("The zip is damaged.");
    entries_.push_back(std::move(e));
  }
  return true;
}

bool ZipReader::Read(const Entry& entry, u64 most, std::vector<u8>& out) {
  out.clear();
  if (entry.size > most) return false;
  u8 header[30];
  if (!file_.ReadAt(entry.header, header, sizeof(header)) || Read32(header) != 0x04034B50) return false;
  const u64 data = entry.header + sizeof(header) + Read16(header + 26) + Read16(header + 28);
  if (data + entry.packed > directory_) return false;
  std::vector<u8> packed(static_cast<size_t>(entry.packed));
  if (!packed.empty() && !file_.ReadAt(data, packed.data(), packed.size())) return false;
  if (entry.deflated) {
    out.resize(static_cast<size_t>(entry.size));
    u8 nothing = 0;  // an empty file still has an end to be read, and nowhere to go
    const size_t got = tinfl_decompress_mem_to_mem(out.empty() ? &nothing : out.data(), out.size(), packed.data(), packed.size(), 0);
    if (got != out.size()) return out.clear(), false;
  } else {
    out = std::move(packed);
  }
  if (static_cast<u32>(mz_crc32(MZ_CRC32_INIT, out.data(), out.size())) != entry.crc) return out.clear(), false;
  return true;
}

}  // namespace ssx::vfs
