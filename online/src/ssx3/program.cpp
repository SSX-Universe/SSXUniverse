#include "program.h"

namespace ssx::online::ssx3 {

size_t InProgram(const Bytes& d, u32 address, size_t size) {
  if (d.U32(0) != 0x464C457F) return 0;
  const size_t headers = d.U32(28), each = d.U16(42), count = d.U16(44);
  for (size_t i = 0; i < count; ++i) {
    const size_t at = headers + i * each;
    const u32 offset = d.U32(at + 4), start = d.U32(at + 8), has = d.U32(at + 16);
    if (address >= start && address - start <= has && size <= has - (address - start) && d.Has(size_t{offset} + (address - start), size)) return size_t{offset} + (address - start);
  }
  return 0;
}

}  // namespace ssx::online::ssx3
