#include "ssx/games/common/ea_big.h"

#include <algorithm>

namespace ssx::games::common {
namespace {

u32 ReadBe32(std::span<const u8> d, size_t at) {
  return (u32{d[at]} << 24) | (u32{d[at + 1]} << 16) | (u32{d[at + 2]} << 8) | u32{d[at + 3]};
}

char Fold(char c) {
  if (c == '\\') return '/';
  if (c >= 'A' && c <= 'Z') return static_cast<char>(c - 'A' + 'a');
  return c;
}

}  // namespace

bool ReadBigArchive(std::span<const u8> d, std::vector<BigMember>& out, std::string* error, u64 archiveSize) {
  out.clear();
  archiveSize = std::max<u64>(archiveSize, d.size());
  auto fail = [&](const char* why) {
    if (error) *error = why;
    out.clear();
    return false;
  };
  // Header: "BIGF" or "BIG4", archive size (u32 little-endian, not needed), member count and
  // header size (u32 big-endian). Then per member: offset and size (u32 big-endian) and a
  // NUL-terminated path.
  if (d.size() < 16 || d[0] != 'B' || d[1] != 'I' || d[2] != 'G' || (d[3] != 'F' && d[3] != '4')) {
    return fail("not a BIGF/BIG4 archive");
  }
  const u32 count = ReadBe32(d, 8);
  if (count > d.size() / 9) return fail("member count is larger than the archive could hold");
  size_t at = 16;
  for (u32 i = 0; i < count; ++i) {
    if (at + 8 > d.size()) return fail("member table runs past the end");
    BigMember m;
    m.offset = ReadBe32(d, at);
    m.size = ReadBe32(d, at + 4);
    at += 8;
    while (at < d.size() && d[at] != 0) m.path.push_back(static_cast<char>(d[at++]));
    if (at >= d.size()) return fail("member name runs past the end");
    ++at;  // NUL
    // BIGF4.cs skips zero offsets and paths with '*' (placeholders).
    if (m.offset == 0 || m.path.find('*') != std::string::npos) continue;
    if (static_cast<u64>(m.offset) + m.size > archiveSize) continue;
    m.compressed = m.size >= 2 && u64{m.offset} + 2 <= d.size() && d[m.offset] == 0x10 && d[m.offset + 1] == 0xFB;
    out.push_back(std::move(m));
  }
  return true;
}

bool ReadC0fbArchive(std::span<const u8> d, std::vector<BigMember>& out) {
  // C0 FB, header size and member count (u16 big-endian). Then per member: offset and size (24 bits big-endian) and a
  // NUL-terminated path.
  out.clear();
  if (d.size() < 6 || d[0] != 0xC0 || d[1] != 0xFB) return false;
  const u32 count = (u32{d[4]} << 8) | d[5];
  const auto be24 = [&](size_t at) { return (u32{d[at]} << 16) | (u32{d[at + 1]} << 8) | u32{d[at + 2]}; };
  size_t at = 6;
  for (u32 i = 0; i < count; ++i) {
    if (at + 6 > d.size()) return out.clear(), false;
    BigMember m;
    m.offset = be24(at);
    m.size = be24(at + 3);
    at += 6;
    while (at < d.size() && d[at] != 0) m.path.push_back(static_cast<char>(d[at++]));
    if (at >= d.size()) return out.clear(), false;
    ++at;  // NUL
    if (m.offset == 0 || u64{m.offset} + m.size > d.size()) continue;
    m.compressed = m.size >= 2 && d[m.offset] == 0x10 && d[m.offset + 1] == 0xFB;
    out.push_back(std::move(m));
  }
  return true;
}

std::span<const u8> BigMemberData(std::span<const u8> data, const BigMember& member) {
  if (static_cast<u64>(member.offset) + member.size > data.size()) return {};
  return data.subspan(member.offset, member.size);
}

const BigMember* FindBigMember(const std::vector<BigMember>& members, std::string_view path) {
  for (const BigMember& m : members) {
    if (m.path.size() != path.size()) continue;
    bool same = true;
    for (size_t i = 0; i < path.size() && same; ++i) same = Fold(m.path[i]) == Fold(path[i]);
    if (same) return &m;
  }
  return nullptr;
}

}  // namespace ssx::games::common
