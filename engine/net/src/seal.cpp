#include "seal.h"

#include <algorithm>
#include <bit>

namespace ssx::net {
namespace {

u32 Get32(const u8* p) { return u32{p[0]} | (u32{p[1]} << 8) | (u32{p[2]} << 16) | (u32{p[3]} << 24); }
void Put32(u8* p, u32 v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<u8>(v >> (8 * i));
}
void Put64(u8* p, u64 v) {
  for (int i = 0; i < 8; ++i) p[i] = static_cast<u8>(v >> (8 * i));
}

using State = std::array<u32, 16>;

void Quarter(State& s, int a, int b, int c, int d) {
  s[a] += s[b], s[d] = std::rotl(s[d] ^ s[a], 16);
  s[c] += s[d], s[b] = std::rotl(s[b] ^ s[c], 12);
  s[a] += s[b], s[d] = std::rotl(s[d] ^ s[a], 8);
  s[c] += s[d], s[b] = std::rotl(s[b] ^ s[c], 7);
}
void Rounds(State& s) {
  for (int i = 0; i < 10; ++i) {
    Quarter(s, 0, 4, 8, 12), Quarter(s, 1, 5, 9, 13), Quarter(s, 2, 6, 10, 14), Quarter(s, 3, 7, 11, 15);
    Quarter(s, 0, 5, 10, 15), Quarter(s, 1, 6, 11, 12), Quarter(s, 2, 7, 8, 13), Quarter(s, 3, 4, 9, 14);
  }
}
State Start(const SealKey& key) {
  State s{0x61707865, 0x3320646E, 0x79622D32, 0x6B206574};
  for (size_t i = 0; i < 8; ++i) s[4 + i] = Get32(&key[i * 4]);
  return s;
}

// The stream for one nonce: ChaCha20 with a key made from the first 16 bytes of it.
struct Stream {
  State state;

  Stream(const SealKey& key, const SealNonce& nonce) {
    State s = Start(key);
    for (size_t i = 0; i < 4; ++i) s[12 + i] = Get32(&nonce[i * 4]);
    Rounds(s);
    SealKey own;
    for (size_t i = 0; i < 4; ++i) Put32(&own[i * 4], s[i]), Put32(&own[16 + i * 4], s[12 + i]);
    state = Start(own);
    state[14] = Get32(&nonce[16]), state[15] = Get32(&nonce[20]);
  }
  std::array<u8, 64> Block(u32 number) const {
    State s = state;
    s[12] = number;
    const State before = s;
    Rounds(s);
    std::array<u8, 64> out;
    for (size_t i = 0; i < 16; ++i) Put32(&out[i * 4], s[i] + before[i]);
    return out;
  }
  void Mix(std::span<u8> bytes) const {
    for (size_t at = 0; at < bytes.size(); at += 64) {
      const std::array<u8, 64> block = Block(static_cast<u32>(at / 64) + 1);  // the first is the seal's key
      for (size_t i = at; i < std::min(at + 64, bytes.size()); ++i) bytes[i] ^= block[i - at];
    }
  }
};

// Poly1305, in pieces of 26 bits.
struct Poly {
  std::array<u64, 5> r, h{};
  std::array<u32, 4> pad;

  explicit Poly(const u8* key) {
    r = {Get32(key) & 0x3FFFFFFu, (Get32(key + 3) >> 2) & 0x3FFFF03u, (Get32(key + 6) >> 4) & 0x3FFC0FFu, (Get32(key + 9) >> 6) & 0x3F03FFFu, (Get32(key + 12) >> 8) & 0x00FFFFFu};
    for (size_t i = 0; i < 4; ++i) pad[i] = Get32(key + 16 + i * 4);
  }
  void Block(const u8* m) {  // whole ones only: what is short is filled up with zeros in this construction
    h[0] += Get32(m) & 0x3FFFFFF;
    h[1] += (Get32(m + 3) >> 2) & 0x3FFFFFF;
    h[2] += (Get32(m + 6) >> 4) & 0x3FFFFFF;
    h[3] += (Get32(m + 9) >> 6) & 0x3FFFFFF;
    h[4] += (Get32(m + 12) >> 8) | (1u << 24);
    std::array<u64, 5> d{};
    for (size_t i = 0; i < 5; ++i) {
      for (size_t k = 0; k < 5; ++k) d[i] += h[k] * (k <= i ? r[i - k] : 5 * r[5 + i - k]);
    }
    u64 carry = 0;
    for (size_t i = 0; i < 5; ++i) d[i] += carry, carry = d[i] >> 26, h[i] = d[i] & 0x3FFFFFF;
    h[0] += carry * 5;
    h[1] += h[0] >> 26, h[0] &= 0x3FFFFFF;
  }
  void Add(std::span<const u8> bytes) {
    for (size_t at = 0; at < bytes.size(); at += 16) {
      std::array<u8, 16> block{};
      std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(at), std::min<size_t>(16, bytes.size() - at), block.begin());
      Block(block.data());
    }
  }
  std::array<u8, kSealSize> Finish() {
    u64 carry = 0;
    for (int round = 0; round < 2; ++round) {
      for (size_t i = 0; i < 5; ++i) h[i] += carry, carry = h[i] >> 26, h[i] &= 0x3FFFFFF;
      carry *= 5;
    }
    h[0] += carry;
    // Less the prime, if it is at least that; without a branch on what is secret.
    std::array<u64, 5> g;
    u64 c = 5;
    for (size_t i = 0; i < 5; ++i) g[i] = h[i] + c, c = g[i] >> 26, g[i] &= 0x3FFFFFF;
    const u64 mask = 0 - c;  // all ones when it was
    for (size_t i = 0; i < 5; ++i) h[i] = (h[i] & ~mask) | (g[i] & mask);
    const u32 words[4] = {static_cast<u32>(h[0] | (h[1] << 26)), static_cast<u32>((h[1] >> 6) | (h[2] << 20)), static_cast<u32>((h[2] >> 12) | (h[3] << 14)), static_cast<u32>((h[3] >> 18) | (h[4] << 8))};
    std::array<u8, kSealSize> out;
    u64 sum = 0;
    for (size_t i = 0; i < 4; ++i) sum += u64{words[i]} + pad[i], Put32(&out[i * 4], static_cast<u32>(sum)), sum >>= 32;
    return out;
  }
};

std::array<u8, kSealSize> SealOf(const Stream& stream, std::span<const u8> open, std::span<const u8> sealed) {
  const std::array<u8, 64> first = stream.Block(0);
  Poly poly(first.data());
  poly.Add(open);
  poly.Add(sealed);
  std::array<u8, 16> sizes;
  Put64(&sizes[0], open.size()), Put64(&sizes[8], sealed.size());
  poly.Add(sizes);
  return poly.Finish();
}

}  // namespace

void Seal(const SealKey& key, const SealNonce& nonce, std::span<const u8> plain, std::vector<u8>& out) {
  const Stream stream(key, nonce);
  const size_t open = out.size();
  out.insert(out.end(), plain.begin(), plain.end());
  const std::span<u8> all(out);
  stream.Mix(all.subspan(open));
  const auto seal = SealOf(stream, all.first(open), all.subspan(open));
  out.insert(out.end(), seal.begin(), seal.end());
}

bool Unseal(const SealKey& key, const SealNonce& nonce, std::span<const u8> packet, size_t open, std::vector<u8>& plain) {
  plain.clear();
  if (packet.size() < open + kSealSize) return false;
  const Stream stream(key, nonce);
  const std::span<const u8> sealed = packet.subspan(open, packet.size() - open - kSealSize), seal = packet.last(kSealSize);
  const auto right = SealOf(stream, packet.first(open), sealed);
  u8 differs = 0;  // all of it is looked at, so that the time taken tells nothing
  for (size_t i = 0; i < kSealSize; ++i) differs |= static_cast<u8>(right[i] ^ seal[i]);
  if (differs != 0) return false;
  plain.assign(sealed.begin(), sealed.end());
  stream.Mix(plain);
  return true;
}

}  // namespace ssx::net
