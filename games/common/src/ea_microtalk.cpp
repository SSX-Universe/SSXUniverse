// Ported from SSX-Library's FileHandlers/Audio/UtkCodec.cs (GPL-3.0), a port of the UTK decoder of vgmstream
// (src/coding/ea_mt_decoder/utkdec.c, https://github.com/vgmstream/vgmstream), whose licence asks for this to be kept:
//
//     Copyright (c) 2008-2025 Adam Gashlin, Fastelbja, Ronny Elfert, bnnm,
//     Christopher Snowhill, NicknineTheEagle, bxaimc, Thealexbarney, CyberBotX,
//     EdnessP, et al
//
//     Permission to use, copy, modify, and distribute this software for any
//     purpose with or without fee is hereby granted, provided that the above
//     copyright notice and this permission notice appear in all copies.
//
//     THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
//     WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
//     MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
//     ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
//     WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
//     ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
//     OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

#include "ssx/games/common/ea_microtalk.h"

#include <algorithm>
#include <cmath>

namespace ssx::games::common {
namespace {

constexpr float kReflections[64] = {
    0.000000f, -0.996776f, -0.990327f, -0.983879f, -0.977431f, -0.970982f, -0.964534f, -0.958085f,
    -0.951637f, -0.930754f, -0.904960f, -0.879167f, -0.853373f, -0.827579f, -0.801786f, -0.775992f,
    -0.750198f, -0.724405f, -0.698611f, -0.670635f, -0.619048f, -0.567460f, -0.515873f, -0.464286f,
    -0.412698f, -0.361111f, -0.309524f, -0.257937f, -0.206349f, -0.154762f, -0.103175f, -0.051587f,
    0.000000f, 0.051587f, 0.103175f, 0.154762f, 0.206349f, 0.257937f, 0.309524f, 0.361111f,
    0.412698f, 0.464286f, 0.515873f, 0.567460f, 0.619048f, 0.670635f, 0.698611f, 0.724405f,
    0.750198f, 0.775992f, 0.801786f, 0.827579f, 0.853373f, 0.879167f, 0.904960f, 0.930754f,
    0.951637f, 0.958085f, 0.964534f, 0.970982f, 0.977431f, 0.983879f, 0.990327f, 0.996776f};

// Which command the next eight bits begin with, by the kind of the last one.
constexpr u8 kCommands[2][256] = {
    {
        4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 17, 4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 21,
        4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 18, 4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 25,
        4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 17, 4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 22,
        4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 18, 4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 0,
        4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 17, 4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 21,
        4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 18, 4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 26,
        4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 17, 4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 22,
        4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 18, 4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 2},
    {
        4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 23, 4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 27,
        4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 24, 4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 1,
        4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 23, 4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 28,
        4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 24, 4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 3,
        4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 23, 4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 27,
        4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 24, 4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 1,
        4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 23, 4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 28,
        4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 24, 4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 3},
};
constexpr u8 kNextKind[29] = {1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
constexpr u8 kLength[29] = {8, 7, 8, 7, 2, 2, 2, 3, 3, 4, 4, 3, 3, 5, 5, 4, 4, 6, 6, 5, 5, 7, 7, 6, 6, 8, 8, 7, 7};
constexpr i8 kPulse[29] = {0, 0, 0, 0, 0, -1, 1, -1, 1, -2, 2, -2, 2, -3, 3, -3, 3, -4, 4, -4, 4, -5, 5, -5, 5, -6, 6, -6, 6};

// The filter that reflections along a tube make.
void ToFilter(const std::array<float, 12>& reflect, std::array<float, 12>& filter) {
  std::array<float, 12> found{}, now{};
  now[0] = 1.0f;
  for (size_t i = 0; i < 11; ++i) now[i + 1] = reflect[i];
  for (size_t i = 0; i < 12; ++i) {
    float x = -(reflect[11] * now[11]);
    for (size_t j = 11; j-- > 0;) {
      x -= reflect[j] * now[j];
      now[j + 1] = x * reflect[j] + now[j];
    }
    now[0] = x;
    found[i] = x;
    for (size_t j = 0; j < i; ++j) x -= found[i - 1 - j] * filter[j];
    filter[i] = x;
  }
}

}  // namespace

u32 MicroTalk::Read(int count) {
  const u32 value = Peek(count);
  bits_ >>= count;
  count_ -= count;
  if (count_ < 8) {
    bits_ |= u32{Byte()} << count_;
    count_ += 8;
  }
  return value;
}

void MicroTalk::Header() {
  half_ = Read(1) == 1;
  many_ = 32 - static_cast<int>(Read(4));
  gains_[0] = 8.0f * static_cast<float>(1 + Read(4));
  const float by = 1.04f + static_cast<float>(Read(6)) * 0.001f;
  for (size_t i = 1; i < gains_.size(); ++i) gains_[i] = gains_[i - 1] * by;
}

void MicroTalk::Pulses(bool many, float* out, int apart) {
  if (!many) {
    for (int i = 0; i < kPart; i += apart) {
      const u32 next = Peek(2);
      out[i] = next == 1 ? -2.0f : next == 3 ? 2.0f : 0.0f;
      (void)Read((next & 1) != 0 ? 2 : 1);
    }
    return;
  }
  size_t kind = 0;
  for (int i = 0; i < kPart;) {
    const u8 command = kCommands[kind][Peek(8)];
    kind = kNextKind[command];
    (void)Read(kLength[command]);
    if (command > 3) {
      out[i] = kPulse[command];
      i += apart;
    } else if (command > 1) {
      for (int left = 7 + static_cast<int>(Read(6)); left > 0 && i < kPart; --left, i += apart) out[i] = 0.0f;
    } else {
      float x = 7.0f;
      while (Read(1) != 0) x += 1.0f;
      out[i] = Read(1) == 0 ? -x : x;
      i += apart;
    }
  }
}

void MicroTalk::Filter(int from, int blocks) {
  std::array<float, 12> filter{};
  ToFilter(reflect_, filter);
  float* at = samples_.data() + kBefore + from;
  for (int i = 0; i < blocks; ++i) {
    for (size_t j = 0; j < 12; ++j, ++at) {
      float x = *at;
      for (size_t k = 0; k < 12; ++k) x += filter[k] * last_[k < j ? k + 12 - j : k - j];
      last_[11 - j] = x;
      *at = x;
    }
  }
}

void MicroTalk::Frame() {
  if (!begun_) {
    Header();
    begun_ = true;
  }
  bool many = false;
  std::array<float, 12> towards;
  for (size_t i = 0; i < 12; ++i) {
    const u32 which = i < 4 ? Read(6) : 16 + Read(5);
    if (i == 0) many = static_cast<int>(which) < many_;
    towards[i] = (kReflections[which] - reflect_[i]) * 0.25f;
  }
  constexpr int kEdge = 5;
  std::array<float, kEdge + kPart + kEdge> pulses{};
  for (int i = 0; i < 4; ++i) {
    const int back = static_cast<int>(Read(8));
    const float echo = static_cast<float>(Read(4)) / 15.0f;
    float gain = gains_[Read(6)];
    if (!half_) {
      Pulses(many, pulses.data() + kEdge, 1);
    } else {  // every other one, with those between left out or drawn from their neighbours
      const int odd = static_cast<int>(Read(1));
      const bool none = Read(1) != 0;
      Pulses(many, pulses.data() + kEdge + odd, 2);
      float* rest = pulses.data() + kEdge + (1 - odd);
      if (none) {
        for (int j = 0; j < kPart; j += 2) rest[j] = 0.0f;
      } else {
        std::fill_n(pulses.begin(), kEdge, 0.0f);
        std::fill_n(pulses.begin() + kEdge + kPart, kEdge, 0.0f);
        for (int j = 0; j < kPart; j += 2) {
          const auto beside = [&](int by) { return rest[j + by] + rest[j - by]; };
          rest[j] = beside(5) * 0.01803268f - beside(3) * 0.11459156f + beside(1) * 0.59738597f;
        }
        gain *= 0.5f;
      }
    }
    const int to = kPart * i;
    for (int j = 0; j < kPart; ++j) {
      samples_[static_cast<size_t>(kBefore + to + j)] = gain * pulses[static_cast<size_t>(kEdge + j)] + echo * samples_[static_cast<size_t>(std::max(to + 216 - back + j, 0))];
    }
  }
  std::copy_n(samples_.begin() + kPart + kBefore, kBefore, samples_.begin());  // what later echoes are of: before the filter
  for (int i = 0; i < 4; ++i) {
    for (size_t j = 0; j < 12; ++j) reflect_[j] += towards[j];
    Filter(12 * i, i < 3 ? 1 : 33);
  }
}

void MicroTalk::Decode(std::span<const u8> block, size_t samples, std::vector<i16>& out) {
  data_ = block;
  at_ = 1;  // after whether a stream begins here, which is known (SSX 3's snd/mix/supmutpf.cpp skips it too)
  bits_ = Byte();
  count_ = 8;
  while (samples > 0) {
    Frame();
    const size_t now = std::min<size_t>(samples, kFrame);
    Put(now, out);
    samples -= now;
  }
  data_ = {};
}

void MicroTalk::DecodeMarked(std::span<const u8> data, size_t samples, size_t loopFrom, std::vector<i16>& out) {
  data_ = data;
  at_ = 0;
  const size_t fresh = loopFrom == kNoLoop ? kNoLoop : (loopFrom + kFrame - 1) / kFrame;
  const auto two = [&] {
    const u32 high = Byte();
    return static_cast<i16>(static_cast<u16>(high << 8 | Byte()));
  };
  for (size_t frame = 0; samples > 0; ++frame) {
    if (frame == fresh) *this = MicroTalk{data_, at_};  // where a loop goes back to, it starts again
    const bool marked = Byte() == 0xEE;
    bits_ = Byte();
    count_ = 8;
    Frame();
    --at_;  // the byte read ahead begins what follows
    if (marked) {
      const int from = two(), count = two();
      for (int i = 0; i < count; ++i) {
        const i16 s = two();
        if (from >= 0 && from + i < kFrame) samples_[static_cast<size_t>(kBefore + from + i)] = static_cast<float>(s);
      }
    }
    const size_t now = std::min<size_t>(samples, kFrame);
    Put(now, out);
    samples -= now;
  }
  data_ = {};
}

void MicroTalk::Put(size_t samples, std::vector<i16>& out) const {
  for (size_t i = 0; i < samples; ++i) {
    const float s = samples_[kBefore + i];
    out.push_back(std::isfinite(s) ? static_cast<i16>(std::lround(std::clamp(s, -32768.0f, 32767.0f))) : i16{0});
  }
}

}  // namespace ssx::games::common
