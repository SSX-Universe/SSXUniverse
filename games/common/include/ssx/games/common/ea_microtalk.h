#pragma once

#include "ssx/core/types.h"

#include <array>
#include <span>
#include <vector>

namespace ssx::games::common {

// EA's MicroTalk (codec 4 of its sound library), which packs speech and a few songs to a tenth: what is left of a voice
// once a filter and an echo of itself are taken away, in frames of 432 samples. One for each channel of a stream. Files of
// version 3 and up of the library have marks between the frames (DecodeMarked); SSX 3's streams are of version 2, the
// sound banks it loads by name (the course's own sounds) of version 3.
class MicroTalk {
public:
  // A block's worth, which goes on from the last. Where the data ends early it goes on as if there were zeros.
  void Decode(std::span<const u8> block, size_t samples, std::vector<i16>& out);
  // Version 3 (utk_rev3_decode_frame): each frame starts on a byte, after a byte that is 0xEE when samples as they are
  // follow it (where in the frame, how many, then each, 16 bits big-endian), which take the place of those it made. A
  // sound that loops starts again, header and all, with the frame after the one its loop begins in, so that a loop can
  // go back there; samples as they are cover the seam.
  static constexpr size_t kNoLoop = ~size_t{0};
  void DecodeMarked(std::span<const u8> data, size_t samples, size_t loopFrom, std::vector<i16>& out);

  MicroTalk() = default;

private:
  MicroTalk(std::span<const u8> data, size_t at) : data_(data), at_(at) {}

  static constexpr int kFrame = 432, kPart = 108, kBefore = 324;  // samples: in a frame, in a quarter, and kept from the last
  u32 Peek(int count) const { return bits_ & ((1u << count) - 1); }
  u32 Read(int count);
  u8 Byte() { return at_ < data_.size() ? data_[at_++] : (++at_, u8{0}); }  // past the end: zeros
  void Header();
  void Frame();
  void Pulses(bool many, float* out, int apart);
  void Filter(int from, int blocks);
  void Put(size_t samples, std::vector<i16>& out) const;

  std::span<const u8> data_;
  size_t at_ = 0;
  u32 bits_ = 0;
  int count_ = 0;
  bool begun_ = false, half_ = false;
  int many_ = 0;
  std::array<float, 64> gains_{};
  std::array<float, 12> reflect_{}, last_{};
  std::array<float, kBefore + kFrame> samples_{};
};

}  // namespace ssx::games::common
