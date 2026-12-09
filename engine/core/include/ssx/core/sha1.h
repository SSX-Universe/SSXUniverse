#pragma once

#include "ssx/core/types.h"

#include <array>
#include <string>

namespace ssx {

// SHA-1, used to identify disc images (the hash dump databases publish). Not for security.
class Sha1 {
public:
  using Digest = std::array<u8, 20>;

  Sha1();
  void Update(const void* data, size_t size);
  Digest Finish();  // the object must not be used after this

  static std::string ToHex(const Digest& digest);

private:
  void Block(const u8* block);

  u32 state_[5];
  u64 length_ = 0;  // bytes
  u8 buffer_[64];
  size_t buffered_ = 0;
};

}  // namespace ssx
