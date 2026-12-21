#include "world_stream.h"

#include "bytes.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"

#include "common.h"
#include "outside.h"
#include "core/arena.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <format>

namespace ssx::online::ssx3 {
namespace {

// The one open world, which the game's file calls read. They carry no handle of ours, so it has to be kept here.
WorldStream* gOpen = nullptr;

constexpr size_t kMostTable = 1 << 20;     // of the archive's member list
constexpr size_t kMostBlock = 0x20000;     // packed, of a block of the stream: unpacked, the game has room for 0x14000
constexpr size_t kMostSections = 64;       // the game keeps the state of this many (world/worldview.h)
constexpr size_t kHeaderBytes = 0x50, kSectionBytes = 0x58, kNodeBytes = 0x60, kHullBytes = 0x44;
constexpr u32 kTypes = 28;                 // of resources (eBxStreamDataType)

std::string Member(std::string_view name) {
  if (!name.empty() && name[0] == '|') name.remove_prefix(1);
  return std::string(name);
}

// Whether the index holds together the way cWorldCache::init and cWorldView::init read it, which go by its counts and
// links without looking: every section's root, every node's links and hull are within it.
bool IndexHolds(std::span<const u8> bytes, u64 streamSize, std::string* why) {
  const auto fail = [&](std::string text) {
    if (why) *why = std::move(text);
    return false;
  };
  const Bytes d(bytes);
  if (!d.Has(0, kHeaderBytes)) return fail("the index is cut short");
  const u32 sections = d.U32(8), nodes = d.U32(12), hulls = d.U32(16);
  if (sections == 0 || sections > kMostSections) return fail(std::format("the index has {} sections", sections));
  const size_t nodesAt = (kHeaderBytes + size_t{sections} * kSectionBytes + 15) & ~size_t{15};
  if (nodes == 0 || nodes > bytes.size() / kNodeBytes || hulls > bytes.size() / kHullBytes) return fail("the index's tree is damaged");
  const size_t hullsAt = nodesAt + size_t{nodes} * kNodeBytes;
  if (!d.Has(hullsAt, size_t{hulls} * kHullBytes)) return fail("the index's tree is cut short");
  for (u32 i = 0; i < sections; ++i) {
    const size_t at = kHeaderBytes + size_t{i} * kSectionBytes;
    if (d.U32(at + 0x1C) >= nodes) return fail(std::format("section {} has no tree", i));
  }
  for (u32 i = 0; i < nodes; ++i) {
    const size_t at = nodesAt + size_t{i} * kNodeBytes;
    const i32 front = static_cast<i32>(d.U32(at + 0x50)), back = static_cast<i32>(d.U32(at + 0x54)), hull = static_cast<i32>(d.U32(at + 0x58));
    if (front >= static_cast<i32>(nodes) || back >= static_cast<i32>(nodes) || hull >= static_cast<i32>(hulls)) return fail(std::format("node {} of the tree is damaged", i));
  }
  for (u32 i = 0; i < hulls; ++i) {
    const size_t at = hullsAt + size_t{i} * kHullBytes;
    if (d.U32(at + 4) >= streamSize) return fail(std::format("hull {} is past the end of the stream", i));
  }
  return true;
}

}  // namespace

WorldStream::~WorldStream() {
  for (auto& [handle, later] : later_) game::port::arena_free(later.data);
  if (gOpen == this) gOpen = nullptr;
}

bool WorldStream::Open(const std::string& bigPath, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  if (gOpen && gOpen != this) return fail("another world is open");
  if (!file_.Open(bigPath)) return fail(std::format("{} can't be opened", bigPath));
  // DATA/WORLDS/BAM.BIG is three folders down from the install's files.
  filesDir_ = bigPath;
  for (int up = 0; up < 3; ++up) filesDir_ = filesDir_.substr(0, filesDir_.find_last_of("/\\") == std::string::npos ? 0 : filesDir_.find_last_of("/\\"));
  u8 head[16];
  if (file_.Size() < sizeof(head) || !file_.ReadAt(0, head, sizeof(head))) return fail(std::format("{} is cut short", bigPath));
  const size_t tableBytes = std::min<size_t>({static_cast<size_t>(head[12]) << 24 | head[13] << 16 | head[14] << 8 | head[15], kMostTable, static_cast<size_t>(file_.Size())});
  std::vector<u8> table(std::max(tableBytes, sizeof(head)));
  std::string why;
  if (!file_.ReadAt(0, table.data(), table.size()) || !games::common::ReadBigArchive(table, members_, &why, file_.Size())) {
    return fail(std::format("{} isn't a world archive: {}", bigPath, why));
  }
  const games::common::BigMember* index = Find("data/worlds/bam.sdb");
  const games::common::BigMember* stream = Find("data/worlds/bam.ssb");
  if (!index || !stream) return fail("the world archive has no index or no stream");
  std::vector<u8> bytes;
  if (!Read(*index, bytes)) return fail("the world's index can't be read");
  if (!IndexHolds(bytes, stream->size, &why)) return fail(why);
  open_ = true;
  gOpen = this;
  return true;
}

const games::common::BigMember* WorldStream::Find(std::string_view name) const { return games::common::FindBigMember(members_, Member(name)); }

bool WorldStream::Read(const games::common::BigMember& member, std::vector<u8>& out) {
  out.resize(member.size);
  return u64{member.offset} + member.size <= file_.Size() && file_.ReadAt(member.offset, out.data(), out.size());
}

bool WorldStream::ReadLoose(std::string_view name, std::vector<u8>& out) const {
  constexpr size_t kMostLoose = size_t{16} << 20;  // the largest of the game's texture files is a few hundred KB
  std::string path = filesDir_;
  for (const char c : name) {
    if (c == '.' && path.ends_with('.')) return false;  // nothing outside the install
    path += c == '\\' ? '/' : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  }
  if (path.size() == filesDir_.size() || path[filesDir_.size()] != '/') path.insert(filesDir_.size(), "/");
  platform::FileReader file;
  if (!file.Open(path) || file.Size() == 0 || file.Size() > kMostLoose) return false;
  out.resize(static_cast<size_t>(file.Size()));
  return file.ReadAt(0, out.data(), out.size());
}

char* WorldStream::Load(std::string_view name, bool unpack) {
  const games::common::BigMember* member = Find(name);
  std::vector<u8> bytes, unpacked;
  if (member ? !Read(*member, bytes) : !ReadLoose(name, bytes)) {
    log::Warn("SSX Online: the world has no {}", name);
    return nullptr;
  }
  if (name.ends_with(".ssh") || name.ends_with(".SSH")) {
    std::vector<games::common::ShapeImage> shapes;
    std::string why;
    if (!games::common::ReadShapeFile(bytes, shapes, &why)) {
      log::Warn("SSX Online: {} isn't a shape file the game can read: {}", name, why);
      return nullptr;
    }
  }
  if (unpack && games::common::IsRefPack(bytes)) {
    if (!games::common::RefPackDecompress(bytes, unpacked)) return nullptr;
    bytes.swap(unpacked);
  }
  // In the game's arena, as its 32-bit references into what it loads need, with room after it that is zero.
  char* data = static_cast<char*>(game::port::arena_alloc(bytes.size() + 16));
  if (!data) return nullptr;
  std::memcpy(data, bytes.data(), bytes.size());
  std::memset(data + bytes.size(), 0, 16);
  return data;
}

int WorldStream::Queue(std::string_view name, u32 offset, u32 endTag) {
  const games::common::BigMember* member = Find(name);
  if (!member || offset >= member->size) return 0;
  at_ = u64{member->offset} + offset;
  end_ = u64{member->offset} + member->size;
  endTag_ = endTag;
  streaming_ = true;
  ended_ = false;
  return 1;
}

u8* WorldStream::Next() {
  if (!streaming_ || ended_) return nullptr;
  // A block is a four-letter tag and its size (little-endian, with these eight bytes), then what is packed. The last of a
  // run has the tag it was asked for.
  u8 head[8];
  if (at_ + sizeof(head) > end_ || !file_.ReadAt(at_, head, sizeof(head))) {
    ended_ = true;
    return nullptr;
  }
  const u32 size = Bytes(head).U32(4);
  if (size <= sizeof(head) || size > kMostBlock || at_ + size > end_) {
    log::Warn("SSX Online: the world's stream is damaged at {}", at_);
    ended_ = true;
    return nullptr;
  }
  block_.resize(size);
  if (!file_.ReadAt(at_, block_.data(), size)) {
    ended_ = true;
    return nullptr;
  }
  at_ += size;
  u32 tag;
  std::memcpy(&tag, head, sizeof(tag));
  if (tag == endTag_) ended_ = true;
  return block_.data();
}

int WorldStream::LoadLater(std::string_view name) {
  const games::common::BigMember* member = Find(name);
  std::vector<u8> bytes;
  if (!member || !Read(*member, bytes)) return 0;
  char* data = static_cast<char*>(game::port::arena_alloc(bytes.size() + 16));
  if (!data) return 0;
  std::memcpy(data, bytes.data(), bytes.size());
  std::memset(data + bytes.size(), 0, 16);
  const int handle = nextHandle_++;
  later_[handle] = {data, static_cast<int>(bytes.size())};
  return handle;
}

bool WorldStream::Release(int handle, void** data, int* size) {
  const auto found = later_.find(handle);
  if (found == later_.end()) return false;
  *data = found->second.data;
  *size = found->second.size;
  later_.erase(found);
  return true;
}

}  // namespace ssx::online::ssx3

// ---- The game's calls (outside.h)

namespace ssx::online::ssx3::game {

char* FILE_load(const char* name, int) { return gOpen ? gOpen->Load(name, false) : nullptr; }
void* FILE_loadz(const char* name, int) { return gOpen ? gOpen->Load(name, true) : nullptr; }

int STREAM_overhead(int, int, int) { return 0; }
int STREAM_create(int, int, int, void*, int) { return 1; }
void STREAM_destroy(int) {
  if (gOpen) gOpen->Cancel();
}
int STREAM_queuefile(int, const char* fileName, int offset, int id) { return gOpen ? gOpen->Queue(fileName, static_cast<u32>(offset), static_cast<u32>(id)) : 0; }
void STREAM_cancelrequest(int, int) {
  if (gOpen) gOpen->Cancel();
}
unsigned char* STREAM_get(int) { return gOpen ? gOpen->Next() : nullptr; }
void STREAM_release(int, void*) {}
int STREAM_isendofstream(int) { return !gOpen || gOpen->Ended(); }

int ASYNCFILE_load(const char* name, int) { return gOpen ? gOpen->LoadLater(name) : 0; }
int ASYNCFILE_getstatus(int) { return 1; }  // what is asked for is there at once
int ASYNCFILE_release(int handle, void** address, int* size) {
  *address = nullptr;
  *size = 0;
  return gOpen && gOpen->Release(handle, address, size) ? 1 : 0;
}

int unpacksizez(const void* src) {
  const u8* d = static_cast<const u8*>(src);
  if (!games::common::IsRefPack(std::span(d, 5))) return 0;
  const size_t sizeBytes = (d[0] & 0x80) ? 4 : 3;
  size_t at = 2 + ((d[0] & 0x01) ? sizeBytes : 0), size = 0;
  for (size_t i = 0; i < sizeBytes; ++i) size = (size << 8) | d[at++];
  return static_cast<int>(size);
}

int onlineUnpack(const void* src, int srcSize, void* dst, int dstSize) {
  if (srcSize <= 0 || dstSize <= 0) return -1;
  std::vector<u8> out;
  if (!games::common::RefPackDecompress(std::span(static_cast<const u8*>(src), static_cast<size_t>(srcSize)), out)) return -1;
  if (out.size() > static_cast<size_t>(dstSize)) return -1;
  std::memcpy(dst, out.data(), out.size());
  return static_cast<int>(out.size());
}

}  // namespace ssx::online::ssx3::game
