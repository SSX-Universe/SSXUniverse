#include "ssx/games/common/ps2_skin.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace ssx::games::common {
namespace {

// Little-endian values; what is past the end reads as 0.
class Data {
public:
  explicit Data(std::span<const u8> bytes) : bytes_(bytes) {}
  size_t Size() const { return bytes_.size(); }
  bool Has(size_t at, size_t size) const { return at <= bytes_.size() && size <= bytes_.size() - at; }
  u32 U16(size_t at) const { return Has(at, 2) ? u32{bytes_[at]} | u32{bytes_[at + 1]} << 8 : 0; }
  u32 U32(size_t at) const { return Has(at, 4) ? U16(at) | U16(at + 2) << 16 : 0; }
  i32 I16(size_t at) const { return static_cast<i16>(U16(at)); }
  float F32(size_t at) const {
    const u32 bits = U32(at);
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
  }

private:
  std::span<const u8> bytes_;
};

class Packets {
public:
  std::vector<SkinBatch> batches;

  Packets(Data d, size_t at, u32 firstMatrix) : d_(d), firstMatrix_(static_cast<i32>(firstMatrix)) {
    constexpr int kMostTags = 4096;
    for (int i = 0; i < kMostTags && d.Has(at, 16); ++i) {
      const u32 tag = d.U32(at), size = (tag & 0xFFFF) * 16, kind = tag >> 28 & 7;
      Codes(at + 8, at + 16);
      Codes(at + 16, at + 16 + size);
      at += 16 + size_t{size};
      if (kind != 1) break;  // the last one
    }
    Finish();
  }

private:
  u32 Matrix(i32 address) const { return address >= firstMatrix_ ? static_cast<u32>(address - firstMatrix_) / 4 : 0; }  // of four rows each

  void Finish() {
    if (started_ && !now_.vertices.empty()) batches.push_back(std::move(now_));
    now_ = {};
    started_ = false;
  }
  void Codes(size_t at, size_t end) {
    end = std::min(end, d_.Size());
    while (at + 4 <= end) {
      const u32 code = d_.U32(at), command = code >> 24 & 0x7F, count = (code >> 16 & 0xFF) != 0 ? code >> 16 & 0xFF : 256;
      at += 4;
      if (command >= 0x60) {
        const u32 parts = (command >> 2 & 3) + 1, bytes = 4u >> (command & 3), size = (parts * bytes * count + 3) & ~3u;
        if (bytes == 0 || (command & 3) == 3) return;
        Unpack(parts, bytes, code & 0x3FF, count, at);
        at += size;
      } else if (command == 0x30 || command == 0x31) {
        at += 16;
      } else if (command == 0x20) {
        at += 4;
      } else if (command == 0x14 || command == 0x15 || command == 0x17) {
        Finish();
      }
    }
  }
  void Unpack(u32 parts, u32 bytes, u32 address, u32 count, size_t at) {
    if (parts == 4 && bytes == 4 && address == 0) {  // a batch begins
      Finish();
      started_ = true;
      const u32 strips = d_.U32(at + 16), vertices = d_.U32(at + 28);
      for (u32 i = 0; i < strips && i + 2 < count; ++i) now_.strips.push_back(d_.U32(at + 32 + size_t{i} * 16));
      now_.vertices.resize(std::min(vertices, 256u));
      return;
    }
    const size_t n = std::min<size_t>(count, now_.vertices.size());
    for (size_t i = 0; i < n; ++i) {
      SkinBatch::Vertex& v = now_.vertices[i];
      const size_t e = at + i * parts * bytes;
      if (parts == 4 && bytes == 2) {
        for (size_t k = 0; k < 2; ++k) v.uv[k] = static_cast<float>(d_.I16(e + k * 2)) / 4096.0f;
        v.matrix = Matrix(d_.I16(e + 4));
      } else if (parts == 3 && bytes == 2) {
        for (size_t k = 0; k < 3; ++k) v.normal[k] = static_cast<float>(d_.I16(e + k * 2)) * (1.0f / 32768.0f);
      } else if (parts == 3 && bytes == 4) {
        for (size_t k = 0; k < 3; ++k) v.position[k] = d_.F32(e + k * 4);
      }
    }
  }

  const Data d_;
  const i32 firstMatrix_;
  SkinBatch now_;
  bool started_ = false;
};

}  // namespace

std::vector<SkinBatch> ReadSkinPackets(std::span<const u8> data, size_t at, u32 firstMatrix) { return std::move(Packets(Data(data), at, firstMatrix).batches); }

size_t OffsetInProgram(std::span<const u8> program, u32 address, size_t size) {
  const Data d(program);
  if (d.U32(0) != 0x464C457F) return 0;
  const size_t headers = d.U32(28), each = d.U16(42), count = d.U16(44);
  for (size_t i = 0; i < count; ++i) {
    const size_t at = headers + i * each;
    const u32 offset = d.U32(at + 4), start = d.U32(at + 8), has = d.U32(at + 16);
    if (address >= start && address - start <= has && size <= has - (address - start) && d.Has(size_t{offset} + (address - start), size)) return size_t{offset} + (address - start);
  }
  return 0;
}

}  // namespace ssx::games::common
