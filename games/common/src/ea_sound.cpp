#include "ssx/games/common/ea_sound.h"

#include <algorithm>
#include <cmath>

namespace ssx::games::common {
namespace {

constexpr u32 kMaxChannels = 6;
constexpr u32 kMaxFrames = 48000 * 600;

u32 U16(std::span<const u8> d, size_t at) { return at + 2 <= d.size() ? u32{d[at]} | (u32{d[at + 1]} << 8) : 0; }
u32 U32(std::span<const u8> d, size_t at) { return U16(d, at) | (U16(d, at + 2) << 16); }
bool IsTag(std::span<const u8> d, size_t at, const char* tag) {
  return at + 8 <= d.size() && d[at] == tag[0] && d[at + 1] == tag[1] && d[at + 2] == tag[2] && d[at + 3] == tag[3];
}
i16 Clamp16(int v) { return static_cast<i16>(std::clamp(v, -32768, 32767)); }

bool Fail(std::string* error, const char* why) {
  if (error) *error = why;
  return false;
}

// The tags used here, with the library's defaults (SNDI_parsetimbre).
struct Header {
  u32 baseKey = 60, volume = 127, channels = 1, rate = 22050, frames = 0, codec = 5;
  i32 detune = 0;
  u32 offsets[2] = {0, 0};
};

bool ReadHeader(std::span<const u8> d, size_t at, Header& h) {
  if (at + 4 > d.size() || d[at] != 'P' || d[at + 1] != 'T') return false;
  for (at += 4; at < d.size();) {
    const u8 tag = d[at++];
    if (tag == 0xFC || tag == 0xFD) continue;             // padding; the platform's tags follow
    if (tag == 0xFF || tag == 0xFE) return h.channels >= 1 && h.channels <= kMaxChannels && h.frames <= kMaxFrames;
    if (at >= d.size()) return false;
    size_t size = d[at++];
    if (size == 0xFF) {
      if (at + 4 > d.size()) return false;
      size = (size_t{d[at]} << 24) | (size_t{d[at + 1]} << 16) | (size_t{d[at + 2]} << 8) | d[at + 3];
      at += 4;
    }
    if (size > d.size() - at) return false;
    i64 value = 0;  // big endian and signed
    if (size >= 1 && size <= 4) {
      value = static_cast<i8>(d[at]);
      for (size_t i = 1; i < size; ++i) value = value * 256 + d[at + i];
    }
    const u32 v = static_cast<u32>(value);
    switch (tag) {
    case 0x07: h.baseKey = v; break;
    case 0x0E: h.volume = v; break;
    case 0x10: h.detune = static_cast<i32>(value); break;
    case 0x82: h.channels = v; break;
    case 0x84: h.rate = v; break;
    case 0x85: h.frames = v; break;
    case 0x88: h.offsets[0] = v; break;
    case 0x89: h.offsets[1] = v; break;
    case 0xA0: h.codec = v; break;
    default: break;
    }
    at += size;
  }
  return false;
}

// EA-XA: the last two samples, then groups of 15 bytes for 28 samples: the filter and the shift, then 4 bits each, the
// high half of a byte first.
bool ReadXa(std::span<const u8> d, size_t at, u32 frames, std::vector<i16>& out) {
  constexpr int kFilter[4][2] = {{0, 0}, {240, 0}, {460, -208}, {392, -220}};
  if (at > d.size() || d.size() - at < 4 + size_t{(frames + 27) / 28} * 15) return false;
  int last = static_cast<i16>(U16(d, at)), before = static_cast<i16>(U16(d, at + 2));
  at += 4;
  for (u32 done = 0; done < frames; at += 15) {
    const int* filter = kFilter[(d[at] >> 4) & 3];
    const int shift = 20 - (d[at] & 15);
    for (u32 i = 0; i < 28 && done < frames; ++i, ++done) {
      const u8 pair = d[at + 1 + i / 2];
      const int nibble = static_cast<i8>(static_cast<u8>((i & 1) ? pair << 4 : pair & 0xF0)) >> 4;
      const i16 s = Clamp16((nibble * (1 << shift) + last * filter[0] + before * filter[1] + 128) >> 8);
      out.push_back(s);
      before = last;
      last = s;
    }
  }
  return true;
}

// PS-ADPCM, as the PS2's sound chip plays it: 16 bytes for 28 samples, the low half of a byte first.
bool ReadPsAdpcm(std::span<const u8> d, size_t at, u32 frames, std::vector<i16>& out) {
  constexpr int kFilter[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
  if (at > d.size() || d.size() - at < size_t{(frames + 27) / 28} * 16) return false;
  int last = 0, before = 0;
  for (u32 done = 0; done < frames; at += 16) {
    const int* filter = kFilter[std::min(d[at] >> 4, 4)];
    const int shift = (d[at] & 15) > 12 ? 9 : d[at] & 15;
    for (u32 i = 0; i < 28 && done < frames; ++i, ++done) {
      const int nibble = (d[at + 2 + i / 2] >> ((i & 1) * 4)) & 15;
      const i16 s = Clamp16((static_cast<i16>(nibble << 12) >> shift) + ((last * filter[0] + before * filter[1] + 32) >> 6));
      out.push_back(s);
      before = last;
      last = s;
    }
  }
  return true;
}

}  // namespace

bool ReadEaStream(std::span<const u8> d, size_t& at, EaSound& out, std::string* error) {
  Header h;
  if (!IsTag(d, at, "SCHl") || !ReadHeader(d, at + 8, h)) return Fail(error, "no stream here");
  if (h.codec != 10) return Fail(error, "not EA-XA audio");
  if (!out.channels.empty() && (out.channels.size() != h.channels || out.rate != static_cast<int>(h.rate))) {
    return Fail(error, "a piece of another kind");
  }
  EaSound piece;
  piece.channels.resize(h.channels);
  size_t next = at;
  while (true) {
    const size_t size = U32(d, next + 4);
    if (size < 8 || next + 8 > d.size() || size > d.size() - next) return Fail(error, "cut short");
    if (IsTag(d, next, "SCDl")) {
      // The number of samples, then where each channel's are, from the end of that list.
      const std::span<const u8> block = d.subspan(next, size);
      const u32 frames = U32(block, 8);
      const size_t base = 12 + size_t{h.channels} * 4;
      if (frames > kMaxFrames || base > size) return Fail(error, "a damaged block");
      for (u32 c = 0; c < h.channels; ++c) {
        if (!ReadXa(block, base + U32(block, 12 + size_t{c} * 4), frames, piece.channels[c])) return Fail(error, "a damaged block");
      }
    }
    const bool end = IsTag(d, next, "SCEl");
    next += size;
    if (end) break;
  }
  for (std::vector<i16>& c : piece.channels) c.resize(std::min<size_t>(c.size(), h.frames));
  out.rate = static_cast<int>(h.rate);
  out.channels.resize(h.channels);
  for (u32 c = 0; c < h.channels; ++c) out.channels[c].insert(out.channels[c].end(), piece.channels[c].begin(), piece.channels[c].end());
  while (next < d.size() && !IsTag(d, next, "SCHl")) next += 4;  // pieces start on sectors
  at = next;
  return true;
}

// "BNKl", a version and the number of sounds (16 bits each); from 0x14, where each one's header is, from that entry on
// (0: none). The samples' offsets are from the start of the bank.
bool ReadEaBankSound(std::span<const u8> d, u32 index, EaSound& out, std::string* error) {
  if (!IsTag(d, 0, "BNKl") || U16(d, 4) != 5) return Fail(error, "not a bank this version understands");
  const size_t entry = 0x14 + size_t{index} * 4;
  Header h;
  if (index >= U16(d, 6) || U32(d, entry) == 0 || !ReadHeader(d, entry + U32(d, entry), h)) return Fail(error, "no such sound");
  if (h.codec != 5 || h.channels > 2 || h.rate == 0) return Fail(error, "not PS-ADPCM audio");
  EaSound sound;
  const double cents = h.detune - (static_cast<double>(h.baseKey) - 60.0) * 100.0;  // played at the middle key
  sound.rate = static_cast<int>(std::lround(h.rate * std::exp2(std::clamp(cents, -4800.0, 4800.0) / 1200.0)));
  sound.volume = static_cast<float>(std::min(h.volume, 127u)) / 127.0f;
  sound.channels.resize(h.channels);
  for (u32 c = 0; c < h.channels; ++c) {
    if (!ReadPsAdpcm(d, h.offsets[c], h.frames, sound.channels[c])) return Fail(error, "cut short");
  }
  out = std::move(sound);
  return true;
}

}  // namespace ssx::games::common
