#pragma once

// SSX 3's animations (.afl): how the bones of a rider's parts move over time, packed tightly. Ported from the decomp's
// animation/animdatabase.cpp and animation/dcmpmain.cpp.
#include "ssx/core/types.h"

#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ssx::online::ssx3 {

class Clips {
public:
  // `data` is the unpacked file. False if it is damaged.
  bool Open(std::vector<u8> data, std::string* error);
  size_t Count() const { return clips_.size(); }
  // By the name the game gives it, such as "RNORM_FWD_CYC"; -1 if there is none.
  i32 Find(std::string_view name) const;
  float Length(i32 clip) const { return Known(clip) ? static_cast<float>(clips_[static_cast<size_t>(clip)].frames - 1) / kPerSecond : 0.0f; }
  // When the clip's nth mark is (seconds): moments the game goes by, such as a hand reaching the board. -1 if it has no such.
  float Mark(i32 clip, size_t mark) const;
  // Which parts of a rider it moves.
  size_t Parts(i32 clip) const { return Known(clip) ? clips_[static_cast<size_t>(clip)].parts : 0; }
  u8 PartId(i32 clip, size_t part) const;
  // The part's channels at `time` (seconds) into `out`. What the file doesn't have is left alone. Returns how many there are.
  size_t Sample(i32 clip, size_t part, float time, std::span<float> out) const;

private:
  static constexpr float kPerSecond = 30.0f;
  struct Clip {
    u32 firstChunk = 0;
    u32 parts = 0, chunks = 0;  // chunks for each part
    u32 frames = 0, chunkFrames = 0;
    u32 firstMark = 0, marks = 0;
  };
  bool Known(i32 clip) const { return clip >= 0 && static_cast<size_t>(clip) < clips_.size(); }
  std::vector<u8> data_;
  std::vector<Clip> clips_;
  std::unordered_map<u32, i32> names_;
  size_t chunksAt_ = 0, marksAt_ = 0, channelsAt_ = 0;
};

}  // namespace ssx::online::ssx3
