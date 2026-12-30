#pragma once

#include "ssx/core/types.h"

#include <bit>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Writing and reading what goes over the network: little-endian, whatever the machine.
namespace ssx::net {

class Writer {
public:
  explicit Writer(std::vector<u8>& out) : out_(out) {}
  void U8(u8 v) { out_.push_back(v); }
  void U16(u16 v) { Put(v, 2); }
  void U32(u32 v) { Put(v, 4); }
  void U64(u64 v) { Put(v, 8); }
  void F32(float v) { U32(std::bit_cast<u32>(v)); }
  void Bytes(std::span<const u8> data) { out_.insert(out_.end(), data.begin(), data.end()); }
  // At most 65535 bytes of it.
  void Text(std::string_view text) {
    text = text.substr(0, 0xFFFF);
    U16(static_cast<u16>(text.size()));
    out_.insert(out_.end(), text.begin(), text.end());
  }

private:
  void Put(u64 v, int bytes) {
    for (int i = 0; i < bytes; ++i) out_.push_back(static_cast<u8>(v >> (8 * i)));
  }
  std::vector<u8>& out_;
};

// Reads what anybody may have sent. Past the end everything is 0 and Ok() is false: read it all, then check once.
// The values themselves still need checking.
class Reader {
public:
  explicit Reader(std::span<const u8> data) : data_(data) {}
  bool Ok() const { return ok_; }
  bool AtEnd() const { return data_.empty(); }
  u8 U8() { return static_cast<u8>(Get(1)); }
  u16 U16() { return static_cast<u16>(Get(2)); }
  u32 U32() { return static_cast<u32>(Get(4)); }
  u64 U64() { return Get(8); }
  float F32() { return std::bit_cast<float>(U32()); }
  std::span<const u8> Rest() const { return data_; }  // what hasn't been read yet
  std::span<const u8> Bytes(size_t size) {
    if (size > data_.size()) {
      ok_ = false;
      data_ = {};
      return {};
    }
    const std::span<const u8> out = data_.first(size);
    data_ = data_.subspan(size);
    return out;
  }
  std::string Text() {
    const std::span<const u8> bytes = Bytes(U16());
    return std::string(bytes.begin(), bytes.end());
  }

private:
  u64 Get(size_t bytes) {
    const std::span<const u8> in = Bytes(bytes);
    u64 v = 0;
    for (size_t i = 0; i < in.size(); ++i) v |= static_cast<u64>(in[i]) << (8 * i);
    return v;
  }
  std::span<const u8> data_;
  bool ok_ = true;
};

}  // namespace ssx::net
