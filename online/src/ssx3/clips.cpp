#include "clips.h"

#include "bytes.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ssx::online::ssx3 {
namespace {

constexpr size_t kMostChannels = 255;

// How a channel's values are kept (eChanType).
enum ChannelType : u8 { Zero, Constant, Linear, Quadratic, Cubic, TwoLine, Bytes1, Bytes2, Shorts, Floats };

struct Channel {
  u8 type = Zero;
  u32 column = 0;  // among the channels kept the same way
  std::array<float, 4> k{};
};

float Float3(const Bytes& d, size_t at) {
  const u32 bits = d.U24(at) << 8;
  float value;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

}  // namespace

bool Clips::Open(std::vector<u8> data, std::string* error) {
  data_ = std::move(data);
  clips_.clear();
  names_.clear();
  const Bytes d(data_);
  const size_t count = d.U16(2), kHeader = 16, kClip = 20, kChunk = 8;
  chunksAt_ = d.U32(4);
  marksAt_ = d.U32(8);
  channelsAt_ = d.U32(12);
  if (!d.Has(kHeader, count * kClip) || chunksAt_ > d.Size() || channelsAt_ > d.Size()) {
    if (error) *error = "the animations are damaged";
    return false;
  }
  for (size_t i = 0; i < count; ++i) {
    const size_t at = kHeader + i * kClip;
    Clip clip{d.U32(at + 4), d.U16(at + 8), d.U16(at + 10), d.U16(at + 12), d.U16(at + 14), d.U16(at + 16), d.U16(at + 18)};
    const u64 chunks = u64{clip.parts} * clip.chunks;
    if (clip.frames < 2 || clip.chunkFrames < 2 || clip.chunks == 0 || !d.Has(chunksAt_ + size_t{clip.firstChunk} * kChunk, static_cast<size_t>(chunks) * kChunk)) {
      clip = {.parts = 0, .chunks = 1, .frames = 2, .chunkFrames = 2};
    }
    names_.emplace(d.U32(at), static_cast<i32>(i));
    clips_.push_back(clip);
  }
  return true;
}

i32 Clips::Find(std::string_view name) const {
  u32 hash = 0;  // bx/hashname
  for (const char c : name) {
    hash = (hash << 4) + static_cast<u8>(c);
    if (const u32 top = hash & 0xF0000000; top != 0) hash = (hash ^ (top >> 23)) ^ top;
  }
  const auto found = names_.find(hash);
  return found != names_.end() ? found->second : -1;
}

float Clips::Mark(i32 clip, size_t mark) const {
  if (!Known(clip) || mark >= clips_[static_cast<size_t>(clip)].marks) return -1.0f;
  const Bytes d(data_);
  const size_t at = marksAt_ + (clips_[static_cast<size_t>(clip)].firstMark + mark) * 4;
  return d.Has(at, 4) ? static_cast<float>(d.U16(at)) / kPerSecond : -1.0f;
}

u8 Clips::PartId(i32 clip, size_t part) const {
  if (part >= Parts(clip)) return 255;
  const Clip& c = clips_[static_cast<size_t>(clip)];
  return Bytes(data_).U8(chunksAt_ + (size_t{c.firstChunk} + part * c.chunks) * 8 + 4);
}

size_t Clips::Sample(i32 clip, size_t part, float time, std::span<float> out) const {
  if (part >= Parts(clip)) return 0;
  const Bytes d(data_);
  const Clip& c = clips_[static_cast<size_t>(clip)];
  const float last = static_cast<float>(c.frames - 1);
  time = std::isfinite(time) ? std::max(time * kPerSecond, 0.0f) : 0.0f;
  u32 chunk = c.chunks - 1;
  if (time < last) chunk = std::min(static_cast<u32>(time) / (c.chunkFrames - 1), chunk);
  else time = last;
  time = std::max(time - static_cast<float>(chunk * (c.chunkFrames - 1)), 0.0f);
  const size_t record = chunksAt_ + (size_t{c.firstChunk} + part * c.chunks + chunk) * 8;
  const size_t start = channelsAt_ + d.U32(record), frames = d.U16(record + 6);
  time = std::min(time, static_cast<float>(std::max<size_t>(frames, 1) - 1));

  // The types, four bits each, then what each channel needs, then the rows of values (dcmpInitFrameAccessor).
  const size_t count = d.U8(start);
  std::array<Channel, kMostChannels> channels;
  std::array<u32, 16> columns{};
  size_t at = start + 1;
  for (size_t i = 0; i < count; ++i) {
    const u8 pair = d.U8(at + i / 2);
    channels[i].type = static_cast<u8>(i % 2 == 0 ? pair >> 4 : pair & 15);
    channels[i].column = columns[channels[i].type]++;
  }
  at += (count + 1) / 2;
  for (size_t i = 0; i < count; ++i) {
    constexpr std::array<u8, 16> kNumbers{0, 1, 2, 3, 4, 3, 2, 2, 2, 0};
    for (size_t k = 0; k < kNumbers[channels[i].type]; ++k, at += 3) channels[i].k[k] = Float3(d, at);
    if (channels[i].type == TwoLine) channels[i].k[3] = static_cast<float>(d.U16(at)), at += 2;
  }
  const size_t bytes = frames * columns[Bytes1], halves = (frames / 2 + 1) * columns[Bytes2], shorts = frames * columns[Shorts] * 2;
  const size_t offset = at - start + bytes + halves, pad = offset & 1;
  const size_t bytesAt = at, halvesAt = at + bytes, shortsAt = halvesAt + halves + pad, floatsAt = halvesAt + halves + shorts + ((offset + shorts + pad) & 3);

  const size_t row = static_cast<size_t>(time), halfRow = static_cast<size_t>(time * 0.5f);
  const float part1 = time - static_cast<float>(row), part2 = time * 0.5f - static_cast<float>(halfRow);
  const auto between = [](auto&& value, size_t first, float part) {
    const float low = value(first);
    return part < 0.001f ? low : low + part * (value(first + 1) - low);
  };
  const size_t wanted = std::min(count, out.size());
  for (size_t i = 0; i < wanted; ++i) {
    const Channel& ch = channels[i];
    const auto& k = ch.k;
    switch (ch.type) {
      case Constant: out[i] = k[0]; break;
      case Linear: out[i] = time * k[0] + k[1]; break;
      case Quadratic: out[i] = time * (time * k[0] + k[1]) + k[2]; break;
      case Cubic: out[i] = time * (time * (time * k[0] + k[1]) + k[2]) + k[3]; break;
      case TwoLine: out[i] = time <= k[3] ? time * k[0] + k[1] : k[0] * k[3] + k[1] + k[2] * (time - k[3]); break;
      case Bytes1: out[i] = between([&](size_t r) { return static_cast<float>(d.U8(bytesAt + r * columns[Bytes1] + ch.column)); }, row, part1) * k[1] + k[0]; break;
      case Bytes2: out[i] = between([&](size_t r) { return static_cast<float>(d.U8(halvesAt + r * columns[Bytes2] + ch.column)); }, halfRow, part2) * k[1] + k[0]; break;
      case Shorts: out[i] = between([&](size_t r) { return static_cast<float>(d.U16(shortsAt + (r * columns[Shorts] + ch.column) * 2)); }, row, part1) * k[1] + k[0]; break;
      case Floats: out[i] = between([&](size_t r) { return d.F32(floatsAt + (r * columns[Floats] + ch.column) * 4); }, row, part1); break;
      default: out[i] = 0.0f; break;
    }
    if (!std::isfinite(out[i])) out[i] = 0.0f;
  }
  return count;
}

}  // namespace ssx::online::ssx3
