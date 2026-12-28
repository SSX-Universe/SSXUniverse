#include "ssx/core/packed_image.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>

namespace ssx {
namespace {

using Colour = std::array<float, 4>;

constexpr int kWeights[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
constexpr u32 kBc7 = 98;                // DXGI_FORMAT_BC7_UNORM
constexpr u32 kMostSide = 16384;
constexpr float kAlphaCounts = 8.0f;    // games test alpha against an exact value, so its rounding counts for more

struct End {
  int bits[4];  // 7 of each channel
  int last;     // the eighth, which all four share
  int Value(size_t c) const { return bits[c] * 2 + last; }
};

End Round(const Colour& c) {
  End best{};
  float least = 1e30f;
  for (int last = 0; last < 2; ++last) {
    End e{{}, last};
    float off = 0;
    for (size_t i = 0; i < 4; ++i) {
      e.bits[i] = std::clamp(static_cast<int>((c[i] - static_cast<float>(last)) * 0.5f + 0.5f), 0, 127);
      const float d = static_cast<float>(e.Value(i)) - c[i];
      off += d * d * (i == 3 ? kAlphaCounts : 1.0f);
    }
    if (off < least) least = off, best = e;
  }
  return best;
}

struct Block {
  End a, b;
  int index[16];
  float off = 0;
};

// The nearest of the 16 colours between two ends for each pixel.
void Choose(const Colour* pixels, Block& block) {
  Colour from, along;
  float length = 0;
  for (size_t c = 0; c < 4; ++c) {
    from[c] = static_cast<float>(block.a.Value(c));
    along[c] = static_cast<float>(block.b.Value(c)) - from[c];
    length += along[c] * along[c];
  }
  const float scale = length > 0 ? 15.0f / length : 0.0f;
  block.off = 0;
  for (int i = 0; i < 16; ++i) {
    float t = 0;
    for (size_t c = 0; c < 4; ++c) t += (pixels[i][c] - from[c]) * along[c];
    const int index = static_cast<int>(std::clamp(t * scale, 0.0f, 15.0f) + 0.5f);
    block.index[i] = index;
    const float w = static_cast<float>(kWeights[index]) / 64.0f;
    for (size_t c = 0; c < 4; ++c) {
      const float d = from[c] + along[c] * w - pixels[i][c];
      block.off += d * d;
    }
  }
}

void PackBlock(const Colour* pixels, u8* out) {
  // The line through the colours: their middle, and the way they spread most.
  Colour middle{}, low = pixels[0], high = pixels[0];
  for (int i = 0; i < 16; ++i) {
    for (size_t c = 0; c < 4; ++c) {
      middle[c] += pixels[i][c] / 16.0f;
      low[c] = std::min(low[c], pixels[i][c]);
      high[c] = std::max(high[c], pixels[i][c]);
    }
  }
  float spread[4][4] = {};
  for (int i = 0; i < 16; ++i) {
    for (size_t r = 0; r < 4; ++r) {
      for (size_t c = r; c < 4; ++c) spread[r][c] += (pixels[i][r] - middle[r]) * (pixels[i][c] - middle[c]);
    }
  }
  for (size_t r = 1; r < 4; ++r) {
    for (size_t c = 0; c < r; ++c) spread[r][c] = spread[c][r];
  }
  size_t widest = 0;
  for (size_t c = 1; c < 4; ++c) widest = spread[c][c] > spread[widest][widest] ? c : widest;
  Colour way = {spread[widest][0], spread[widest][1], spread[widest][2], spread[widest][3]};
  for (int turn = 0; turn < 4; ++turn) {
    Colour next{};
    float most = 0;
    for (size_t r = 0; r < 4; ++r) {
      for (size_t c = 0; c < 4; ++c) next[r] += spread[r][c] * way[c];
      most = std::max(most, std::abs(next[r]));
    }
    if (most <= 0) break;
    for (size_t c = 0; c < 4; ++c) way[c] = next[c] / most;
  }
  float length = 0;
  for (const float v : way) length += v * v;
  float first = 0, last = 0;
  if (length > 0) {
    for (int i = 0; i < 16; ++i) {
      float t = 0;
      for (size_t c = 0; c < 4; ++c) t += (pixels[i][c] - middle[c]) * way[c];
      first = std::min(first, t / length);
      last = std::max(last, t / length);
    }
  }
  Colour a, b;
  for (size_t c = 0; c < 4; ++c) {
    a[c] = std::clamp(middle[c] + way[c] * first, 0.0f, 255.0f);
    b[c] = std::clamp(middle[c] + way[c] * last, 0.0f, 255.0f);
  }
  Block best{Round(a), Round(b), {}, 0};
  Choose(pixels, best);
  // With what each pixel has chosen, the ends that suit them all best.
  if (best.off > 0) {
    float aa = 0, ab = 0, bb = 0;
    Colour pa{}, pb{};
    for (int i = 0; i < 16; ++i) {
      const float w = static_cast<float>(kWeights[best.index[i]]) / 64.0f, v = 1.0f - w;
      aa += v * v;
      ab += v * w;
      bb += w * w;
      for (size_t c = 0; c < 4; ++c) {
        pa[c] += v * pixels[i][c];
        pb[c] += w * pixels[i][c];
      }
    }
    if (const float det = aa * bb - ab * ab; det > 1e-4f) {
      for (size_t c = 0; c < 4; ++c) {
        a[c] = std::clamp((pa[c] * bb - pb[c] * ab) / det, 0.0f, 255.0f);
        b[c] = std::clamp((pb[c] * aa - pa[c] * ab) / det, 0.0f, 255.0f);
      }
      Block again{Round(a), Round(b), {}, 0};
      Choose(pixels, again);
      if (again.off < best.off) best = again;
    }
  }
  // The first pixel's index is kept in 3 bits: it has to be in the first half.
  if (best.index[0] >= 8) {
    std::swap(best.a, best.b);
    for (int& i : best.index) i = 15 - i;
  }
  u64 bits[2] = {};
  int at = 0;
  const auto put = [&](int value, int count) {
    const u64 v = static_cast<u64>(value);
    bits[at / 64] |= v << (at % 64);
    if (at % 64 + count > 64) bits[1] |= v >> (64 - at % 64);
    at += count;
  };
  put(64, 7);  // the sixth kind
  for (size_t c = 0; c < 4; ++c) put(best.a.bits[c], 7), put(best.b.bits[c], 7);
  put(best.a.last, 1);
  put(best.b.last, 1);
  for (int i = 0; i < 16; ++i) put(best.index[i], i == 0 ? 3 : 4);
  for (int i = 0; i < 16; ++i) out[i] = static_cast<u8>(bits[i / 8] >> (8 * (i % 8)));
}

void PackLevel(const Image& image, u32 alpha, std::vector<u8>& out) {
  size_t to = out.size();
  out.resize(to + static_cast<size_t>(PackedBytes(image.width, image.height)));
  Colour pixels[16];
  for (u32 y = 0; y < image.height; y += 4) {
    for (u32 x = 0; x < image.width; x += 4, to += 16) {
      for (u32 i = 0; i < 16; ++i) {
        const u8* const p = &image.rgba[(size_t{y + i / 4} * image.width + x + i % 4) * 4];
        pixels[i] = {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2]), static_cast<float>((p[3] * alpha + 127) / 255)};
      }
      PackBlock(pixels, &out[to]);
    }
  }
}

void Put32(std::vector<u8>& d, size_t at, u32 v) {
  for (size_t i = 0; i < 4; ++i) d[at + i] = static_cast<u8>(v >> (8 * i));
}
u32 Get32(std::span<const u8> d, size_t at) { return d[at] | (u32{d[at + 1]} << 8) | (u32{d[at + 2]} << 16) | (u32{d[at + 3]} << 24); }

u32 LevelsOf(u32 width, u32 height) { return static_cast<u32>(std::countr_zero(std::min(width, height))) - 1; }  // the last has a side of 4

}  // namespace

bool CanPack(u32 width, u32 height) {
  return std::has_single_bit(width) && std::has_single_bit(height) && std::min(width, height) >= 4 && std::max(width, height) <= kMostSide;
}

void HalveImage(Image& image) {
  const u32 width = std::max(image.width / 2, 1u), height = std::max(image.height / 2, 1u);
  std::vector<u8> out(size_t{width} * height * 4);
  for (u32 y = 0; y < height; ++y) {
    const u8* const a = &image.rgba[size_t{std::min(y * 2, image.height - 1)} * image.width * 4];
    const u8* const b = &image.rgba[size_t{std::min(y * 2 + 1, image.height - 1)} * image.width * 4];
    u8* to = &out[size_t{y} * width * 4];
    for (u32 x = 0; x < width; ++x) {
      const size_t l = size_t{std::min(x * 2, image.width - 1)} * 4, r = size_t{std::min(x * 2 + 1, image.width - 1)} * 4;
      for (size_t c = 0; c < 4; ++c) *to++ = static_cast<u8>((a[l + c] + a[r + c] + b[l + c] + b[r + c] + 2) / 4);
    }
  }
  image.width = width;
  image.height = height;
  image.rgba = std::move(out);
}

std::vector<u8> PackImage(const Image& image, u32 alpha) {
  std::vector<u8> out;
  if (!CanPack(image.width, image.height)) return out;
  const u32 levels = LevelsOf(image.width, image.height);
  out.reserve(static_cast<size_t>(kPackedHeader + PackedBytes(image.width, image.height) * 4 / 3 + 16));
  out.resize(kPackedHeader);
  std::memcpy(out.data(), "DDS ", 4);
  Put32(out, 4, 124);
  Put32(out, 8, 0xA1007);  // which of the following hold: caps, height, width, pixel format, levels, size
  Put32(out, 12, image.height);
  Put32(out, 16, image.width);
  Put32(out, 20, static_cast<u32>(PackedBytes(image.width, image.height)));
  Put32(out, 28, levels);
  Put32(out, 76, 32);
  Put32(out, 80, 4);  // a four-letter format:
  std::memcpy(out.data() + 84, "DX10", 4);
  Put32(out, 108, 0x401008);  // a texture with levels
  Put32(out, 128, kBc7);
  Put32(out, 132, 3);  // two dimensions
  Put32(out, 140, 1);
  PackLevel(image, alpha, out);
  Image smaller = image;
  for (u32 i = 1; i < levels; ++i) {
    HalveImage(smaller);
    PackLevel(smaller, alpha, out);
  }
  return out;
}

u64 PackedOffset(const PackedInfo& info, u32 level) {
  u64 at = kPackedHeader;
  for (u32 i = 0; i < level; ++i) at += PackedBytes(info.width >> i, info.height >> i);
  return at;
}

bool ReadPackedInfo(std::span<const u8> start, u64 size, PackedInfo& out) {
  if (start.size() < kPackedHeader || std::memcmp(start.data(), "DDS ", 4) != 0 || std::memcmp(start.data() + 84, "DX10", 4) != 0 || Get32(start, 128) != kBc7) return false;
  out = {Get32(start, 16), Get32(start, 12), Get32(start, 28)};
  return CanPack(out.width, out.height) && out.levels == LevelsOf(out.width, out.height) && size == PackedOffset(out, out.levels);
}

void UnpackImage(std::span<const u8> blocks, u32 width, u32 height, Image& out) {
  out.width = width;
  out.height = height;
  out.rgba.assign(size_t{width} * height * 4, 0);
  size_t at = 0;
  for (u32 y = 0; y + 4 <= height; y += 4) {
    for (u32 x = 0; x + 4 <= width; x += 4, at += 16) {
      if (at + 16 > blocks.size()) return;
      u64 bits[2] = {};
      for (size_t i = 0; i < 16; ++i) bits[i / 8] |= u64{blocks[at + i]} << (8 * (i % 8));
      int from = 0;
      const auto take = [&](int count) {
        u64 v = bits[from / 64] >> (from % 64);
        if (from % 64 + count > 64) v |= bits[1] << (64 - from % 64);
        from += count;
        return static_cast<int>(v & ((u64{1} << count) - 1));
      };
      if (take(7) != 64) continue;
      End a{}, b{};
      for (size_t c = 0; c < 4; ++c) a.bits[c] = take(7), b.bits[c] = take(7);
      a.last = take(1);
      b.last = take(1);
      for (u32 i = 0; i < 16; ++i) {
        const int w = kWeights[take(i == 0 ? 3 : 4)];
        u8* const p = &out.rgba[(size_t{y + i / 4} * width + x + i % 4) * 4];
        for (size_t c = 0; c < 4; ++c) p[c] = static_cast<u8>(((64 - w) * a.Value(c) + w * b.Value(c) + 32) >> 6);
      }
    }
  }
}

}  // namespace ssx
