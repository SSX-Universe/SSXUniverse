#include "ssx/core/sound.h"

#include <algorithm>
#include <cstring>

namespace ssx {
namespace {

void Put(std::vector<u8>& d, u32 v, int bytes) {
  for (int i = 0; i < bytes; ++i) d.push_back(static_cast<u8>(v >> (8 * i)));
}
void PutTag(std::vector<u8>& d, const char* tag) { d.insert(d.end(), tag, tag + 4); }
u32 Get(std::span<const u8> d, size_t at, int bytes) {
  u32 v = 0;
  for (int i = 0; i < bytes; ++i) v |= u32{d[at + static_cast<size_t>(i)]} << (8 * i);
  return v;
}

}  // namespace

std::vector<u8> EncodeWav(const Sound& s) {
  const u32 channels = static_cast<u32>(s.channels), rate = static_cast<u32>(s.rate);
  const u32 bytes = static_cast<u32>(s.samples.size() * 2);
  std::vector<u8> d;
  d.reserve(44 + bytes);
  PutTag(d, "RIFF");
  Put(d, 36 + bytes, 4);
  PutTag(d, "WAVE");
  PutTag(d, "fmt ");
  Put(d, 16, 4);
  Put(d, 1, 2);  // PCM
  Put(d, channels, 2);
  Put(d, rate, 4);
  Put(d, rate * channels * 2, 4);
  Put(d, channels * 2, 2);
  Put(d, 16, 2);
  PutTag(d, "data");
  Put(d, bytes, 4);
  for (i16 v : s.samples) Put(d, static_cast<u16>(v), 2);
  return d;
}

bool DecodeWav(std::span<const u8> d, Sound& out) {
  if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) != 0 || std::memcmp(d.data() + 8, "WAVE", 4) != 0) return false;
  Sound s;
  for (size_t at = 12; d.size() - at >= 8;) {
    const size_t size = Get(d, at + 4, 4);
    const u8* tag = d.data() + at;
    at += 8;
    if (size > d.size() - at) return false;
    if (std::memcmp(tag, "fmt ", 4) == 0) {
      if (size < 16 || Get(d, at, 2) != 1 || Get(d, at + 14, 2) != 16) return false;
      s.channels = static_cast<int>(Get(d, at + 2, 2));
      s.rate = static_cast<int>(std::min(Get(d, at + 4, 4), 1000000u));
      if (s.channels < 1 || s.channels > 2 || s.rate < 1000 || s.rate > 192000) return false;
    } else if (std::memcmp(tag, "data", 4) == 0) {
      if (s.channels == 0) return false;
      const size_t frame = static_cast<size_t>(s.channels) * 2;
      s.samples.resize(size / frame * static_cast<size_t>(s.channels));
      for (size_t i = 0; i < s.samples.size(); ++i) s.samples[i] = static_cast<i16>(Get(d, at + i * 2, 2));
      out = std::move(s);
      return true;
    }
    at += std::min(size + (size & 1), d.size() - at);
  }
  return false;
}

}  // namespace ssx
