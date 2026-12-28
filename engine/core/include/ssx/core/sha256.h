#pragma once

#include "ssx/core/types.h"

#include <array>
#include <string>

namespace ssx {

// SHA-256, which says whether a file is the one that was meant (engine/install/update.h).
class Sha256 {
public:
  using Digest = std::array<u8, 32>;

  Sha256();
  void Update(const void* data, size_t size);
  Digest Finish();  // the object must not be used after this

  static std::string ToHex(const Digest& digest);
  static Digest Of(const void* data, size_t size);

private:
  void Block(const u8* block);

  u32 state_[8];
  u64 length_ = 0;  // bytes
  u8 buffer_[64];
  size_t buffered_ = 0;
};

}  // namespace ssx
