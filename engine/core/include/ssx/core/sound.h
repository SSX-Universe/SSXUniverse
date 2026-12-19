#pragma once

#include "ssx/core/types.h"

#include <span>
#include <vector>

namespace ssx {

// 16-bit PCM sound, its channels interleaved.
struct Sound {
  int rate = 0;      // frames a second
  int channels = 0;  // 1 or 2
  std::vector<i16> samples;

  size_t Frames() const { return channels > 0 ? samples.size() / static_cast<size_t>(channels) : 0; }
};

// 16-bit PCM WAV, for the launcher sounds made at install time; any player opens it.
std::vector<u8> EncodeWav(const Sound& sound);
// Reads 16-bit PCM WAV with one or two channels. False for anything else.
bool DecodeWav(std::span<const u8> data, Sound& out);

}  // namespace ssx
