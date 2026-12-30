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

// The other kinds of block, for what others have packed. Each parts its pixels in up to three sets, each with two colours of its
// own and an index into the steps between those for every pixel.
struct Kind {
  int sets, parts, turns, picks;       // how many sets, and the bits that say which way they lie, which channel alpha changes with, and which indices are whose
  int colour, alpha;                   // bits of the ends
  int last, shared;                    // whether each end has a last bit, or both of a set share one
  int index, second;                   // bits of an index, and of alpha's own if there are such
};
constexpr Kind kKinds[8] = {{3, 4, 0, 0, 4, 0, 1, 0, 3, 0}, {2, 6, 0, 0, 6, 0, 0, 1, 3, 0}, {3, 6, 0, 0, 5, 0, 0, 0, 2, 0}, {2, 6, 0, 0, 7, 0, 1, 0, 2, 0},
                            {1, 0, 2, 1, 5, 6, 0, 0, 2, 3}, {1, 0, 2, 0, 7, 8, 0, 0, 2, 2}, {1, 0, 0, 0, 7, 7, 1, 0, 4, 0}, {2, 6, 0, 0, 5, 5, 1, 0, 2, 0}};
constexpr int kWeights2[4] = {0, 21, 43, 64}, kWeights3[8] = {0, 9, 18, 27, 37, 46, 55, 64};
// How the pixels lie in two sets, a bit for each, and in three, two bits.
constexpr u16 kTwoSets[64] = {
    0xcccc, 0x8888, 0xeeee, 0xecc8, 0xc880, 0xfeec, 0xfec8, 0xec80, 0xc800, 0xffec, 0xfe80, 0xe800, 0xffe8, 0xff00, 0xfff0, 0xf000,
    0xf710, 0x008e, 0x7100, 0x08ce, 0x008c, 0x7310, 0x3100, 0x8cce, 0x088c, 0x3110, 0x6666, 0x366c, 0x17e8, 0x0ff0, 0x718e, 0x399c,
    0xaaaa, 0xf0f0, 0x5a5a, 0x33cc, 0x3c3c, 0x55aa, 0x9696, 0xa55a, 0x73ce, 0x13c8, 0x324c, 0x3bdc, 0x6996, 0xc33c, 0x9966, 0x0660,
    0x0272, 0x04e4, 0x4e40, 0x2720, 0xc936, 0x936c, 0x39c6, 0x639c, 0x9336, 0x9cc6, 0x817e, 0xe718, 0xccf0, 0x0fcc, 0x7744, 0xee22};
constexpr u32 kThreeSets[64] = {
    0xaa685050, 0x6a5a5040, 0x5a5a4200, 0x5450a0a8, 0xa5a50000, 0xa0a05050, 0x5555a0a0, 0x5a5a5050,
    0xaa550000, 0xaa555500, 0xaaaa5500, 0x90909090, 0x94949494, 0xa4a4a4a4, 0xa9a59450, 0x2a0a4250,
    0xa5945040, 0x0a425054, 0xa5a5a500, 0x55a0a0a0, 0xa8a85454, 0x6a6a4040, 0xa4a45000, 0x1a1a0500,
    0x0050a4a4, 0xaaa59090, 0x14696914, 0x69691400, 0xa08585a0, 0xaa821414, 0x50a4a450, 0x6a5a0200,
    0xa9a58000, 0x5090a0a8, 0xa8a09050, 0x24242424, 0x00aa5500, 0x24924924, 0x24499224, 0x50a50a50,
    0x500aa550, 0xaaaa4444, 0x66660000, 0xa5a0a5a0, 0x50a050a0, 0x69286928, 0x44aaaa44, 0x66666600,
    0xaa444444, 0x54a854a8, 0x95809580, 0x96969600, 0xa85454a8, 0x80959580, 0xaa141414, 0x96960000,
    0xaaaa1414, 0xa05050a0, 0xa0a5a5a0, 0x96000000, 0x40804080, 0xa9a8a9a8, 0xaaaaaa44, 0x2a4a5254};
// The pixels, besides the first, whose index is a bit shorter: the second set's of two, and the second's and third's of three.
constexpr u8 kSecondOfTwo[64] = {15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 2, 8, 2, 2, 8, 8, 15, 2, 8, 2, 2, 8, 8, 2, 2,
                                 15, 15, 6, 8, 2, 8, 15, 15, 2, 8, 2, 2, 2, 15, 15, 6, 6, 2, 6, 8, 15, 15, 2, 2, 15, 15, 15, 15, 15, 2, 2, 15};
constexpr u8 kSecondOfThree[64] = {
    3, 3, 15, 15, 8, 3, 15, 15, 8, 8, 6, 6, 6, 5, 3, 3, 3, 3, 8, 15, 3, 3, 6, 10, 5, 8, 8, 6, 8, 5, 15, 15,
    8, 15, 3, 5, 6, 10, 8, 15, 15, 3, 15, 5, 15, 15, 15, 15, 3, 15, 5, 5, 5, 8, 5, 10, 5, 10, 8, 13, 15, 12, 3, 3};
constexpr u8 kThirdOfThree[64] = {
    15, 8, 8, 3, 15, 15, 3, 8, 15, 15, 15, 15, 15, 15, 15, 8, 15, 8, 15, 3, 15, 8, 15, 8, 3, 15, 6, 10, 15, 15, 10, 8,
    15, 3, 15, 10, 10, 8, 9, 10, 6, 15, 8, 15, 3, 6, 6, 8, 15, 3, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 3, 15, 15, 8};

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

void UnpackBlock(const u8* block, u8 (&out)[16][4]) {
  std::memset(out, 0, sizeof(out));
  u64 bits[2] = {};
  for (size_t i = 0; i < 16; ++i) bits[i / 8] |= u64{block[i]} << (8 * (i % 8));
  int from = 0;
  const auto take = [&](int count) {
    if (count == 0) return 0;
    u64 v = bits[from / 64] >> (from % 64);
    if (from % 64 + count > 64) v |= bits[1] << (64 - from % 64);
    from += count;
    return static_cast<int>(v & ((u64{1} << count) - 1));
  };
  const int which = std::countr_zero(block[0]);
  if (which > 7) return;  // of no kind: black and clear
  const Kind& k = kKinds[which];
  from = which + 1;
  const int part = take(k.parts), turn = take(k.turns), pick = take(k.picks);
  int ends[6][4];
  for (int c = 0; c < 4; ++c) {
    for (int e = 0; e < k.sets * 2; ++e) ends[e][c] = c < 3 ? take(k.colour) : k.alpha > 0 ? take(k.alpha) : 255;
  }
  int last[6] = {};
  if (k.last) for (int e = 0; e < k.sets * 2; ++e) last[e] = take(1);
  if (k.shared) for (int e = 0; e < k.sets * 2; e += 2) last[e] = last[e + 1] = take(1);
  for (int e = 0; e < k.sets * 2; ++e) {
    for (int c = 0; c < (k.alpha > 0 ? 4 : 3); ++c) {
      int size = c < 3 ? k.colour : k.alpha;
      if (k.last || k.shared) ends[e][c] = ends[e][c] * 2 + last[e], ++size;
      ends[e][c] <<= 8 - size;
      ends[e][c] |= ends[e][c] >> size;
    }
  }
  int sets[16] = {}, first[3] = {0, -1, -1};
  if (k.sets == 2) first[1] = kSecondOfTwo[part];
  if (k.sets == 3) first[1] = kSecondOfThree[part], first[2] = kThirdOfThree[part];
  int index[2][16] = {};
  for (int i = 0; i < 16; ++i) {
    sets[i] = k.sets == 2 ? kTwoSets[part] >> i & 1 : k.sets == 3 ? static_cast<int>(kThreeSets[part] >> (2 * i) & 3) : 0;
    index[0][i] = take(k.index - (i == first[0] || i == first[1] || i == first[2] ? 1 : 0));
  }
  if (k.second > 0) for (int i = 0; i < 16; ++i) index[1][i] = take(k.second - (i == 0 ? 1 : 0));
  const auto weight = [](int size, int i) { return size == 2 ? kWeights2[i] : size == 3 ? kWeights3[i] : kWeights[i]; };
  for (int i = 0; i < 16; ++i) {
    int colour = weight(k.index, index[0][i]), alpha = k.second > 0 ? weight(k.second, index[1][i]) : colour;
    if (pick) std::swap(colour, alpha);
    const int* const a = ends[sets[i] * 2];
    const int* const b = ends[sets[i] * 2 + 1];
    for (int c = 0; c < 4; ++c) {
      const int w = c < 3 ? colour : alpha;
      out[i][c] = static_cast<u8>(((64 - w) * a[c] + w * b[c] + 32) >> 6);
    }
    if (turn > 0) std::swap(out[i][3], out[i][turn - 1]);
  }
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

// Doubles the alpha of blocks, or makes them solid.
void ChangePackedAlpha(std::span<u8> blocks, bool solid) {
  // Only the ends of the lines are changed. Where those have few bits the result is off by as much as they are.
  for (size_t at = 0; at + 16 <= blocks.size(); at += 16) {
    u8* const block = &blocks[at];
    const int which = std::countr_zero(block[0]);
    if (which < 4 || which > 7) continue;  // of colours alone: solid
    const auto take = [&](int from, int count) {
      int v = 0;
      for (int i = 0; i < count; ++i) v |= (block[(from + i) / 8] >> ((from + i) % 8) & 1) << i;
      return v;
    };
    const auto put = [&](int from, int count, int v) {
      for (int i = 0; i < count; ++i) {
        u8& b = block[(from + i) / 8];
        b = static_cast<u8>((b & ~(1 << ((from + i) % 8))) | (v >> i & 1) << ((from + i) % 8));
      }
    };
    const auto widen = [&](int from, int count, int last) {  // `last`: where its last bit is, if it is apart
      const int bits = count + (last >= 0 ? 1 : 0), most = (1 << bits) - 1;
      const int own = last >= 0 ? take(last, 1) : 0;
      int v = last >= 0 ? take(from, count) * 2 + own : take(from, count);
      v = solid ? 255 : std::min(v * 2 * 255 / most, 255);
      const int wide = v >= 254 ? most : (v * most + 127) / 255;
      put(from, count, last >= 0 ? std::clamp((wide - own + 1) / 2, 0, (1 << count) - 1) : wide);
    };
    if (which == 6) {
      widen(49, 7, 63), widen(56, 7, 64);
    } else if (which == 7) {
      for (int e = 0; e < 4; ++e) widen(74 + 5 * e, 5, 94 + e);
    } else {  // alpha may have changed places with a colour
      const int turn = take(which + 1, 2), colour = which == 4 ? 5 : 7, alpha = which == 4 ? 6 : 8, first = 8;
      const int from = turn == 0 ? first + 6 * colour : first + (turn - 1) * 2 * colour, bits = turn == 0 ? alpha : colour;
      widen(from, bits, -1), widen(from + bits, bits, -1);
    }
  }
}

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
  if (!CanPack(out.width, out.height)) return false;
  out.levels = std::clamp(out.levels, 1u, LevelsOf(out.width, out.height));  // others' go down to a single pixel
  return size >= PackedOffset(out, out.levels);
}

void WidenPackedAlpha(std::span<u8> blocks) { ChangePackedAlpha(blocks, false); }
void SolidPackedAlpha(std::span<u8> blocks) { ChangePackedAlpha(blocks, true); }

Image DetailPixels(const DetailedPicture& picture) {
  Image out;
  if (picture.info.levels > 0) {
    UnpackImage(std::span(picture.bytes).first(static_cast<size_t>(std::min<u64>(picture.bytes.size(), PackedBytes(picture.info.width, picture.info.height)))), picture.info.width, picture.info.height, out);
  } else {
    out = {picture.info.width, picture.info.height, picture.bytes};
  }
  return out;
}

void UnpackImage(std::span<const u8> blocks, u32 width, u32 height, Image& out) {
  out.width = width;
  out.height = height;
  out.rgba.assign(size_t{width} * height * 4, 0);
  size_t at = 0;
  for (u32 y = 0; y + 4 <= height; y += 4) {
    for (u32 x = 0; x + 4 <= width; x += 4, at += 16) {
      if (at + 16 > blocks.size()) return;
      u8 pixels[16][4];
      UnpackBlock(&blocks[at], pixels);
      for (u32 i = 0; i < 4; ++i) std::memcpy(&out.rgba[(size_t{y + i} * width + x) * 4], pixels[i * 4], 16);
    }
  }
}

}  // namespace ssx
