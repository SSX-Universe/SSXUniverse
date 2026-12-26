#include "world_stream.h"

#include "bytes.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/platform/file.h"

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
  {
    std::lock_guard<std::mutex> guard(lock_);
    ends_ = true;
  }
  more_.notify_all();
  if (worker_.joinable()) worker_.join();
  if (gOpen == this) gOpen = nullptr;
}

bool WorldStream::Open(const std::string& bigPath, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  if (gOpen && gOpen != this) return fail("another world is open");
  std::string why;
  if (!archive_.Open(bigPath, &why)) return fail(std::format("{} can't be opened: {}", bigPath, why));
  // DATA/WORLDS/BAM.BIG is three folders down from the install's files.
  filesDir_ = bigPath;
  for (int up = 0; up < 3; ++up) filesDir_ = filesDir_.substr(0, filesDir_.find_last_of("/\\") == std::string::npos ? 0 : filesDir_.find_last_of("/\\"));
  const games::common::EaArchive::File* index = Find("data/worlds/bam.sdb");
  const games::common::EaArchive::File* stream = Find("data/worlds/bam.ssb");
  if (!index || !stream) return fail("the world archive has no index or no stream");
  std::vector<u8> bytes;
  if (!archive_.Read(*index, bytes)) return fail("the world's index can't be read");
  if (!IndexHolds(bytes, stream->size, &why)) return fail(why);
  if (held_ && held_->size() != stream->size) held_ = nullptr;  // another world's
  open_ = true;
  gOpen = this;
  if (!worker_.joinable()) worker_ = std::thread([this] { Work(); });
  return true;
}

const games::common::EaArchive::File* WorldStream::Find(std::string_view name) const { return archive_.Find(Member(name)); }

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
  const games::common::EaArchive::File* member = Find(name);
  std::vector<u8> bytes, unpacked;
  const auto read = [&] {
    std::lock_guard<std::mutex> guard(reading_);
    return archive_.Read(*member, bytes);
  };
  if (member ? !read() : !ReadLoose(name, bytes)) {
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
  const games::common::EaArchive::File* member = Find(name);
  if (!member || offset >= member->size) return 0;
  {
    std::lock_guard<std::mutex> guard(lock_);
    ++request_;
    streamed_ = member;
    at_ = offset;
    endTag_ = endTag;
    streaming_ = true, readAll_ = false;
    blocks_.clear();
  }
  more_.notify_all();
  return 1;
}

void WorldStream::Cancel() {
  std::lock_guard<std::mutex> guard(lock_);
  ++request_;
  streaming_ = false;
  blocks_.clear();
}

u8* WorldStream::Next() {
  {
    std::unique_lock<std::mutex> guard(lock_);
    if (hurry_) done_.wait(guard, [&] { return !streaming_ || readAll_ || !blocks_.empty(); });
    if (!streaming_ || blocks_.empty()) return nullptr;
    block_ = std::move(blocks_.front());
    blocks_.pop_front();
  }
  more_.notify_all();
  return block_.data();
}

bool WorldStream::Ended() {
  std::lock_guard<std::mutex> guard(lock_);
  return !streaming_ || (readAll_ && blocks_.empty());
}

// The block at `at` of the stream, which it goes past. False if there is none that is whole.
bool WorldStream::ReadBlock(const games::common::EaArchive::File& stream, u32 endTag, std::vector<u8>& block, u64& at, bool& last) {
  std::lock_guard<std::mutex> guard(reading_);
  const bool held = held_ && &stream == Find("data/worlds/bam.ssb");
  const auto read = [&](u64 from, void* to, size_t size) {
    if (!held) return archive_.ReadAt(stream, from, to, size);
    std::memcpy(to, held_->data() + from, size);  // within the stream, as is asked before
    return true;
  };
  // A block is a four-letter tag and its size (little-endian, with these eight bytes), then what is packed. The last of a
  // run has the tag it was asked for.
  u8 head[8];
  if (at + sizeof(head) > stream.size || !read(at, head, sizeof(head))) return false;
  const u32 size = Bytes(head).U32(4);
  if (size <= sizeof(head) || size > kMostBlock || at + size > stream.size) {
    log::Warn("SSX Online: the world's stream is damaged at {}", at);
    return false;
  }
  block.resize(size);
  if (!read(at, block.data(), size)) return false;
  at += size;
  u32 tag;
  std::memcpy(&tag, head, sizeof(tag));
  last = tag == endTag;
  return true;
}

void WorldStream::Work() {
  std::unique_lock<std::mutex> guard(lock_);
  while (true) {
    const auto streams = [&] { return streaming_ && !readAll_ && blocks_.size() < kAhead; };
    more_.wait(guard, [&] { return ends_ || !asked_.empty() || streams(); });
    if (ends_) return;
    if (!asked_.empty()) {
      const int handle = asked_.front();
      asked_.pop_front();
      const games::common::EaArchive::File* const file = later_[handle].file;
      guard.unlock();
      std::vector<u8> bytes;
      bool good = false;
      {
        std::lock_guard<std::mutex> reading(reading_);
        good = archive_.Read(*file, bytes);
      }
      guard.lock();
      Later& later = later_[handle];
      if (good) later.bytes = std::move(bytes);
      later.ready = true;
    } else {
      const u64 request = request_;
      const games::common::EaArchive::File& stream = *streamed_;
      const u32 endTag = endTag_;
      u64 at = at_;
      guard.unlock();
      std::vector<u8> block;
      bool last = false;
      const bool good = ReadBlock(stream, endTag, block, at, last);
      guard.lock();
      if (request != request_) continue;
      at_ = at;
      if (good) blocks_.push_back(std::move(block));
      readAll_ = !good || last;
    }
    done_.notify_all();
  }
}

int WorldStream::LoadLater(std::string_view name) {
  const games::common::EaArchive::File* member = Find(name);
  if (!member) return 0;
  int handle = 0;
  {
    std::lock_guard<std::mutex> guard(lock_);
    handle = nextHandle_++;
    later_[handle].file = member;
    asked_.push_back(handle);
  }
  more_.notify_all();
  return handle;
}

bool WorldStream::Ready(int handle) {
  std::unique_lock<std::mutex> guard(lock_);
  const auto found = later_.find(handle);
  if (found == later_.end()) return true;
  if (hurry_) done_.wait(guard, [&] { return found->second.ready; });
  return found->second.ready;
}

bool WorldStream::Release(int handle, void** data, int* size) {
  std::unique_lock<std::mutex> guard(lock_);
  const auto found = later_.find(handle);
  if (found == later_.end()) return false;
  done_.wait(guard, [&] { return found->second.ready; });
  const std::vector<u8> bytes = std::move(found->second.bytes);
  later_.erase(found);
  guard.unlock();
  // In the game's arena, as its 32-bit references into what it loads need, with room after it that is zero.
  char* const to = bytes.empty() ? nullptr : static_cast<char*>(game::port::arena_alloc(bytes.size() + 16));
  if (!to) return false;
  std::memcpy(to, bytes.data(), bytes.size());
  std::memset(to + bytes.size(), 0, 16);
  *data = to;
  *size = static_cast<int>(bytes.size());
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
int ASYNCFILE_getstatus(int handle) { return !gOpen || gOpen->Ready(handle) ? 1 : 0; }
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
