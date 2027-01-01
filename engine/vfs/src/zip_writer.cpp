#include "ssx/vfs/zip_writer.h"

#include <cstdlib>
#include <cstring>

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
// Its deflate and CRC. Everything of it is private to this file.
#define MINIZ_USE_UNALIGNED_LOADS_AND_STORES 0
#include "miniz.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace ssx::vfs {
namespace {

void Put(std::string& out, u32 v, int bytes) {
  for (int i = 0; i < bytes; ++i) out += static_cast<char>(v >> (8 * i));
}

}  // namespace

bool ZipWriter::Add(const std::string& name, std::span<const u8> bytes, bool asIs) {
  constexpr u64 kMost = 0xFFFFFFFFull;
  if (name.empty() || name.size() > 0xFFFF || bytes.size() > kMost || count_ == 0xFFFF) return false;
  // Raw deflate, the quick way: these are made while somebody waits.
  size_t packedSize = 0;
  void* const packed = bytes.empty() || asIs ? nullptr : tdefl_compress_mem_to_heap(bytes.data(), bytes.size(), &packedSize, 16 | TDEFL_GREEDY_PARSING_FLAG);
  const bool deflate = packed && packedSize < bytes.size();
  const void* const data = deflate ? packed : bytes.data();
  const size_t size = deflate ? packedSize : bytes.size();

  std::string same;  // what an entry's own header and the list both have
  Put(same, 20, 2);
  Put(same, 0x800, 2);  // the name is UTF-8
  Put(same, deflate ? 8 : 0, 2);
  Put(same, 0, 2);
  Put(same, 0x21, 2);  // the first day there is, 1980-01-01
  Put(same, static_cast<u32>(mz_crc32(MZ_CRC32_INIT, bytes.data(), bytes.size())), 4);
  Put(same, static_cast<u32>(size), 4);
  Put(same, static_cast<u32>(bytes.size()), 4);
  Put(same, static_cast<u32>(name.size()), 2);
  Put(same, 0, 2);
  const std::string header = "PK\x03\x04" + same + name;
  const bool fits = size_ + header.size() + size + directory_.size() + 64 + name.size() < kMost;
  const bool good = fits && file_.Write(header.data(), header.size()) && (size == 0 || file_.Write(data, size));
  std::free(packed);
  if (!good) return false;

  directory_ += "PK\x01\x02";
  Put(directory_, 20, 2);
  directory_ += same;
  Put(directory_, 0, 2);
  Put(directory_, 0, 2);
  Put(directory_, 0, 2);
  Put(directory_, 0, 4);
  Put(directory_, static_cast<u32>(size_), 4);
  directory_ += name;
  size_ += header.size() + size;
  ++count_;
  return true;
}

bool ZipWriter::Close() {
  std::string end = "PK\x05\x06";
  Put(end, 0, 4);
  Put(end, count_, 2);
  Put(end, count_, 2);
  Put(end, static_cast<u32>(directory_.size()), 4);
  Put(end, static_cast<u32>(size_), 4);
  Put(end, 0, 2);
  return file_.Write(directory_.data(), directory_.size()) && file_.Write(end.data(), end.size()) && file_.Close();
}

}  // namespace ssx::vfs
