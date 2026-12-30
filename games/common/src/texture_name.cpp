#include "ssx/games/common/texture_name.h"

#include <array>
#include <bit>
#include <charconv>
#include <cstring>

namespace ssx::games::common {
namespace {

constexpr u64 kP32_1 = 0x9E3779B1, kP32_2 = 0x85EBCA77, kP32_3 = 0xC2B2AE3D;
constexpr u64 kP64_1 = 0x9E3779B185EBCA87, kP64_2 = 0xC2B2AE3D27D4EB4F, kP64_3 = 0x165667B19E3779F9, kP64_4 = 0x85EBCA77C2B2AE63, kP64_5 = 0x27D4EB2F165667C5;
constexpr size_t kStripe = 64, kSecretSize = 192;
constexpr u8 kSecret[kSecretSize] = {
    0xb8, 0xfe, 0x6c, 0x39, 0x23, 0xa4, 0x4b, 0xbe, 0x7c, 0x01, 0x81, 0x2c, 0xf7, 0x21, 0xad, 0x1c, 0xde, 0xd4, 0x6d, 0xe9, 0x83, 0x90, 0x97, 0xdb,
    0x72, 0x40, 0xa4, 0xa4, 0xb7, 0xb3, 0x67, 0x1f, 0xcb, 0x79, 0xe6, 0x4e, 0xcc, 0xc0, 0xe5, 0x78, 0x82, 0x5a, 0xd0, 0x7d, 0xcc, 0xff, 0x72, 0x21,
    0xb8, 0x08, 0x46, 0x74, 0xf7, 0x43, 0x24, 0x8e, 0xe0, 0x35, 0x90, 0xe6, 0x81, 0x3a, 0x26, 0x4c, 0x3c, 0x28, 0x52, 0xbb, 0x91, 0xc3, 0x00, 0xcb,
    0x88, 0xd0, 0x65, 0x8b, 0x1b, 0x53, 0x2e, 0xa3, 0x71, 0x64, 0x48, 0x97, 0xa2, 0x0d, 0xf9, 0x4e, 0x38, 0x19, 0xef, 0x46, 0xa9, 0xde, 0xac, 0xd8,
    0xa8, 0xfa, 0x76, 0x3f, 0xe3, 0x9c, 0x34, 0x3f, 0xf9, 0xdc, 0xbb, 0xc7, 0xc7, 0x0b, 0x4f, 0x1d, 0x8a, 0x51, 0xe0, 0x4b, 0xcd, 0xb4, 0x59, 0x31,
    0xc8, 0x9f, 0x7e, 0xc9, 0xd9, 0x78, 0x73, 0x64, 0xea, 0xc5, 0xac, 0x83, 0x34, 0xd3, 0xeb, 0xc3, 0xc5, 0x81, 0xa0, 0xff, 0xfa, 0x13, 0x63, 0xeb,
    0x17, 0x0d, 0xdd, 0x51, 0xb7, 0xf0, 0xda, 0x49, 0xd3, 0x16, 0x55, 0x26, 0x29, 0xd4, 0x68, 0x9e, 0x2b, 0x16, 0xbe, 0x58, 0x7d, 0x47, 0xa1, 0xfc,
    0x8f, 0xf8, 0xb8, 0xd1, 0x7a, 0xd0, 0x31, 0xce, 0x45, 0xcb, 0x3a, 0x8f, 0x95, 0x16, 0x04, 0x28, 0xaf, 0xd7, 0xfb, 0xca, 0xbb, 0x4b, 0x40, 0x7e};

u64 Read64(const u8* p) {
  u64 v = 0;
  for (int i = 0; i < 8; ++i) v |= u64{p[i]} << (8 * i);
  return v;
}

u64 MulFold(u64 a, u64 b) {  // both halves of the product together
  const u64 al = a & 0xFFFFFFFF, ah = a >> 32, bl = b & 0xFFFFFFFF, bh = b >> 32;
  const u64 ll = al * bl, hl = ah * bl, lh = al * bh, hh = ah * bh;
  const u64 cross = (ll >> 32) + (hl & 0xFFFFFFFF) + lh;
  return ((hl >> 32) + (cross >> 32) + hh) ^ ((cross << 32) | (ll & 0xFFFFFFFF));
}
u64 Avalanche(u64 h) {
  h ^= h >> 37;
  h *= 0x165667919E3779F9;
  return h ^ (h >> 32);
}
u64 Mix16(const u8* p, const u8* secret) { return MulFold(Read64(p) ^ Read64(secret), Read64(p + 8) ^ Read64(secret + 8)); }

void Accumulate(u64* acc, const u8* p, const u8* secret) {
  for (int i = 0; i < 8; ++i) {
    const u64 value = Read64(p + 8 * i), key = value ^ Read64(secret + 8 * i);
    acc[i ^ 1] += value;
    acc[i] += (key & 0xFFFFFFFF) * (key >> 32);
  }
}

}  // namespace

u64 Xxh3(std::span<const u8> d) {
  const u8* const p = d.data();
  const size_t size = d.size();
  if (size <= 16) return 0;  // no texture is that small
  if (size <= 128) {
    u64 h = size * kP64_1;
    for (size_t i = (size - 1) / 32 + 1; i-- > 0;) h += Mix16(p + 16 * i, kSecret + 32 * i) + Mix16(p + size - 16 * (i + 1), kSecret + 32 * i + 16);
    return Avalanche(h);
  }
  if (size <= 240) {
    u64 h = size * kP64_1;
    for (size_t i = 0; i < 8; ++i) h += Mix16(p + 16 * i, kSecret + 16 * i);
    h = Avalanche(h);
    for (size_t i = 8; i < size / 16; ++i) h += Mix16(p + 16 * i, kSecret + 16 * (i - 8) + 3);
    return Avalanche(h + Mix16(p + size - 16, kSecret + 136 - 17));
  }
  u64 acc[8] = {kP32_3, kP64_1, kP64_2, kP64_3, kP64_4, kP32_2, kP64_5, kP32_1};
  constexpr size_t kStripes = (kSecretSize - kStripe) / 8, kBlock = kStripes * kStripe;
  const size_t blocks = (size - 1) / kBlock;
  for (size_t b = 0; b < blocks; ++b) {
    for (size_t s = 0; s < kStripes; ++s) Accumulate(acc, p + b * kBlock + s * kStripe, kSecret + 8 * s);
    for (int i = 0; i < 8; ++i) acc[i] = (acc[i] ^ (acc[i] >> 47) ^ Read64(kSecret + kSecretSize - kStripe + 8 * i)) * kP32_1;
  }
  for (size_t s = 0; s < (size - 1 - blocks * kBlock) / kStripe; ++s) Accumulate(acc, p + blocks * kBlock + s * kStripe, kSecret + 8 * s);
  Accumulate(acc, p + size - kStripe, kSecret + kSecretSize - kStripe - 7);
  u64 h = size * kP64_1;
  for (int i = 0; i < 4; ++i) h += MulFold(acc[2 * i] ^ Read64(kSecret + 11 + 16 * i), acc[2 * i + 1] ^ Read64(kSecret + 11 + 16 * i + 8));
  return Avalanche(h);
}

namespace {

// Where a 32-bit pixel is in its block of 8x8, in pixels.
u32 InBlock(u32 x, u32 y) { return (y >> 1) * 16 + (y & 1) * 2 + (x >> 1) * 4 + (x & 1); }
u32 InBlock16(u32 x, u32 y) { return InBlock(x & 7, y) * 2 + (x >> 3); }  // 16-bit ones, 16x8

// The block of a texture of indices from (left, top): 16x16 pixels of 8 bits, or 32x16 of 4.
void PutBlock(const u8* indices, u32 width, bool four, u32 left, u32 top, u8* out) {
  std::memset(out, 0, 256);
  for (u32 y = 0; y < 16; ++y) {
    const u32 turned = ((y + 2) >> 2 & 1) * 4, row = ((y & ~3u) >> 1) + (y & 1);
    const u8* const from = indices + size_t{top + y} * width + left;
    for (u32 x = 0; x < (four ? 32u : 16u); ++x) {
      const u32 at = InBlock((x + turned) & 7, row) * 4;
      if (four) out[at + (x >> 3)] |= static_cast<u8>((from[x] & 15) << ((y >> 1 & 1) * 4));
      else out[at + (y >> 1 & 1) + (x >> 2 & 2)] = from[x];
    }
  }
}

}  // namespace

std::vector<TextureName> TextureNames(const RawShape& shape) {
  std::vector<TextureName> names;
  const u32 w = shape.width, h = shape.height;
  if (!std::has_single_bit(w) || !std::has_single_bit(h) || w > 1024 || h > 1024) return names;
  if (shape.format == 5) {
    if (shape.pixels.size() < size_t{w} * h * 4) return names;
    std::vector<u8> bytes;
    if (w < 8 || h < 8) {
      bytes.assign(shape.pixels.begin(), shape.pixels.begin() + static_cast<std::ptrdiff_t>(size_t{w} * h * 4));
    } else {
      bytes.resize(size_t{w} * h * 4);
      for (u32 y = 0; y < h; ++y) {
        for (u32 x = 0; x < w; ++x) std::memcpy(&bytes[(size_t{y / 8} * (w / 8) + x / 8) * 256 + InBlock(x & 7, y & 7) * 4], &shape.pixels[(size_t{y} * w + x) * 4], 4);
      }
    }
    names.push_back({Xxh3(bytes), 0});
    return names;
  }
  std::vector<u8> indices, palette;
  if (!RawIndices(shape, indices, palette)) return names;
  const bool four = shape.format == 1;
  palette.resize(four ? 64 : 1024);
  const u64 colours = Xxh3(palette);
  names.push_back({Xxh3(indices), colours});  // by row: as small ones are, and those that share their memory with another picture
  const u32 across = four ? 32 : 16;
  if (w >= across && h >= 16) {
    std::vector<u8> bytes(size_t{w} * h / (four ? 2 : 1));
    u8* out = bytes.data();
    for (u32 y = 0; y < h; y += 16) {
      for (u32 x = 0; x < w; x += across, out += 256) PutBlock(indices.data(), w, four, x, y, out);
    }
    names.push_back({Xxh3(bytes), colours});
  }
  return names;
}

std::optional<ReplacementName> ReadReplacementName(std::string_view file) {
  const size_t dot = file.rfind('.');
  if (dot == std::string_view::npos) return {};
  std::string_view rest = file.substr(0, dot);
  u64 parts[3] = {};
  size_t count = 0;
  for (;; ++count) {
    if (count == 3) return {};
    const size_t end = std::min(rest.find('-'), rest.size());
    const auto [stop, wrong] = std::from_chars(rest.data(), rest.data() + end, parts[count], 16);
    if (end == 0 || wrong != std::errc() || stop != rest.data() + end) return {};
    if (end == rest.size()) break;
    rest.remove_prefix(end + 1);
  }
  if (count == 0 || rest.size() != 8) return {};
  const u32 bits = static_cast<u32>(parts[count]);
  return ReplacementName{{parts[0], count == 2 ? parts[1] : 0}, 1u << (bits >> 6 & 15), 1u << (bits >> 10 & 15)};
}

}  // namespace ssx::games::common
