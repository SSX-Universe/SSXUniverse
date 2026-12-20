// Ported from SSX-Library by GlitcherOG (GPL-3.0); see world_file.h for the source files.
#include "ssx/online/ssx3/world_file.h"

#include "bytes.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"

#include <algorithm>
#include <format>

namespace ssx::online::ssx3 {
namespace {

constexpr size_t kBigTableBytes = 4096;    // its five members' table is at the start
constexpr size_t kIndexHeader = 80;
constexpr size_t kSectionBytes = 88;
constexpr size_t kAreaBytes = 96;          // the boxes the game streams by, not needed here
constexpr size_t kChunkBytes = 68;
constexpr u32 kChunkAlign = 256;
constexpr size_t kMaxPackedBlock = 4 << 20;

}  // namespace

bool WorldFile::Open(const std::string& bigPath, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  if (!file_.Open(bigPath)) return fail(std::format("{} can't be opened", bigPath));
  std::vector<u8> table(static_cast<size_t>(std::min<u64>(kBigTableBytes, file_.Size())));
  std::vector<games::common::BigMember> members;
  std::string why;
  if (!file_.ReadAt(0, table.data(), table.size()) || !games::common::ReadBigArchive(table, members, &why, file_.Size())) {
    return fail(std::format("{} isn't a world archive: {}", bigPath, why));
  }
  const games::common::BigMember* index = games::common::FindBigMember(members, "data/worlds/bam.sdb");
  const games::common::BigMember* stream = games::common::FindBigMember(members, "data/worlds/bam.ssb");
  if (!index || !stream) return fail("the world archive has no index or no stream");
  streamStart_ = stream->offset;
  streamEnd_ = u64{stream->offset} + stream->size;

  std::vector<u8> bytes(index->size);
  if (!file_.ReadAt(index->offset, bytes.data(), bytes.size())) return fail("the world's index can't be read");
  const Bytes d(bytes);
  const size_t sectionCount = d.U32(8), areaCount = d.U32(12), chunkCount = d.U32(16);
  if (sectionCount > d.Size() / kSectionBytes || areaCount > d.Size() / kAreaBytes || chunkCount > d.Size() / kChunkBytes) {
    return fail("the world's index is damaged");
  }
  const size_t chunksAt = ((kIndexHeader + sectionCount * kSectionBytes + 15) & ~size_t{15}) + areaCount * kAreaBytes;
  if (!d.Has(chunksAt, chunkCount * kChunkBytes)) return fail("the world's index is cut short");
  names_.clear();
  sections_.clear();
  chunks_.clear();
  for (size_t i = 0; i < sectionCount; ++i) {
    const size_t at = kIndexHeader + i * kSectionBytes;
    std::string name;
    for (size_t k = 0; k < 16 && d.U8(at + k) != 0; ++k) name.push_back(static_cast<char>(d.U8(at + k)));
    const u32 count = d.U32(at + 20), last = d.U32(at + 24);
    if (last >= chunkCount || count > last + 1) return fail(std::format("section {} has no chunks", name));
    names_.push_back(std::move(name));
    sections_.push_back({last + 1 - count, count});
  }
  for (size_t i = 0; i < chunkCount; ++i) {
    const size_t at = chunksAt + i * kChunkBytes;
    chunks_.push_back({d.U16(at), u64{d.U24(at + 5)} * kChunkAlign});
  }
  return true;
}

bool WorldFile::ReadSection(std::string_view name, std::vector<WorldResource>& out, std::string* error) {
  const auto fail = [&](const char* why) {
    if (error) *error = std::format("section {} {}", name, why);
    return false;
  };
  const auto found = std::find(names_.begin(), names_.end(), name);
  if (found == names_.end()) return fail("isn't in the world");
  const Section& section = sections_[static_cast<size_t>(found - names_.begin())];
  std::vector<u8> packed, piece, chunk;
  for (u32 c = section.firstChunk; c < section.firstChunk + section.chunkCount; ++c) {
    // A chunk is a run of RefPack blocks, each after a four-letter tag and its size; the last is tagged "CEND".
    chunk.clear();
    u64 at = streamStart_ + chunks_[c].offset;
    for (bool last = false; !last;) {
      u8 header[8];
      if (at + sizeof(header) > streamEnd_ || !file_.ReadAt(at, header, sizeof(header))) return fail("is cut short");
      const u32 size = Bytes(header).U32(4);
      if (size <= sizeof(header) || size > kMaxPackedBlock || at + size > streamEnd_) return fail("has a damaged chunk");
      packed.resize(size - sizeof(header));
      if (!file_.ReadAt(at + sizeof(header), packed.data(), packed.size())) return fail("can't be read");
      if (!games::common::RefPackDecompress(packed, piece)) return fail("can't be unpacked");
      chunk.insert(chunk.end(), piece.begin(), piece.end());
      last = (header[0] | 0x20) == 'c' && (header[1] | 0x20) == 'e' && (header[2] | 0x20) == 'n' && (header[3] | 0x20) == 'd';
      at += size;
    }
    const Bytes d(chunk);
    size_t pos = 0;
    for (u32 r = 0; r < chunks_[c].resources; ++r) {
      const size_t size = d.U24(pos + 1);
      if (!d.Has(pos, 8) || !d.Has(pos + 8, size)) return fail("has a damaged resource");
      const std::span<const u8> data = d.From(pos + 8).first(size);
      out.push_back({static_cast<WorldResourceType>(d.U8(pos)), d.U32(pos + 4), {data.begin(), data.end()}});
      pos += 8 + size;
    }
  }
  return true;
}

}  // namespace ssx::online::ssx3
