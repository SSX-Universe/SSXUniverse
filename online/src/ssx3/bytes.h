#pragma once

#include "ssx/core/types.h"
#include "ssx/online/vec3.h"

#include <cstring>
#include <span>

namespace ssx::online::ssx3 {

// Little-endian values out of a file's bytes. Anything past the end reads as zero, so a damaged file gives a wrong
// picture rather than a crash; counts still have to be checked against the size before looping over them.
class Bytes {
public:
  Bytes(std::span<const u8> data) : data_(data) {}

  size_t Size() const { return data_.size(); }
  bool Has(size_t at, size_t size) const { return at <= data_.size() && size <= data_.size() - at; }
  std::span<const u8> From(size_t at) const { return at <= data_.size() ? data_.subspan(at) : std::span<const u8>{}; }

  u8 U8(size_t at) const { return Has(at, 1) ? data_[at] : u8{0}; }
  u32 U16(size_t at) const { return Has(at, 2) ? u32{data_[at]} | u32{data_[at + 1]} << 8 : 0; }
  i32 I16(size_t at) const { return static_cast<i16>(U16(at)); }
  u32 U24(size_t at) const { return Has(at, 3) ? U16(at) | u32{data_[at + 2]} << 16 : 0; }
  u32 U32(size_t at) const { return Has(at, 4) ? U16(at) | U16(at + 2) << 16 : 0; }
  i32 I32(size_t at) const { return static_cast<i32>(U32(at)); }
  float F32(size_t at) const {
    const u32 bits = U32(at);
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
  }
  online::Vec3 V3(size_t at) const { return {F32(at), F32(at + 4), F32(at + 8)}; }

private:
  std::span<const u8> data_;
};

}  // namespace ssx::online::ssx3
