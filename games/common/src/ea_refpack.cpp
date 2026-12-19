#include "ssx/games/common/ea_refpack.h"

#include <algorithm>

namespace ssx::games::common {

bool IsRefPack(std::span<const u8> d) { return d.size() >= 5 && d[1] == 0xFB && (d[0] & 0x3E) == 0x10; }

bool RefPackDecompress(std::span<const u8> d, std::vector<u8>& out) {
  out.clear();
  if (!IsRefPack(d)) return false;
  // Header: flags (0x80: sizes are 4 bytes, not 3; 0x01: the packed size comes first), 0xFB, size (big-endian).
  const size_t sizeBytes = (d[0] & 0x80) ? 4 : 3;
  size_t at = 2 + ((d[0] & 0x01) ? sizeBytes : 0);
  if (at + sizeBytes > d.size()) return false;
  size_t size = 0;
  for (size_t i = 0; i < sizeBytes; ++i) size = (size << 8) | d[at++];
  if (size > (256u << 20)) return false;
  out.reserve(size);

  for (;;) {
    if (at >= d.size()) return false;
    const u32 c = d[at];
    size_t literals = 0, length = 0, distance = 0;
    size_t extra = 0;  // command bytes after the first
    bool last = false;
    if (c < 0x80) extra = 1;
    else if (c < 0xC0) extra = 2;
    else if (c < 0xE0) extra = 3;
    if (at + extra >= d.size()) return false;
    if (c < 0x80) {
      literals = c & 3;
      length = ((c >> 2) & 7) + 3;
      distance = ((c & 0x60) << 3) + d[at + 1] + 1;
    } else if (c < 0xC0) {
      literals = d[at + 1] >> 6;
      length = (c & 0x3F) + 4;
      distance = ((d[at + 1] & 0x3Fu) << 8) + d[at + 2] + 1;
    } else if (c < 0xE0) {
      literals = c & 3;
      length = ((c & 0x0C) << 6) + d[at + 3] + 5;
      distance = ((c & 0x10) << 12) + (u32{d[at + 1]} << 8) + d[at + 2] + 1;
    } else if (c < 0xFC) {
      literals = ((c & 0x1F) << 2) + 4;
    } else {
      literals = c & 3;
      last = true;
    }
    at += 1 + extra;
    if (at + literals > d.size() || out.size() + literals + length > size) return false;
    out.insert(out.end(), d.begin() + static_cast<std::ptrdiff_t>(at), d.begin() + static_cast<std::ptrdiff_t>(at + literals));
    at += literals;
    if (last) return out.size() == size;
    if (length && distance > out.size()) return false;
    for (size_t i = 0; i < length; ++i) out.push_back(out[out.size() - distance]);  // may overlap itself
  }
}

std::vector<u8> RefPackCompress(std::span<const u8> d) {
  constexpr size_t kMaxDistance = 131072, kMaxLength = 1028;
  constexpr int kMaxTries = 128;
  const size_t size = d.size();
  std::vector<u8> out = {0x10, 0xFB, static_cast<u8>(size >> 16), static_cast<u8>(size >> 8), static_cast<u8>(size)};

  // Earlier positions that start with the same three bytes, newest first.
  std::vector<i32> head(1u << 16, -1), previous(size, -1);
  auto hash = [&](size_t i) { return ((d[i] << 8) ^ (d[i + 1] << 4) ^ d[i + 2]) & 0xFFFFu; };
  auto remember = [&](size_t i) {
    if (i + 3 > size) return;
    previous[i] = head[hash(i)];
    head[hash(i)] = static_cast<i32>(i);
  };

  size_t literalStart = 0;
  auto flushLiterals = [&](size_t end) {  // leaves at most 3 for the next command
    while (end - literalStart > 3) {
      const size_t n = std::min<size_t>((end - literalStart) & ~size_t{3}, 112);
      out.push_back(static_cast<u8>(0xE0 + (n >> 2) - 1));
      out.insert(out.end(), d.begin() + static_cast<std::ptrdiff_t>(literalStart), d.begin() + static_cast<std::ptrdiff_t>(literalStart + n));
      literalStart += n;
    }
  };

  size_t at = 0;
  while (at < size) {
    size_t length = 0, distance = 0;
    if (at + 3 <= size) {
      int tries = kMaxTries;
      for (i32 from = head[hash(at)]; from >= 0 && tries-- > 0; from = previous[static_cast<size_t>(from)]) {
        const size_t dist = at - static_cast<size_t>(from);
        if (dist > kMaxDistance) break;
        const size_t limit = std::min(kMaxLength, size - at);
        size_t n = 0;
        while (n < limit && d[static_cast<size_t>(from) + n] == d[at + n]) ++n;
        // Too short for the command that can reach that far.
        if (n < (dist <= 1024 ? 3u : dist <= 16384 ? 4u : 5u)) continue;
        if (n > length) length = n, distance = dist;
      }
    }
    if (!length) {
      remember(at++);
      continue;
    }
    flushLiterals(at);
    const u32 literals = static_cast<u32>(at - literalStart);
    const u32 dist = static_cast<u32>(distance - 1), n = static_cast<u32>(length);
    if (distance <= 1024 && length <= 10) {
      out.push_back(static_cast<u8>(((dist >> 3) & 0x60) | ((n - 3) << 2) | literals));
      out.push_back(static_cast<u8>(dist));
    } else if (distance <= 16384 && length <= 67) {
      out.push_back(static_cast<u8>(0x80 | (n - 4)));
      out.push_back(static_cast<u8>((literals << 6) | (dist >> 8)));
      out.push_back(static_cast<u8>(dist));
    } else {
      out.push_back(static_cast<u8>(0xC0 | ((dist >> 12) & 0x10) | (((n - 5) >> 6) & 0x0C) | literals));
      out.push_back(static_cast<u8>(dist >> 8));
      out.push_back(static_cast<u8>(dist));
      out.push_back(static_cast<u8>(n - 5));
    }
    out.insert(out.end(), d.begin() + static_cast<std::ptrdiff_t>(literalStart), d.begin() + static_cast<std::ptrdiff_t>(at));
    for (size_t i = 0; i < length; ++i) remember(at++);
    literalStart = at;
  }
  flushLiterals(size);
  out.push_back(static_cast<u8>(0xFC | (size - literalStart)));
  out.insert(out.end(), d.begin() + static_cast<std::ptrdiff_t>(literalStart), d.end());
  return out;
}

}  // namespace ssx::games::common
