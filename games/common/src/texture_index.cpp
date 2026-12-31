#include "ssx/games/common/texture_index.h"

#include "ssx/core/log.h"
#include "ssx/core/packed_image.h"
#include "ssx/games/common/ea_archive.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/platform/file_part.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/png.h"
#include "ssx/vfs/file_set.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <future>
#include <mutex>
#include <set>
#include <tuple>
#include <unordered_map>

namespace ssx::games::common {
namespace {

constexpr u32 kVersion = 1;                     // goes up when what is kept changes
constexpr int kNear = 40;                       // how far apart colours may be, all three channels together
constexpr u64 kMostCache = 256 * 1024 * 1024;

std::string Lower(std::string s) {
  for (char& c : s) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  return s;
}

std::array<u8, 3> Middle(const Image& image) {
  u64 sum[3] = {}, count = std::max<u64>(image.rgba.size() / 4, 1);
  for (size_t i = 0; i + 3 < image.rgba.size(); i += 4) {
    for (size_t c = 0; c < 3; ++c) sum[c] += image.rgba[i + c];
  }
  return {static_cast<u8>(sum[0] / count), static_cast<u8>(sum[1] / count), static_cast<u8>(sum[2] / count)};
}

// Of a pack's picture: a DDS file's smallest level says it.
bool Middle(platform::PartReader& file, const std::string& place, std::array<u8, 3>& out) {
  if (!file.Open(place)) return false;
  std::vector<u8> bytes(static_cast<size_t>(std::min<u64>(file.Size(), kPackedHeader)));
  if (bytes.empty() || !file.ReadAt(0, bytes.data(), bytes.size())) return false;
  Image image;
  if (PackedInfo info; ReadPackedInfo(bytes, file.Size(), info)) {
    const u32 last = info.levels - 1;
    bytes.resize(static_cast<size_t>(PackedBytes(info.width >> last, info.height >> last)));
    if (!file.ReadAt(PackedOffset(info, last), bytes.data(), bytes.size())) return false;
    UnpackImage(bytes, info.width >> last, info.height >> last, image);
  } else {
    bytes.resize(static_cast<size_t>(file.Size()));
    if (!file.ReadAt(0, bytes.data(), bytes.size()) || !platform::DecodePng(bytes, 4096, image)) return false;
  }
  out = Middle(image);
  return true;
}

constexpr u32 kLongestSide = 4096;

class Writer {
public:
  std::string bytes;
  void Number(u64 v, int size) {
    for (int i = 0; i < size; ++i) bytes += static_cast<char>(v >> (8 * i));
  }
  void Text(const std::string& s) { Number(s.size(), 2), bytes += s; }
};
class Reader {
public:
  explicit Reader(std::span<const u8> d) : d_(d) {}
  bool good = true;
  u64 Number(size_t size) {
    if (size > d_.size() - at_) return good = false, 0;
    u64 v = 0;
    for (size_t i = 0; i < size; ++i) v |= u64{d_[at_++]} << (8 * i);
    return v;
  }
  std::string Text() {
    const size_t size = static_cast<size_t>(Number(2));
    if (size > d_.size() - at_) return good = false, std::string();
    at_ += size;
    return {reinterpret_cast<const char*>(d_.data()) + at_ - size, size};
  }

private:
  std::span<const u8> d_;
  size_t at_ = 0;
};

bool ReadCache(const std::string& path, const std::string& stamp, std::vector<IndexedTexture>& out) {
  std::vector<u8> bytes;
  if (const auto there = platform::StampOf(path); !there || there->size > kMostCache || !platform::ReadFile(path, bytes)) return false;
  Reader r(bytes);
  if (r.Number(4) != kVersion || r.Text() != stamp) return false;
  const u64 count = r.Number(4);
  for (u64 i = 0; i < count && r.good; ++i) {
    IndexedTexture t{r.Text(), r.Text(), 0, 0, 0, 0, {}, {}};
    t.number = static_cast<u32>(r.Number(4)), t.width = static_cast<u32>(r.Number(2)), t.height = static_cast<u32>(r.Number(2)), t.key = r.Number(8);
    for (u8& c : t.colour) c = static_cast<u8>(r.Number(1));
    for (u64 n = r.Number(1); n > 0 && r.good; --n) {
      const u64 pixels = r.Number(8);
      t.names.push_back({pixels, r.Number(8)});
    }
    out.push_back(std::move(t));
  }
  return r.good || (out.clear(), false);
}

void WriteCache(const std::string& path, const std::string& stamp, const std::vector<IndexedTexture>& all) {
  Writer w;
  w.Number(kVersion, 4), w.Text(stamp), w.Number(all.size(), 4);
  for (const IndexedTexture& t : all) {
    w.Text(t.archive), w.Text(t.file), w.Number(t.number, 4), w.Number(t.width, 2), w.Number(t.height, 2), w.Number(t.key, 8);
    for (const u8 c : t.colour) w.Number(c, 1);
    w.Number(t.names.size(), 1);
    for (const TextureName& n : t.names) w.Number(n.pixels, 8), w.Number(n.palette, 8);
  }
  const std::string part = path + ".part";
  if (!platform::WriteFile(part, w.bytes) || !platform::RenamePath(part, path)) platform::RemovePath(part);
}

}  // namespace

u64 PictureKey(const Image& image, bool storedAlpha) {
  // With the size: two of one colour are only the same if they are as large. The alpha as it is once it is shown.
  std::vector<u8> bytes(image.rgba.size() + 8);
  std::memcpy(bytes.data(), image.rgba.data(), image.rgba.size());
  for (size_t i = 3; storedAlpha && i < image.rgba.size(); i += 4) bytes[i] = static_cast<u8>(std::min(255, bytes[i] * 2));
  const u32 size[2] = {image.width, image.height};
  std::memcpy(bytes.data() + image.rgba.size(), size, sizeof(size));
  return Xxh3(bytes);
}

std::vector<IndexedTexture> IndexTextures(const std::string& installFiles, const OtherTextures* others, const std::string& cache, const std::string& stamp, const std::atomic<bool>* stop) {
  std::vector<IndexedTexture> all;
  if (ReadCache(cache, stamp, all)) return all;
  const auto started = std::chrono::steady_clock::now();
  const auto stopped = [&] { return stop && *stop; };
  // Each file, or each of an archive's, is a job of its own.
  struct Job {
    std::string path;            // of the file, or of the archive
    std::string archive, file;   // as in IndexedTexture
    std::shared_ptr<const std::vector<u8>> bytes;  // of an old archive, read whole
    std::span<const u8> stored = {};
    bool big = false;
  };
  std::vector<Job> jobs;
  vfs::WalkFolder(installFiles, [&](const std::string& name, const platform::DirectoryEntry&) {
    const std::string low = Lower(name), path = platform::JoinPath(installFiles, name);
    if (low.ends_with(".ssh")) jobs.push_back({path, "", low, nullptr});
    if (low.ends_with(".big")) jobs.push_back({path, low, "", nullptr, {}, true});
  });
  std::mutex mutex;
  const auto add = [&](const std::string& archive, const std::string& file, u32 number, const RawShape& shape, std::vector<IndexedTexture>& to) {
    Image image;
    if (!DecodeRawShape(shape, image)) return;
    to.push_back({archive, file, number, shape.width, shape.height, PictureKey(image, true), TextureNames(shape), Middle(image)});
  };
  std::atomic<size_t> next{0};
  const auto shapes = [&](const std::string& archive, const std::string& file, std::span<const u8> bytes, std::vector<IndexedTexture>& to) {
    ReadRawShapes(bytes, [&](size_t number, const RawShape& shape) { add(archive, file, static_cast<u32>(number), shape, to); });
  };
  const auto work = [&] {
    std::vector<IndexedTexture> own;
    std::vector<u8> bytes;
    for (size_t i; !stopped() && (i = next++) < jobs.size();) {
      const Job& job = jobs[i];
      if (!job.big) {
        std::vector<u8> plain;
        if (!platform::ReadFile(job.path, bytes)) continue;
        if (IsRefPack(bytes) && RefPackDecompress(bytes, plain)) bytes = std::move(plain);
        shapes("", job.file, bytes, own);
        continue;
      }
      EaArchive archive;
      if (archive.Open(job.path)) {
        for (const EaArchive::File& f : archive.Files()) {
          if (stopped()) break;
          if (const std::string low = Lower(f.path); low.ends_with(".ssh") && archive.Read(f, bytes)) shapes(job.archive, low, bytes, own);
        }
        continue;
      }
      std::vector<BigMember> members;  // the older kind
      if (!platform::ReadFile(job.path, bytes) || !ReadC0fbArchive(bytes, members)) continue;
      for (const BigMember& m : members) {
        if (stopped()) break;
        const std::string low = Lower(m.path);
        if (!low.ends_with(".ssh")) continue;
        const std::span<const u8> stored = BigMemberData(bytes, m);
        std::vector<u8> plain;
        if (!IsRefPack(stored)) shapes(job.archive, low, stored, own);
        else if (RefPackDecompress(stored, plain)) shapes(job.archive, low, plain, own);
      }
    }
    const std::lock_guard lock(mutex);
    std::move(own.begin(), own.end(), std::back_inserter(all));
  };
  std::vector<std::future<void>> threads;
  if (others) {
    threads.push_back(std::async(std::launch::async, [&] {
      std::vector<IndexedTexture> own;
      others->read([&](u32 number, const RawShape& shape) {
        if (!stopped()) add("", others->file, number, shape, own);
      });
      const std::lock_guard lock(mutex);
      std::move(own.begin(), own.end(), std::back_inserter(all));
    }));
  }
  for (u32 i = 1; i < std::clamp(std::thread::hardware_concurrency() / 2, 1u, 8u); ++i) threads.push_back(std::async(std::launch::async, work));
  work();
  for (std::future<void>& t : threads) t.wait();
  if (stopped()) return {};
  std::sort(all.begin(), all.end(), [](const IndexedTexture& a, const IndexedTexture& b) { return std::tie(a.archive, a.file, a.number) < std::tie(b.archive, b.file, b.number); });
  log::Info("Mods: {} textures of the game listed in {:.1f} s", all.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
  WriteCache(cache, stamp, all);
  return all;
}

bool ReadPictureFacts(std::span<const u8> file, PictureFacts& out) {
  Image image;
  PackedInfo info;
  if (ReadPackedInfo(file.first(std::min(file.size(), kPackedHeader)), file.size(), info)) {
    const u32 last = info.levels - 1, width = info.width >> last, height = info.height >> last;
    UnpackImage(file.subspan(static_cast<size_t>(PackedOffset(info, last)), static_cast<size_t>(PackedBytes(width, height))), width, height, image);
    out = {info.width, info.height, Middle(image)};
  } else {
    if (!platform::DecodePng(file, kLongestSide, image) || image.Empty()) return false;
    out = {image.width, image.height, Middle(image)};
  }
  return std::max(out.width, out.height) <= kLongestSide;
}

std::vector<ReplacedTexture> MatchReplacements(const std::vector<IndexedTexture>& textures, const std::vector<Replacement>& pack, const std::atomic<bool>* stop) {
  std::unordered_map<u64, std::vector<size_t>> byPixels;
  for (size_t i = 0; i < pack.size(); ++i) byPixels[pack[i].name.name.pixels].push_back(i);
  std::unordered_map<size_t, std::array<u8, 3>> colours;  // of those that were asked for
  std::vector<ReplacedTexture> out;
  platform::PartReader file;
  const auto near = [&](const ReplacementName& its, const TextureName& name, const IndexedTexture& own) { return (its.name.palette == 0) == (name.palette == 0) && its.width == own.width && its.height == own.height; };
  // Those whose colours are needed, as they lie in the pack: a disk is slow to go to and fro.
  std::set<size_t> asked;
  for (const IndexedTexture& own : textures) {
    std::vector<size_t> its;
    const bool same = std::any_of(own.names.begin(), own.names.end(), [&](const TextureName& name) {
      const auto found = byPixels.find(name.pixels);
      if (found == byPixels.end()) return false;
      for (const size_t p : found->second) {
        if (pack[p].name.name.palette == name.palette) return true;
        if (near(pack[p].name, name, own)) its.push_back(p);
      }
      return false;
    });
    if (!same) asked.insert(its.begin(), its.end());
  }
  for (const size_t p : asked) {
    if (stop && *stop) return {};
    if (pack[p].facts.width > 0) colours.emplace(p, pack[p].facts.colour);
    else if (std::array<u8, 3> middle{}; Middle(file, pack[p].place, middle)) colours.emplace(p, middle);
  }
  for (size_t t = 0; t < textures.size(); ++t) {
    const IndexedTexture& own = textures[t];
    size_t best = pack.size();
    int apart = kNear + 1;
    for (const TextureName& name : own.names) {
      const auto found = byPixels.find(name.pixels);
      if (found == byPixels.end()) continue;
      for (const size_t p : found->second) {
        const ReplacementName& its = pack[p].name;
        if (its.name.palette == name.palette) best = p, apart = -1;  // the last of the same, as mods go
        if (apart < 0 || !near(its, name, own)) continue;
        const auto colour = colours.find(p);
        if (colour == colours.end()) continue;  // read above unless one of its names is the same, or it can't be
        int far = 0;
        for (size_t c = 0; c < 3; ++c) far += std::abs(int{colour->second[c]} - int{own.colour[c]});
        if (far < apart) best = p, apart = far;
      }
    }
    if (best < pack.size()) out.push_back({t, best});
  }
  return out;
}

}  // namespace ssx::games::common
