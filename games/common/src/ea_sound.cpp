#include "ssx/games/common/ea_sound.h"

#include "ssx/games/common/ea_microtalk.h"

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
  u32 loopOffsets[2] = {0, 0};  // where what is packed anew for the loop begins, from the start of the channel's
  i32 pan = 64, randomVolume = 0, randomCents = 0, randomCentsOfAll = 0, loopFrom = -1, loopTo = -1;
  i32 points = 1, startVolume = 127, tremoloLength = 0, vibratoLength = 0, vibratoDepth = 0;
  i32 velocityMin = 0, velocityMax = 127, keyMin = 0, keyMax = 127, release = -1, bendRange = 0;
  u32 version = 3;  // of a stream's data, where it isn't said (sgparse.cpp)
  size_t envelope = 0, tremolo = 0, vibrato = 0;  // where in the data they are; 0 for none
  bool more = false;                              // another sound's tags follow
};

// Reads one sound's tags and moves `at` past them.
bool ReadTags(std::span<const u8> d, size_t& at, Header& h) {
  while (at < d.size()) {
    const u8 tag = d[at++];
    if (tag == 0xFC || tag == 0xFD) continue;             // padding; the platform's tags follow
    if (tag == 0xFF || tag == 0xFE) {
      h.more = tag == 0xFE;
      return h.channels >= 1 && h.channels <= kMaxChannels && h.frames <= kMaxFrames;
    }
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
    const i32 s = static_cast<i32>(value);
    // Tables are as far from the tag's own data as it says.
    const size_t table = value >= 0 && static_cast<u64>(value) < d.size() - at ? at + static_cast<size_t>(value) : 0;
    switch (tag) {
    case 0x01: h.velocityMin = s; break;
    case 0x02: h.velocityMax = s; break;
    case 0x03: h.keyMin = s; break;
    case 0x04: h.keyMax = s; break;
    case 0x07: h.baseKey = v; break;
    case 0x08: h.release = s; break;
    case 0x0A: h.bendRange = s; break;
    case 0x0E: h.volume = v; break;
    case 0x09: h.points = s; break;
    case 0x0C: h.pan = s; break;
    case 0x0F: h.randomVolume = s; break;
    case 0x10: h.detune = s; break;
    case 0x11: h.randomCents = s; break;
    case 0x19: h.envelope = table; break;
    case 0x1A: h.loopOffsets[0] = v; break;
    case 0x1C: h.startVolume = s; break;
    case 0x1D: h.tremolo = table; break;
    case 0x1E: h.tremoloLength = s & 0xFF; break;
    case 0x20: h.vibrato = table; break;
    case 0x21: h.vibratoLength = s & 0xFF; break;
    case 0x22: h.vibratoDepth = s; break;
    case 0x24: h.randomCentsOfAll = s; break;
    case 0x26: h.loopOffsets[1] = v; break;
    case 0x82: h.channels = v; break;
    case 0x84: h.rate = v; break;
    case 0x85: h.frames = v; break;
    case 0x80: h.version = v; break;
    case 0x86: h.loopFrom = s; break;
    case 0x87: h.loopTo = s; break;
    case 0x88: h.offsets[0] = v; break;
    case 0x89: h.offsets[1] = v; break;
    case 0xA0: h.codec = v; break;
    default: break;
    }
    at += size;
  }
  return false;
}

bool ReadHeader(std::span<const u8> d, size_t at, Header& h) {
  if (at + 4 > d.size() || d[at] != 'P' || d[at + 1] != 'T') return false;
  return ReadTags(d, at += 4, h);
}

// EA-XA: the last two samples (in a stream's blocks; a bank's sounds start from silence), then groups of 15 bytes for 28 samples: the filter and the shift, then 4 bits each, the
// high half of a byte first.
bool ReadXa(std::span<const u8> d, size_t at, u32 frames, std::vector<i16>& out, bool goesOn = true) {
  constexpr int kFilter[4][2] = {{0, 0}, {240, 0}, {460, -208}, {392, -220}};
  if (at > d.size() || d.size() - at < (goesOn ? 4 : 0) + size_t{(frames + 27) / 28} * 15) return false;
  int last = 0, before = 0;
  if (goesOn) {
    last = static_cast<i16>(U16(d, at)), before = static_cast<i16>(U16(d, at + 2));
    at += 4;
  }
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

// A sound's samples, at the rate its key and tuning give it.
bool ReadLayerSound(std::span<const u8> d, const Header& h, EaSound& out, std::string* error) {
  constexpr u32 kMicroTalk = 4, kAdpcm = 5, kBytes = 9, kXa = 10;
  if ((h.codec != kAdpcm && h.codec != kBytes && h.codec != kMicroTalk && h.codec != kXa) || h.channels > 2 || h.rate == 0) return Fail(error, "not audio of a kind that is known");
  EaSound sound;
  const double cents = h.detune - (static_cast<double>(h.baseKey) - 60.0) * 100.0;  // played at the middle key
  sound.rate = static_cast<int>(std::lround(h.rate * std::exp2(std::clamp(cents, -4800.0, 4800.0) / 1200.0)));
  sound.volume = static_cast<float>(std::min(h.volume, 127u)) / 127.0f;
  sound.channels.resize(h.channels);
  for (u32 c = 0; c < h.channels; ++c) {
    if (h.codec == kMicroTalk) {  // in the banks loaded by name
      // How much it packs into a byte is up to the sound (birds are silent most of the time), but each 432 samples
      // take several bytes.
      if (h.offsets[c] >= d.size() || h.frames / 432 > d.size() - h.offsets[c]) return Fail(error, "cut short");
      MicroTalk talk;
      if (h.version >= 3) {
        // The loop is packed by itself: only as much as comes before it is from the first part (SSX 3's snd/mix/supmutlf.cpp).
        const std::span<const u8> all = d.subspan(h.offsets[c]);
        const u32 before = h.loopFrom > 0 && h.loopTo > h.loopFrom && static_cast<u32>(h.loopFrom) < h.frames && h.loopOffsets[c] != 0 ? static_cast<u32>(h.loopFrom) : 0;
        if (before != 0 && h.loopOffsets[c] >= all.size()) return Fail(error, "cut short");
        if (before != 0) talk.DecodeMarked(all, before, sound.channels[c]);
        talk = {};
        talk.DecodeMarked(all.subspan(before != 0 ? h.loopOffsets[c] : 0), h.frames - before, sound.channels[c]);
      } else talk.Decode(d.subspan(h.offsets[c]), h.frames, sound.channels[c]);
    } else if (h.codec == kBytes) {  // plain samples of 8 bits, with a sign
      if (h.offsets[c] > d.size() || d.size() - h.offsets[c] < h.frames) return Fail(error, "cut short");
      for (u32 i = 0; i < h.frames; ++i) sound.channels[c].push_back(static_cast<i16>(static_cast<i8>(d[h.offsets[c] + i]) * 256));
    } else if (h.codec == kXa) {  // the crowds at the start and finish, among those loaded by name
      if (!ReadXa(d, h.offsets[c], h.frames, sound.channels[c], false)) return Fail(error, "cut short");
    } else if (!ReadPsAdpcm(d, h.offsets[c], h.frames, sound.channels[c])) return Fail(error, "cut short");
  }
  out = std::move(sound);
  return true;
}

}  // namespace

bool ReadEaStream(std::span<const u8> d, size_t& at, EaSound& out, std::string* error) {
  Header h;
  if (!IsTag(d, at, "SCHl") || !ReadHeader(d, at + 8, h)) return Fail(error, "no stream here");
  constexpr u32 kMicroTalk = 4, kXa = 10;
  if (h.codec != kXa && (h.codec != kMicroTalk || h.version >= 3)) return Fail(error, "not audio of a kind that is known");
  std::vector<MicroTalk> talk(h.codec == kMicroTalk ? h.channels : 0);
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
        const size_t from = base + U32(block, 12 + size_t{c} * 4);
        if (h.codec == kMicroTalk) {
          if (from >= size || frames / 64 > size) return Fail(error, "a damaged block");  // near silence packs to a tenth of a byte
          talk[c].Decode(block.subspan(from), frames, piece.channels[c]);
        } else if (!ReadXa(block, from, frames, piece.channels[c])) {
          return Fail(error, "a damaged block");
        }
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

// Version 4 is SSX (2000)'s, whose banks have the same layout.
bool IsBank(std::span<const u8> d) { return IsTag(d, 0, "BNKl") && (U16(d, 4) == 4 || U16(d, 4) == 5); }

// "BNKl", a version and the number of sounds (16 bits each); from 0x14, where each one's header is, from that entry on
// (0: none). The samples' offsets are from the start of the bank.
bool ReadEaBankPatch(std::span<const u8> d, u32 index, EaPatch& out, std::string* error) {
  if (!IsBank(d)) return Fail(error, "not a bank this version understands");
  const size_t entry = 0x14 + size_t{index} * 4;
  if (index >= U16(d, 6) || U32(d, entry) == 0) return Fail(error, "no such sound");
  size_t at = entry + U32(d, entry);
  if (at + 4 > d.size() || d[at] != 'P' || d[at + 1] != 'T') return Fail(error, "no such sound");
  at += 4;
  EaPatch patch;
  constexpr size_t kMostLayers = 12;  // as many as the game's library plays (SNDBANKI_playpatch)
  for (bool more = true; more && patch.layers.size() < kMostLayers;) {
    Header h;
    if (!ReadTags(d, at, h)) return Fail(error, "no such sound");
    EaLayer layer;
    if (!ReadLayerSound(d, h, layer.sound, error)) return false;
    if (patch.layers.empty()) patch.randomCents = static_cast<float>(std::abs(h.randomCentsOfAll));
    // The last sample of the loop; some name the end of the sound instead.
    layer.loops = h.loopFrom >= 0 && h.loopTo > h.loopFrom && static_cast<u32>(h.loopTo) <= h.frames;
    if (layer.loops) layer.loopFrom = static_cast<size_t>(h.loopFrom), layer.loopTo = std::min(static_cast<size_t>(h.loopTo) + 1, size_t{h.frames});
    layer.pan = static_cast<float>(std::clamp(h.pan, 0, 127) - 64) / 64.0f;
    layer.randomVolume = static_cast<float>(std::abs(h.randomVolume)) / 127.0f;
    layer.randomCents = static_cast<float>(std::abs(h.randomCents));
    const auto level = [](i32 v) { return static_cast<float>(std::clamp(v, 0, 127)) / 127.0f; };
    if (h.envelope != 0 && h.points > 0 && h.points <= 127 && h.envelope + static_cast<size_t>(h.points) * 8 <= d.size()) {
      layer.startVolume = level(h.startVolume);
      for (size_t i = 0; i < static_cast<size_t>(h.points); ++i) {
        const i32 ticks = static_cast<i32>(U32(d, h.envelope + i * 8));
        layer.envelope.push_back({static_cast<float>(ticks) * 0.01f, level(static_cast<i32>(U32(d, h.envelope + i * 8 + 4)))});
      }
      // The point a released note goes to (SNDrelease), over that point's time.
      if (h.release >= 0 && h.release < h.points) layer.releaseSeconds = std::max(layer.envelope[static_cast<size_t>(h.release)].seconds, 0.0f);
    }
    layer.keyMin = std::clamp(h.keyMin, 0, 127), layer.keyMax = std::clamp(h.keyMax, 0, 127);
    layer.velocityMin = std::clamp(h.velocityMin, 0, 127), layer.velocityMax = std::clamp(h.velocityMax, 0, 127);
    layer.bendCents = static_cast<float>(std::clamp(h.bendRange, 0, 48)) * 100.0f;
    const auto wave = [&](size_t from, i32 length, std::vector<float>& to, auto&& value) {
      if (from == 0 || from + static_cast<size_t>(length) > d.size()) return;
      for (size_t i = 0; i < static_cast<size_t>(length); ++i) to.push_back(value(static_cast<i8>(d[from + i])));
    };
    wave(h.tremolo, h.tremoloLength, layer.tremolo, [&](i8 v) { return level(v); });
    wave(h.vibrato, h.vibratoLength, layer.vibrato, [&](i8 v) { return static_cast<float>(v - 64) * static_cast<float>(h.vibratoDepth) / 64.0f; });
    patch.layers.push_back(std::move(layer));
    more = h.more;
  }
  out = std::move(patch);
  return true;
}

bool ReadEaBankSound(std::span<const u8> d, u32 index, EaSound& out, std::string* error) {
  if (!IsBank(d)) return Fail(error, "not a bank this version understands");
  const size_t entry = 0x14 + size_t{index} * 4;
  Header h;
  if (index >= U16(d, 6) || U32(d, entry) == 0 || !ReadHeader(d, entry + U32(d, entry), h)) return Fail(error, "no such sound");
  return ReadLayerSound(d, h, out, error);
}

}  // namespace ssx::games::common
