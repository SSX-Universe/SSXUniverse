#include "ssx/vfs/deflate.h"

#include <cstdlib>

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
// Everything of it is private to this file.
#define MINIZ_USE_UNALIGNED_LOADS_AND_STORES 0
#include "miniz.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace ssx::vfs {

std::vector<u8> Deflate(std::span<const u8> bytes) {
  size_t size = 0;
  void* const packed = tdefl_compress_mem_to_heap(bytes.data(), bytes.size(), &size, TDEFL_DEFAULT_MAX_PROBES);
  std::vector<u8> out;
  if (packed) out.assign(static_cast<const u8*>(packed), static_cast<const u8*>(packed) + size);
  std::free(packed);
  return out;
}

bool Inflate(std::span<const u8> packed, std::span<u8> out) {
  return !packed.empty() && !out.empty() && tinfl_decompress_mem_to_mem(out.data(), out.size(), packed.data(), packed.size(), 0) == out.size();
}

}  // namespace ssx::vfs
