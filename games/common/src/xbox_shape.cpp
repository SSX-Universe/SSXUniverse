// Ported from SSX-Library by GlitcherOG (GPL-3.0); see xbox_shape.h for the source files.
#include "ssx/games/common/xbox_shape.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace ssx::games::common {
namespace {

constexpr u8 kDxt1 = 96, kDxt3 = 97, kBgra4444 = 109, kBgr565 = 120, kIndexed = 123, kBgra = 125, kPalette = 42;
constexpr u32 kLongest = 4096;

u32 ReadU32(std::span<const u8> d, size_t at) { return u32(d[at]) | u32(d[at + 1]) << 8 | u32(d[at + 2]) << 16 | u32(d[at + 3]) << 24; }
u32 ReadU16(std::span<const u8> d, size_t at) { return d[at] | u32(d[at + 1]) << 8; }

struct Colour {
  int r, g, b;
};
Colour From565(u32 c) { return {static_cast<int>(((c >> 11) * 255 + 15) / 31), static_cast<int>(((c >> 5 & 63) * 255 + 31) / 63), static_cast<int>(((c & 31) * 255 + 15) / 31)}; }

void Put(u8* to, Colour c, int a) { to[0] = static_cast<u8>(c.r), to[1] = static_cast<u8>(c.g), to[2] = static_cast<u8>(c.b), to[3] = static_cast<u8>(a); }

// Blocks of 4x4 pixels: two colours with those between them, and in DXT3 four bits of alpha for each pixel before that.
void Blocks(std::span<const u8> d, bool withAlpha, Image& out) {
  const size_t bytes = withAlpha ? 16 : 8;
  for (u32 y = 0; y < out.height; y += 4) {
    for (u32 x = 0; x < out.width; x += 4, d = d.subspan(bytes)) {
      const std::span<const u8> c = d.subspan(bytes - 8);
      const u32 c0 = ReadU16(c, 0), c1 = ReadU16(c, 2), which = ReadU32(c, 4);
      const Colour a = From565(c0), b = From565(c1);
      const auto mix = [&](int m, int n) { return Colour{(a.r * m + b.r * n) / (m + n), (a.g * m + b.g * n) / (m + n), (a.b * m + b.b * n) / (m + n)}; };
      const bool four = withAlpha || c0 > c1;
      const std::array<Colour, 4> colours{a, b, four ? mix(2, 1) : mix(1, 1), four ? mix(1, 2) : Colour{0, 0, 0}};
      for (u32 i = 0; i < 16; ++i) {
        const u32 pick = which >> (2 * i) & 3;
        Put(&out.rgba[(size_t{y + i / 4} * out.width + x + i % 4) * 4], colours[pick], withAlpha ? (d[i / 2] >> (i % 2 * 4) & 15) * 17 : !four && pick == 3 ? 0 : 255);
      }
    }
  }
}

// Where the pixel is among the others in the Xbox's own order: the bits of both places take turns, as long as both have some.
size_t Place(u32 x, u32 y, u32 width, u32 height) {
  size_t at = 0;
  u32 to = 0;
  for (u32 bit = 1; bit < std::max(width, height); bit <<= 1) {
    if (bit < width) at |= size_t{(x & bit) != 0} << to++;
    if (bit < height) at |= size_t{(y & bit) != 0} << to++;
  }
  return at;
}

bool Decode(u8 type, u32 width, u32 height, std::span<const u8> d, std::span<const u8> palette, Image& out) {
  const auto power = [](u32 v) { return v != 0 && v <= kLongest && (v & (v - 1)) == 0; };
  if (!power(width) || !power(height)) return false;
  const bool blocks = type == kDxt1 || type == kDxt3;
  const size_t pixels = size_t{width} * height, bytes = type == kDxt1 ? pixels / 2 : type == kDxt3 || type == kIndexed ? pixels : type == kBgra ? pixels * 4 : pixels * 2;
  if (d.size() < bytes || (blocks && (width < 4 || height < 4)) || (type == kIndexed && palette.size() < 1024)) return false;
  out = {width, height, std::vector<u8>(pixels * 4)};
  if (blocks) return Blocks(d, type == kDxt3, out), true;
  for (u32 y = 0; y < height; ++y) {
    for (u32 x = 0; x < width; ++x) {
      u8* const to = &out.rgba[(size_t{y} * width + x) * 4];
      const auto bgra = [&](std::span<const u8> c) { Put(to, {c[2], c[1], c[0]}, c[3]); };
      if (type == kBgra) {  // the one in plain rows
        bgra(d.subspan((size_t{y} * width + x) * 4, 4));
        continue;
      }
      const size_t at = Place(x, y, width, height);
      if (type == kIndexed) bgra(palette.subspan(size_t{d[at]} * 4, 4));
      else if (const u32 v = ReadU16(d, at * 2); type == kBgr565) Put(to, From565(v), 255);
      else Put(to, {static_cast<int>(v >> 8 & 15) * 17, static_cast<int>(v >> 4 & 15) * 17, static_cast<int>(v & 15) * 17}, static_cast<int>(v >> 12) * 17);
    }
  }
  return true;
}

}  // namespace

bool ReadXboxShapeFile(std::span<const u8> d, std::vector<XboxShape>& out) {
  constexpr size_t kHead = 16;  // of the file and of each record
  out.clear();
  if (d.size() < kHead || std::memcmp(d.data(), "SHPX", 4) != 0) return false;
  const u32 count = ReadU32(d, 8);
  if (count > 4096 || kHead + size_t{count} * 8 > d.size()) return false;
  std::vector<size_t> starts{d.size()};
  for (u32 i = 0; i < count; ++i) starts.push_back(ReadU32(d, kHead + size_t{i} * 8 + 4));
  std::sort(starts.begin(), starts.end());
  for (u32 i = 0; i < count; ++i) {
    const size_t entry = kHead + size_t{i} * 8;
    XboxShape& shape = out.emplace_back();
    for (size_t c = 0; c < 4 && d[entry + c] > ' ' && d[entry + c] < 0x7F; ++c) shape.name += static_cast<char>(d[entry + c]);
    const size_t begin = ReadU32(d, entry + 4);
    if (begin >= d.size()) continue;
    const size_t end = std::min(*std::upper_bound(starts.begin(), starts.end(), begin), d.size());
    // The picture comes first, and its colours, if it has such, in a record after it.
    std::span<const u8> palette;
    for (size_t at = begin; at + kHead <= end;) {
      const size_t size = d[at + 1] | size_t{d[at + 2]} << 8 | size_t{d[at + 3]} << 16;
      if (size != 0 && (size < kHead || size > end - at)) break;
      if (d[at] == kPalette) palette = d.subspan(at + kHead, (size ? at + size : end) - at - kHead);
      if (size == 0) break;
      at += size;
    }
    if (begin + kHead > end) continue;
    const u8 type = d[begin];
    if (type != kDxt1 && type != kDxt3 && type != kBgra4444 && type != kBgr565 && type != kIndexed && type != kBgra) continue;
    if (!Decode(type, ReadU16(d, begin + 4), ReadU16(d, begin + 6), d.subspan(begin + kHead, end - begin - kHead), palette, shape.image)) shape.image = {};
    shape.blocks = type == kDxt1 || type == kDxt3;
  }
  return true;
}

}  // namespace ssx::games::common
