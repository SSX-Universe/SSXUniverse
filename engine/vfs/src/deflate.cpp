#include "ssx/vfs/deflate.h"

#include <cstdlib>
#include <cstring>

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
  if (packed.empty() || out.empty()) return false;
  tinfl_decompressor state;
  tinfl_init(&state);
  size_t read = packed.size(), written = out.size();
  const tinfl_status status = tinfl_decompress(&state, packed.data(), &read, out.data(), out.data(), &written, TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF | TINFL_FLAG_HAS_MORE_INPUT);  // else it makes up what is missing
  // It reads ahead: whole bytes that are still in its bits are behind the end.
  return status == TINFL_STATUS_DONE && read == packed.size() && state.m_num_bits < 8 && written == out.size();
}

}  // namespace ssx::vfs
