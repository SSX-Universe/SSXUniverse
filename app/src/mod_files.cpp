#include "mod_files.h"

#include "piece_icon.h"
#include "screenshot.h"
#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/core/packed_image.h"
#include "ssx/games/common/ea_archive.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/loc.h"
#include "ssx/games/common/manager_mod.h"
#include "ssx/games/common/mod_overlay.h"
#include "ssx/games/common/shown_pictures.h"
#include "ssx/games/common/texture_index.h"
#include "ssx/games/common/texture_pack.h"
#include "ssx/games/ssx/events.h"
#include "ssx/games/ssx/textures.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/games/ssx3/textures.h"
#include "ssx/games/tricky/events.h"
#include "ssx/games/tricky/hub_mod.h"
#include "ssx/games/tricky/levels.h"
#include "ssx/games/tricky/textures.h"
#include "ssx/install/console_disc.h"
#include "ssx/online/course_build.h"
#include "ssx/online/ssx3/content.h"
#include "ssx/platform/file_part.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/png.h"
#include "ssx/vfs/file_set.h"
#include "ssx/vfs/zip_reader.h"
#include "ssx/vfs/zip_writer.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <thread>

namespace ssx::app {
namespace {

// More than any game has: past it a zip is only there to fill the disk.
constexpr u64 kMostUnpacked = u64{16} << 30;
constexpr u64 kMostFile = u64{1} << 30;  // each is unpacked in memory
constexpr u64 kMostPicture = 32 * 1024 * 1024;

std::string Lower(std::string s) {
  for (char& c : s) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  return s;
}

u64 Hash(std::string_view text) {  // FNV-1a
  u64 h = 14695981039346656037ull;
  for (const char c : text) h = (h ^ static_cast<u8>(c)) * 1099511628211ull;
  return h;
}

// What the riders of a game wear, for the outfits that mods bring; no riders for one that has none of those yet.
games::common::OutfitRules OutfitRulesOf(const std::string& gameId) {
  games::common::OutfitRules rules{{}, "data/char/texps2.big", {{"Suit", "suit", true}, {"Boots", "boot", true}, {"Head", "head"}, {"Headwear", "helm"}}, {}, {}};
  if (gameId == "tricky" || gameId == "ssx") rules.boardTypes = {"BX", "Freestyle", "Alpine"};
  if (gameId == "tricky") {
    for (const auto& c : games::tricky::EventCharacters()) {
      if (!c.cheat) rules.characters.push_back({c.artKey, c.name});
    }
    rules.board = "eddie1_bord";
  } else if (gameId == "ssx") {
    for (const auto& c : games::ssx::EventCharacters()) {
      if (c.id < games::ssx::kOwnRiders) rules.characters.push_back({c.artKey, c.name});
    }
    rules.textures.push_back({"Face", "face"});
    rules.textures.push_back({"Hair", "hair"});
    rules.board = "hiro1_bord";
  } else if (gameId == "ssx3") {
    for (const auto& c : games::ssx3::EventCharacters()) {
      if (c.id < games::ssx3::kOwnRiders) rules.characters.push_back({c.artKey, c.name});
    }
    rules.pieces = true;
    rules.textures = {{"Piece", "piece"}};
    for (const online::BoardType& type : online::ssx3::MakeOnlineContent({})->BoardTypes()) rules.boardTypes.push_back(type.name);
  }
  return rules;
}

// The middle of a mod's picture, cut to that shape so that a game can show it on a place of its own; false if it can't be read.
bool WriteCut(const std::string& path, std::span<const u8> png, float widthToHeight) {
  Image from;
  if (!platform::DecodePng(png, 4096, from) || from.Empty()) return false;
  const u32 width = std::clamp(static_cast<u32>(static_cast<float>(from.height) * widthToHeight), 1u, from.width);
  const u32 height = std::clamp(static_cast<u32>(static_cast<float>(from.width) / widthToHeight), 1u, from.height);
  const u32 left = (from.width - width) / 2, top = (from.height - height) / 2;
  rhi::ImageData cut{width, height, Crop(from, left, top, width, height).rgba};
  // What can be seen through is black there, as nothing is behind it.
  for (size_t i = 0; i < cut.rgba.size(); i += 4) {
    for (size_t c = 0; c < 3; ++c) cut.rgba[i + c] = static_cast<u8>(cut.rgba[i + c] * cut.rgba[i + 3] / 255);
    cut.rgba[i + 3] = 255;
  }
  return WritePng(path, cut);
}

// The whole of a mod's icon, with nothing around it where its shape is another. What can be seen through stays so.
bool WriteWhole(const std::string& path, std::span<const u8> png, float widthToHeight) {
  Image from;
  if (!platform::DecodePng(png, 4096, from) || from.Empty()) return false;
  const u32 width = std::max(from.width, static_cast<u32>(static_cast<float>(from.height) * widthToHeight));
  const u32 height = std::max(from.height, static_cast<u32>(static_cast<float>(from.width) / widthToHeight));
  if (width > 4096 || height > 4096) return false;
  rhi::ImageData whole{width, height, std::vector<u8>(size_t{width} * height * 4)};
  const size_t left = (width - from.width) / 2, top = (height - from.height) / 2;
  for (size_t y = 0; y < from.height; ++y) std::copy_n(from.rgba.data() + y * from.width * 4, size_t{from.width} * 4, whole.rgba.data() + ((top + y) * width + left) * 4);
  return WritePng(path, whole);
}

// A folder of that name in another, whatever case it is in.
std::string FolderIn(const std::string& path, const std::string& name) {
  for (const platform::DirectoryEntry& e : platform::ListDirectory(path)) {
    if (e.isDirectory && Lower(e.name) == name) return platform::JoinPath(path, e.name);
  }
  return platform::JoinPath(path, name);
}

games::common::TextureWhite WhiteOf(const std::string& gameId) {
  return gameId == "tricky" ? games::tricky::TextureWhite : gameId == "ssx" ? games::ssx::TextureWhite : gameId == "ssx3" ? games::ssx3::TextureWhite : nullptr;
}

// A picture's colours from one white to another.
void Rescale(std::vector<u8>& rgba, int from, int to) {
  for (size_t i = 0; i < rgba.size(); ++i) {
    if (i % 4 != 3) rgba[i] = static_cast<u8>(std::min((rgba[i] * to + from / 2) / from, 255));
  }
}

// The same PNG with white as a game has it.
bool ReadPlace(const std::string& place, std::vector<u8>& out) {
  platform::PartReader file;
  if (!file.Open(place) || file.Size() > kMostFile) return false;
  out.resize(static_cast<size_t>(file.Size()));
  return out.empty() || file.ReadAt(0, out.data(), out.size());
}

bool WriteAs(const std::string& path, const std::string& from, int white) {
  std::vector<u8> bytes;
  Image image;
  if (!ReadPlace(from, bytes) || !platform::DecodePng(bytes, 4096, image) || image.Empty()) return false;
  Rescale(image.rgba, 255, white);
  return WritePng(path, {image.width, image.height, std::move(image.rgba)});
}

// The folder of a mod's outfits or boards. What is worn is painted over, mixed and sent to others at the game's own brightness, so for a
// mod with its pictures as people see them this is a copy at that one, made once in `cache`, with its name added to `keep`.
std::string WornFolder(const std::string& mod, const std::string& kind, const std::string& gameId, bool trueColours, const std::string& cache, std::set<std::string>& keep) {
  const std::string from = FolderIn(mod, kind);
  const games::common::TextureWhite whiteOf = WhiteOf(gameId);
  if (!trueColours || !whiteOf || !platform::IsDirectory(from)) return from;
  std::string is = gameId + from;
  std::vector<std::string> files;
  vfs::WalkFolder(from, [&](const std::string& name, const platform::DirectoryEntry& e) {
    is += std::format("\n{}/{}/{}", name, e.size, e.modifiedUnix);
    files.push_back(name);
  });
  const std::string folder = std::format("worn{:016x}", Hash(is)), to = platform::JoinPath(cache, folder);
  keep.insert(folder);
  if (platform::PathExists(to)) return to;
  const int white = whiteOf("data/char/worn.big", "worn.ssh");
  const std::string part = to + ".part";
  platform::RemovePath(part);
  for (const std::string& name : files) {
    const std::string low = Lower(name), file = platform::JoinPath(part, name);
    platform::CreateDirectories(file.substr(0, file.find_last_of("/\\")));
    const bool colours = low.ends_with(".png") && !low.ends_with("_b.png") && !low.ends_with("_g.png") && !low.ends_with("icon.png");
    if (colours && WriteAs(file, platform::JoinPath(from, name), white)) continue;
    std::vector<u8> bytes;
    if (platform::ReadFile(platform::JoinPath(from, name), bytes)) platform::WriteFile(file, {reinterpret_cast<const char*>(bytes.data()), bytes.size()});
  }
  return platform::RenamePath(part, to) ? to : from;
}

// Where the files of a mod's "files" are, which don't become files of their own: thousands of them take a slow disk minutes. Those
// that lie in the zip as they are stay there, and the others are unpacked into one file.
constexpr const char *kPlacesList = "files.txt", *kPlacesFile = "files.bin";
constexpr u64 kFarthest = 0x7FFFFFFF;  // the ports look for a piece of a file no farther in

std::vector<games::common::ModFiles::Placed> PlacedFiles(const std::string& zip, const std::string& folder) {
  std::vector<games::common::ModFiles::Placed> out;
  std::vector<u8> bytes;
  if (!platform::ReadFile(platform::JoinPath(folder, kPlacesList), bytes)) return out;
  const std::string text(bytes.begin(), bytes.end()), file = platform::JoinPath(folder, kPlacesFile);
  for (size_t at = 0, end; (end = text.find('\n', at)) != std::string::npos; at = end + 1) {
    const std::string line = text.substr(at, end - at);
    unsigned long long offset = 0, size = 0;
    int length = 0;
    if (std::sscanf(line.c_str(), "%*s %llu %llu %n", &offset, &size, &length) == 2 && length > 0) out.push_back({line.substr(static_cast<size_t>(length)), line.starts_with("zip ") ? zip : file, offset, size});
  }
  return out;
}

// Unpacks what a mod has for the games into a folder, whole or not at all.
bool UnpackMod(const std::string& path, const std::string& name, const std::string& to, std::string& error, const std::function<void(std::string)>& say, const std::atomic<bool>& stop) {
  say(std::format("Unpacking {}", name));
  vfs::ZipReader zip;
  std::string why;
  if (!zip.Open(path, why)) return error = std::format("{}: {}", name, why), false;
  const auto& entries = zip.Entries();
  // Beside its mod.json, which may be in one folder with everything else.
  std::string top;
  for (const auto& e : entries) {
    if (Lower(e.name).ends_with("/mod.json") && std::count(e.name.begin(), e.name.end(), '/') == 1) top = Lower(e.name.substr(0, e.name.find('/') + 1));
    if (Lower(e.name) == "mod.json") {
      top.clear();
      break;
    }
  }
  u64 whole = 0;
  for (const auto& e : entries) whole += e.size;
  if (whole > kMostUnpacked) return error = std::format("{} is too big: it has {} GB in it.", name, whole >> 30), false;

  const std::string part = to + ".part";
  platform::RemovePath(part);
  u64 done = 0;
  std::vector<u8> bytes;
  std::string places;
  platform::FileWriter together;
  u64 togetherSize = 0;
  const auto failed = [&](std::string what) {
    together.Close();
    platform::RemovePath(part);
    error = std::move(what);
    return false;
  };
  const std::string full = std::format("{} couldn't be unpacked. Is the disk full?", name);
  for (const auto& e : entries) {
    if (stop) break;
    done += e.size;
    if (launcher::IsModProgram(e.name) || !Lower(e.name).starts_with(top)) continue;
    std::string within = e.name.substr(top.size());
    const size_t slash = within.find('/');
    const std::string kind = slash == std::string::npos ? "" : Lower(within.substr(0, slash));
    if (kind != "files" && kind != "outfits" && kind != "boards" && kind != "levels" && kind != "replacements") continue;
    if (u64 at = 0; kind == "replacements" && zip.Place(e, at)) continue;  // read where it is (ReplacementsOf)
    within.replace(0, slash, kind);
    const auto placed = [&](const char* where, u64 at) { places += std::format("{} {} {} {}\n", where, at, e.size, within.substr(kind.size() + 1)); };
    const bool png = Lower(within).ends_with(".png");
    if (u64 at = 0; kind == "files" && zip.Place(e, at) && (png || at + e.size <= kFarthest)) {
      placed("zip", at);
      continue;
    }
    const std::string file = platform::JoinPath(part, within);
    if (!zip.Read(e, kMostFile, bytes)) return failed(std::format("{}: {} in it is damaged or too big.", name, e.name));
    if (whole > 0) say(std::format("Unpacking {} ({}%)", name, done * 100 / whole));
    if (kind == "files" && (png || togetherSize + bytes.size() <= kFarthest)) {
      if (togetherSize == 0 && !together.Open(platform::JoinPath(part, kPlacesFile))) return failed(full);
      if (!together.Write(bytes.data(), bytes.size())) return failed(full);
      placed("bin", togetherSize);
      togetherSize += bytes.size();
      continue;
    }
    if (!platform::CreateDirectories(file.substr(0, file.find_last_of("/\\"))) || !platform::WriteFile(file, {reinterpret_cast<const char*>(bytes.data()), bytes.size()}))
      return failed(full);
  }
  const bool closed = togetherSize == 0 || together.Close();
  if (stop) return platform::RemovePath(part), false;
  platform::CreateDirectories(part);  // one with no files at all
  if (!closed || (!places.empty() && !platform::WriteFile(platform::JoinPath(part, kPlacesList), places))) return failed(full);
  if (!platform::RenamePath(part, to) && !platform::PathExists(to)) return platform::RemovePath(part), error = std::format("{} couldn't be unpacked.", name), false;
  return true;
}

// A mod's pictures for textures by PCSX2's names: those in its zip that lie there as they are, and those in the folder that it is
// or was unpacked to.
std::vector<games::common::Replacement> ReplacementsOf(const std::string& zip, const std::string& folder) {
  std::vector<games::common::Replacement> out;
  const auto add = [&](const std::string& name, std::string place) {
    if (const auto its = games::common::ReadReplacementName(Lower(name.substr(name.rfind('/') + 1)))) out.push_back({*its, std::move(place), Lower(name).ends_with(".dds")});
  };
  vfs::WalkFolder(FolderIn(folder, "replacements"), [&](const std::string& name, const platform::DirectoryEntry&) { add(name, platform::JoinPath(FolderIn(folder, "replacements"), name)); });
  vfs::ZipReader from;
  std::string why;
  if (zip.empty() || !from.Open(zip, why)) return out;
  std::map<std::string, games::common::PictureFacts> facts;  // by the file's name
  for (const auto& e : from.Entries()) {
    std::vector<u8> bytes;
    const std::string low = Lower(e.name);
    if (low.substr(low.find('/') + 1) != games::common::kPictureList || !from.Read(e, 16 << 20, bytes)) continue;
    const std::string text(bytes.begin(), bytes.end());
    for (size_t at = 0, end; (end = text.find('\n', at)) != std::string::npos; at = end + 1) {
      const std::string line = text.substr(at, end - at);
      const size_t space = line.find(' ');
      unsigned width = 0, height = 0, r = 0, g = 0, b = 0;
      if (space == std::string::npos || std::sscanf(line.c_str() + space, "%u %u %u %u %u", &width, &height, &r, &g, &b) != 5 || width == 0 || height == 0 || std::max(width, height) > 4096 || std::max({r, g, b}) > 255) continue;
      facts[line.substr(0, space)] = {width, height, {static_cast<u8>(r), static_cast<u8>(g), static_cast<u8>(b)}};
    }
  }
  for (const auto& e : from.Entries()) {
    const std::string low = Lower(e.name);
    const size_t at = low.starts_with("replacements/") ? 0 : low.find("/replacements/");
    if (at == std::string::npos || low.find('/') < at) continue;  // it may all be in one folder
    const size_t had = out.size();
    if (u64 place = 0; from.Place(e, place)) add(e.name, platform::NameOfPart(zip, place, e.size));
    if (const auto its = facts.find(low.substr(low.rfind('/') + 1)); its != facts.end() && out.size() > had) out.back().facts = its->second;
  }
  return out;
}

// Packs large PNGs for the graphics card, each once, into `folder`, and says by which file each is then to be shown; those that
// wouldn't are left out, and shown as they are. What is there of others goes. Nothing if it was called off.
std::optional<std::map<std::string, std::string>> PackPngs(const std::set<std::string>& places, const std::string& folder, const std::function<void(std::string)>& say, const std::atomic<bool>& stop) {
  constexpr u32 kSolid = 128;  // on the PS2, for whose games the ports ask (set_mod_picture)
  std::map<std::string, std::string> packed;  // by place
  std::set<std::string> wanted;
  for (const std::string& place : places) {
    const auto stamp = platform::StampOf(place.substr(0, place.rfind('*')));
    if (!stamp) continue;
    const std::string name = std::format("{:016x}.dds", Hash(std::format("{}/{}/{}/1", place, stamp->size, stamp->time)));  // the last number goes up when the packing changes
    wanted.insert(name);
    packed[place] = platform::JoinPath(folder, name);
  }
  for (const platform::DirectoryEntry& e : platform::ListDirectory(folder)) {
    if (!wanted.contains(e.name)) platform::RemovePath(platform::JoinPath(folder, e.name));
  }
  std::vector<const std::pair<const std::string, std::string>*> missing;
  for (const auto& p : packed) {
    if (!platform::PathExists(p.second)) missing.push_back(&p);
  }
  if (!missing.empty() && platform::CreateDirectories(folder)) {
    const auto started = std::chrono::steady_clock::now();
    std::atomic<size_t> next{0}, done{0};
    const auto work = [&] {
      for (size_t i; !stop && (i = next++) < missing.size();) {
        std::vector<u8> png;
        Image image;
        if (ReadPlace(missing[i]->first, png) && platform::DecodePng(png, 4096, image)) {
          const std::vector<u8> bytes = PackImage(image, kSolid);
          const std::string part = missing[i]->second + ".part";
          if (bytes.empty() || !platform::WriteFile(part, {reinterpret_cast<const char*>(bytes.data()), bytes.size()}) || !platform::RenamePath(part, missing[i]->second)) platform::RemovePath(part);
        }
        say(std::format("Preparing pictures ({} of {})", ++done, missing.size()));
      }
    };
    // One of 4096 pixels a side takes some 150 MB while it is worked on.
    std::vector<std::future<void>> others;
    for (u32 i = 1; i < std::clamp(std::thread::hardware_concurrency() / 2, 1u, 8u); ++i) others.push_back(std::async(std::launch::async, work));
    work();
    for (std::future<void>& f : others) f.wait();
    if (stop) return std::nullopt;
    log::Info("Mods: {} pictures packed in {:.1f} s", missing.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
  }
  std::erase_if(packed, [](const auto& p) { return !platform::PathExists(p.second); });
  return packed;
}

constexpr u32 kLarge = 512 * 512;  // smaller PNGs are read at once and take little as they are

std::vector<games::common::IndexedTexture> TexturesOf(const std::string& gameId, const std::string& files, const std::string& cache, const std::atomic<bool>& stop) {
  const auto stamp = platform::StampOf(platform::JoinPath(files, "../install.cfg"));
  games::common::OtherTextures courses{"data/worlds/bam/textures.ssh", [&](const auto& with) { online::ssx3::StoredWorldTextures(files, with); }};
  return games::common::IndexTextures(files, gameId == "ssx3" ? &courses : nullptr, cache, std::format("{}/{}/{}", files, stamp ? stamp->size : 0, stamp ? stamp->time : 0), &stop);
}

// Which of a game's textures a pack's pictures are for.
struct PlacedPack {
  struct Texture {
    std::string archive, file;  // as in IndexedTexture
    u32 number = 0;
    u64 key = 0;
    std::string place;  // of the picture for it
    u32 width = 0, height = 0;  // of that, 0 if it can't be used
    bool dds = false;
  };
  std::vector<Texture> textures;
  size_t pictures = 0;  // that it has
  size_t Used() const {
    std::set<std::string_view> used;
    for (const Texture& t : textures) used.insert(t.place);
    return used.size();
  }
};

// Finds that out once: it takes looking into every picture of the pack, and is kept beside the list of the game's textures, by
// `base`, the game's own path in the cache, for as long as the zip and the install are the same.
PlacedPack PlacePack(const std::string& gameId, const std::string& files, const std::string& base, const std::string& zip, const std::string& folder, const std::atomic<bool>& stop) {
  // One at a time for each game: the launcher may be at it already, and what that finds is there right after.
  static std::mutex guard;
  static std::map<std::string, std::timed_mutex> each;
  std::timed_mutex* one = nullptr;
  {
    const std::lock_guard whole(guard);
    one = &each[gameId];
  }
  std::unique_lock lock(*one, std::defer_lock);
  while (!lock.try_lock_for(std::chrono::milliseconds(50))) {
    if (stop) return {};
  }
  const auto its = platform::StampOf(zip), install = platform::StampOf(platform::JoinPath(files, "../install.cfg"));
  const std::string ending = ".pack", list = std::format("{}.{:016x}{}", base, Hash(zip), ending);
  const std::string stamp = std::format("2/{}/{}/{}/{}/{}", its ? its->size : 0, its ? its->time : 0, files, install ? install->size : 0, install ? install->time : 0);
  PlacedPack out;
  std::vector<u8> bytes;
  if (!zip.empty() && its && platform::ReadFile(list, bytes)) {
    // The zip, the stamp, how many pictures it has, and then a line for each texture; '|' can't be in a file's name.
    const std::string text(bytes.begin(), bytes.end());
    std::vector<std::string_view> lines;
    for (size_t at = 0, end; (end = text.find('\n', at)) != std::string::npos; at = end + 1) lines.push_back(std::string_view(text).substr(at, end - at));
    if (lines.size() >= 4 && lines[0] == zip && lines[1] == stamp && lines.back() == "end") {
      out.pictures = std::strtoull(std::string(lines[2]).c_str(), nullptr, 10);
      bool good = true;
      for (size_t i = 3; good && i + 1 < lines.size(); ++i) {
        const std::string line(lines[i]);
        const size_t first = line.find('|'), second = line.find('|', first + 1), third = line.find('|', second + 1);
        unsigned long long key = 0, from = 0, size = 0;
        unsigned number = 0, dds = 0, width = 0, height = 0;
        good = first == 0 && third != std::string::npos && std::sscanf(line.c_str() + third + 1, "%u %llx %u %u %u %llu %llu", &number, &key, &dds, &width, &height, &from, &size) == 7;
        if (good) out.textures.push_back({line.substr(first + 1, second - first - 1), line.substr(second + 1, third - second - 1), number, key, platform::NameOfPart(zip, from, size), width, height, dds != 0});
      }
      if (good) return out;
      out = {};
    }
  }
  const std::vector<games::common::Replacement> pack = ReplacementsOf(zip, folder);
  out.pictures = pack.size();
  if (pack.empty()) return out;
  platform::CreateDirectories(base.substr(0, base.find_last_of("/\\")));
  const std::vector<games::common::IndexedTexture> all = TexturesOf(gameId, files, base + ".textures", stop);
  if (stop) return {};
  const auto started = std::chrono::steady_clock::now();
  const auto matched = games::common::MatchReplacements(all, pack, &stop);
  if (stop) return {};
  std::string text = std::format("{}\n{}\n{}\n", zip, stamp, pack.size());
  std::map<size_t, games::common::PictureSize> sizes;  // read as they lie in the pack
  for (const games::common::ReplacedTexture& r : matched) sizes[r.by];
  platform::PartReader reader;
  for (auto& [by, size] : sizes) {
    if (stop) return {};
    if (const games::common::PictureFacts& known = pack[by].facts; known.width > 0) size = {known.width, known.height};
    else size = games::common::ReadPictureSize(reader, pack[by].place);
  }
  bool whole = !zip.empty() && its;  // what is in a folder may change at any time
  for (const games::common::ReplacedTexture& r : matched) {
    const games::common::IndexedTexture& t = all[r.texture];
    const games::common::Replacement& by = pack[r.by];
    const games::common::PictureSize picture = sizes[r.by];
    out.textures.push_back({t.archive, t.file, t.number, t.key, by.place, picture.width, picture.height, by.dds});
    const size_t star = by.place.rfind('*');
    unsigned long long from = 0, size = 0;
    whole = whole && by.place.starts_with(zip + "*") && std::sscanf(by.place.c_str() + star, "*%llu+%llu", &from, &size) == 2;
    text += std::format("|{}|{}|{} {:x} {} {} {} {} {}\n", t.archive, t.file, t.number, t.key, by.dds ? 1 : 0, picture.width, picture.height, from, size);
  }
  log::Info("Mods: what {} is for found in {:.1f} s", platform::FileName(zip.empty() ? folder : zip), std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
  if (!whole) return out;
  // Those of packs that are gone go as well.
  const std::string at = base.substr(0, base.find_last_of("/\\"));
  for (const platform::DirectoryEntry& e : platform::ListDirectory(at)) {
    const std::string path = platform::JoinPath(at, e.name);
    if (e.isDirectory || !e.name.ends_with(ending) || !platform::ReadFile(path, bytes)) continue;
    if (!platform::PathExists(std::string(bytes.begin(), std::find(bytes.begin(), bytes.end(), u8{'\n'})))) platform::RemovePath(path);
  }
  platform::WriteFile(list, text + "end\n");
  return out;
}

// How a game keeps its courses, for those that mods bring in folders; none for one that can't have any yet.
games::common::LevelRules LevelRulesOf(const std::string& gameId) {
  games::common::LevelRules rules;
  if (gameId != "tricky") return rules;
  // The names of the camera files are those of the decomp's getTrackName (camera/camcontrol.cpp), by the course's number.
  constexpr const char* kCameras[] = {"garibald", "snowdrea", "elysium", "mesablan", "merqury", "aloha", "pipedrea", "untracke", "tokyo", "pipedrea", "trick", "alaska"};
  for (const auto& c : games::tricky::EventCourses()) rules.courses.push_back({c.code, c.name, std::format("data/camera/{}.cml", kCameras[c.id])});
  rules.folder = "data/models/", rules.bankFolder = "data/audio/", rules.bankArchive = "data/audio/audio.big", rules.bankList = "data/config/banks.inf";
  rules.checkCamera = games::tricky::CheckCameraFile, rules.mergeBanks = games::tricky::MergeBankList;
  return rules;
}

}  // namespace

launcher::Conversion ConvertExtraDisc(const std::vector<const install::GameImporter*>& games, const std::string& path, const std::string& zipPath, std::string& error, const std::function<bool(float)>& say,
                                      const std::map<std::string, std::string>& installs) {
  using launcher::Conversion;
  const auto disc = install::ReadConsoleDisc(path);
  if (!disc) return Conversion::NotOne;
  for (const install::GameImporter* const game : games) {
    for (const install::ExtraDisc& extra : game->Extras()) {
      if (!extra.ready || extra.console != disc->console || std::find(extra.discs.begin(), extra.discs.end(), disc->id) == extra.discs.end()) continue;
      const auto files = installs.find(game->GameId());
      if (files == installs.end()) return error = std::format("Install {} from its PS2 disc first: this is added to it.", game->GameName()), Conversion::Refused;
      const std::string console = install::ConsoleName(disc->console);
      const std::string json = std::format("{{\n  \"format\": 2,\n  \"id\": {},\n  \"game\": {},\n  \"name\": {},\n  \"version\": \"1\",\n  \"type\": \"texture\",\n  \"tags\": [{}],\n  \"description\": {}\n}}\n", JsonQuoted(extra.mod), JsonQuoted(game->GameId()),
                                           JsonQuoted(std::format("{} Textures", console)), JsonQuoted(console), JsonQuoted(std::format("The {} version's {}, made from your own disc. It's for you alone: please don't share it.", console, extra.adds)));
      vfs::ZipWriter zip;
      bool good = zip.Open(zipPath) && zip.Add("mod.json", {reinterpret_cast<const u8*>(json.data()), json.size()});
      const auto started = std::chrono::steady_clock::now();
      install::ExtraContext ctx{path, files->second, [&](const std::string& name, const Image& picture) { return good = good && zip.Add(name, PngOf({picture.width, picture.height, picture.rgba}), true); }, say, {}};
      const bool made = game->MakeExtra(extra, ctx);
      if (!good || (made && !zip.Close())) return error = "It couldn't be written. Is the disk full?", Conversion::Refused;
      if (!made) return error = ctx.error, Conversion::Refused;
      log::Info("{} made for {} from a disc in {:.1f} s", extra.mod, game->GameId(), std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
      return Conversion::Converted;
    }
  }
  return error = "There is nothing to install from this disc yet.", Conversion::Refused;
}

launcher::Conversion ConvertHubMod(const std::string& path, const games::tricky::HubListing& listing, const std::string& zip, std::string& error) {
  using games::tricky::HubMod;
  const HubMod made = games::tricky::ConvertHubMod(path, listing, [](const Image& picture) { return PngOf({picture.width, picture.height, picture.rgba}); }, zip, error);
  return made == HubMod::NotOne ? launcher::Conversion::NotOne : made == HubMod::Refused ? launcher::Conversion::Refused : launcher::Conversion::Converted;
}

std::vector<launcher::ModImporter> ModImporters() {
  // Outfits and boards for OpenTricky are pictures, which fit SSX Tricky here as well.
  const auto takes = [](const launcher::ListedMod& m) {
    return m.gameId == "tricky" && (m.kind == launcher::ModKind::Outfit || m.kind == launcher::ModKind::Board) && std::find(m.madeFor.begin(), m.madeFor.end(), "OpenTricky") != m.madeFor.end();
  };
  const auto convert = [](const launcher::ListedMod& m, const std::string& path, const std::string& zip, std::string& error) {
    return ConvertHubMod(path, {m.id, m.name, m.author, m.version, m.about}, zip, error) == launcher::Conversion::Converted;
  };
  return {{"trickyhub-1", takes, convert}};
}

launcher::Conversion ConvertOtherMods(const std::string& path, const std::string& zip, std::string& error, const std::function<bool(float)>& say, const std::map<std::string, std::string>&) {
  using games::common::TexturePack;
  if (const TexturePack pack = games::common::ConvertTexturePack(path, zip, error, say); pack != TexturePack::NotOne)
    return pack == TexturePack::Refused ? launcher::Conversion::Refused : launcher::Conversion::Converted;
  using games::common::ManagerMod;
  const ManagerMod made = games::common::ConvertManagerMod(path, zip, error, {{"tricky", LevelRulesOf("tricky")}});
  if (made == ManagerMod::NotOne) return ConvertHubMod(path, {}, zip, error);
  return made == ManagerMod::Refused ? launcher::Conversion::Refused : launcher::Conversion::Converted;
}

std::vector<std::string> PlacesOf(const std::string& cache, const std::string& gameId, const std::string& files, const std::string& pack, const std::atomic<bool>& stop) {
  std::vector<std::string> places;
  const bool folder = platform::IsDirectory(pack);
  for (const PlacedPack::Texture& t : PlacePack(gameId, files, platform::JoinPath(cache, gameId), folder ? "" : pack, folder ? pack : "", stop).textures) {
    places.push_back((t.archive.empty() ? "" : t.archive + "/") + t.file + std::format("/{}.png", t.number));
  }
  return places;
}

int ExportTexts(const std::string& files, const std::string& to) {
  int count = 0;
  vfs::WalkFolder(files, [&](const std::string& name, const platform::DirectoryEntry&) {
    std::vector<u8> bytes;
    games::common::LocFile loc;
    if (!Lower(name).ends_with(".loc") || !platform::ReadFile(platform::JoinPath(files, name), bytes) || !games::common::ReadLoc(bytes, loc)) return;
    const std::string file = platform::JoinPath(to, name.substr(0, name.size() - 4) + ".csv");
    count += platform::CreateDirectories(file.substr(0, file.find_last_of("/\\"))) && platform::WriteFile(file, games::common::LocToCsv(loc)) ? 1 : 0;
  });
  return count;
}

int ExportTextures(const std::string& gameId, const std::string& files, const std::string& to) {
  const games::common::TextureWhite whiteOf = WhiteOf(gameId);
  // Packing PNGs takes nearly all of the time, so others do that.
  struct Picture {
    std::string path;
    rhi::ImageData image;
  };
  constexpr size_t kMostWaiting = 256;
  std::mutex mutex;
  std::condition_variable more, room;
  std::deque<Picture> waiting;
  bool last = false;
  std::atomic<int> count{0};
  const auto work = [&] {
    std::unique_lock lock(mutex);
    for (;;) {
      more.wait(lock, [&] { return last || !waiting.empty(); });
      if (waiting.empty()) return;
      const Picture picture = std::move(waiting.front());
      waiting.pop_front();
      lock.unlock();
      room.notify_one();
      if (WritePng(picture.path, picture.image)) ++count;
      lock.lock();
    }
  };
  std::vector<std::thread> threads;
  for (u32 i = 0; i < std::clamp(std::thread::hardware_concurrency() / 2, 1u, 8u); ++i) threads.emplace_back(work);
  const auto write = [&](const std::string& folder, size_t number, Image image) {
    if (image.Empty() || !platform::CreateDirectories(folder)) return;
    std::unique_lock lock(mutex);
    room.wait(lock, [&] { return waiting.size() < kMostWaiting; });
    waiting.push_back({platform::JoinPath(folder, std::format("{:04}.png", number)), {image.width, image.height, std::move(image.rgba)}});
    more.notify_one();
  };
  online::ssx3::WorldTextures(files, [&](u32 number, Image image) { write(platform::JoinPath(to, "DATA/WORLDS/BAM/textures"), number, std::move(image)); });
  const auto shapes = [&](const std::string& archive, const std::string& file, const std::string& name, const std::vector<u8>& bytes) {
    const int white = whiteOf ? whiteOf(Lower(archive), Lower(file)) : 255;
    std::vector<games::common::ShapeImage> all;
    if (!games::common::ReadShapeFile(bytes, all)) return;
    for (size_t i = 0; i < all.size(); ++i) {
      if (all[i].storedAlpha) online::WidenAlpha(all[i].image);
      if (white != 255) Rescale(all[i].image.rgba, white, 255);
      write(platform::JoinPath(to, name.substr(0, name.size() - 4)), i, std::move(all[i].image));
    }
  };
  vfs::WalkFolder(files, [&](const std::string& name, const platform::DirectoryEntry&) {
    std::vector<u8> bytes;
    const std::string low = Lower(name), path = platform::JoinPath(files, name);
    if (low.ends_with(".ssh") && platform::ReadFile(path, bytes)) shapes("", name, name, bytes);
    if (!low.ends_with(".big")) return;
    const std::string folder = name.substr(0, name.size() - 4);
    games::common::EaArchive archive;
    if (!archive.Open(path)) {  // SSX Tricky's are of an older kind
      std::vector<games::common::BigMember> members;
      if (!platform::ReadFile(path, bytes) || !games::common::ReadC0fbArchive(bytes, members)) return;
      for (const games::common::BigMember& m : members) {
        if (!Lower(m.path).ends_with(".ssh")) continue;
        const std::span<const u8> stored = games::common::BigMemberData(bytes, m);
        std::vector<u8> file(stored.begin(), stored.end());
        if (!games::common::IsRefPack(stored) || games::common::RefPackDecompress(stored, file)) shapes(name, m.path, platform::JoinPath(folder, m.path), file);
      }
      return;
    }
    for (const games::common::EaArchive::File& f : archive.Files()) {
      if (Lower(f.path).ends_with(".ssh") && archive.Read(f, bytes)) shapes(name, f.path, platform::JoinPath(folder, f.path), bytes);
    }
  });
  {
    const std::lock_guard lock(mutex);
    last = true;
  }
  more.notify_all();
  for (std::thread& t : threads) t.join();
  return count;
}

ModsAhead::ModsAhead(std::string gameId, std::string versionId, std::vector<launcher::ModChoice> choices, std::string mods, std::string files, std::string cache, bool pack)
    : gameId_(std::move(gameId)), versionId_(std::move(versionId)), choices_(std::move(choices)), mods_(std::move(mods)), files_(std::move(files)), cache_(std::move(cache)), pack_(pack), doing_("...") {
  done_ = std::async(std::launch::async, [this] { Work(); });
}

ModsAhead::~ModsAhead() {
  stop_ = true;
  done_.wait();
}

bool ModsAhead::Wait(double seconds) const { return done_.wait_for(std::chrono::duration<double>(std::min(seconds, 1e6))) == std::future_status::ready; }

std::string ModsAhead::Doing() const {
  const std::lock_guard lock(mutex_);
  return doing_;
}

void ModsAhead::Say(std::string doing) {
  const std::lock_guard lock(mutex_);
  doing_ = std::move(doing);
}

bool ModsAhead::Unpack(const std::string& path, const std::string& name, const std::string& to) {
  return UnpackMod(path, name, to, error_, [this](std::string doing) { Say(std::move(doing)); }, stop_);
}

// Packs the list's large pictures and has it name those instead. False if it was called off.
bool ModsAhead::PackPictures(const std::string& list, const std::set<std::string>& packed_) {
  std::vector<u8> bytes;
  if (!platform::ReadFile(list, bytes)) return true;
  std::vector<std::string> lines;
  std::map<size_t, size_t> pictures;  // the lines of those, and where in each the file's name begins
  const std::string text(bytes.begin(), bytes.end());
  std::set<std::string> places;
  platform::PartReader file;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find('\n', at), text.size());
    lines.push_back(text.substr(at, end - at));
    at = end + 1;
    unsigned id = 0, width = 0, height = 0;
    int length = 0;
    const std::string& line = lines.back();
    if ((!line.starts_with("picture ") && !line.starts_with("bump ") && !line.starts_with("gloss ")) || std::sscanf(line.c_str(), "%*s %u %u %u %n", &id, &width, &height, &length) != 3 || length == 0 || u64{width} * height < kLarge || !CanPack(width, height)) continue;
    const std::string place = lines.back().substr(static_cast<size_t>(length));
    if (packed_.contains(place)) continue;
    std::vector<u8> start(4);
    if (!file.Open(place) || !file.ReadAt(0, start.data(), start.size()) || start[0] == 'D') continue;  // packed already
    places.insert(place);
    pictures[lines.size() - 1] = static_cast<size_t>(length);
  }
  const auto packed = PackPngs(places, platform::JoinPath(cache_, "pictures"), [this](std::string doing) { Say(std::move(doing)); }, stop_);
  if (!packed) return false;
  std::string out;
  for (size_t i = 0; i < lines.size(); ++i) {
    if (const auto it = pictures.find(i); it != pictures.end()) {
      if (const auto its = packed->find(lines[i].substr(it->second)); its != packed->end()) lines[i].replace(it->second, std::string::npos, its->second);
    }
    out += lines[i] + "\n";
  }
  platform::WriteFile(list, out);
  return true;
}

void ModsAhead::Work() {
  const auto started = std::chrono::steady_clock::now();
  struct Zip {
    std::string path, id, name, folder;
    bool loose = false;  // a folder already: used where it is, so that who makes it sees a change at the next start
    std::shared_ptr<const std::vector<u8>> icon = nullptr, picture = nullptr;
    bool pack = false;  // a texture pack made for PCSX2
    bool trueColours = false;
  };
  std::map<std::string, Zip> zips;
  std::set<std::string> keep;
  const bool any = std::any_of(choices_.begin(), choices_.end(), [](const launcher::ModChoice& c) { return c.enabled; });
  for (const launcher::ModPlace& place : any ? launcher::FindMods(mods_) : std::vector<launcher::ModPlace>{}) {
    const launcher::WorkshopMod m = launcher::ReadMod(place.path);
    const bool fits = m.gameVersions.empty() || std::find(m.gameVersions.begin(), m.gameVersions.end(), versionId_) != m.gameVersions.end();
    if (m.fault.empty() && m.gameId == gameId_ && fits) zips.emplace(m.id, Zip{place.path, m.id, m.name, std::format("{:016x}", Hash(place.stamp + "/5")), place.folder, m.iconPng, m.picturePng, m.pack, m.trueColours});
  }
  std::vector<Zip> on;
  std::string signature = files_ + (pack_ ? "\n20 packed\n" : "\n20\n");  // the number goes up when BuildModOverlay's list changes
  if (const auto stamp = platform::StampOf(platform::JoinPath(files_, "../install.cfg")); stamp) signature += std::format("{}/{}\n", stamp->size, stamp->time);
  for (const launcher::ModChoice& c : choices_) {
    const auto it = zips.find(c.id);
    if (!c.enabled || it == zips.end()) continue;
    on.push_back(it->second);
    if (!it->second.loose) keep.insert(it->second.folder);
    signature += it->second.folder + "/" + it->second.path + (it->second.trueColours ? "/2\n" : "\n");
  }
  if (!on.empty()) keep.insert({"overlay", "pictures"});
  for (const platform::DirectoryEntry& e : platform::ListDirectory(cache_)) {
    if (!keep.contains(e.name) && (on.empty() || !e.name.starts_with("worn")) && !stop_) platform::RemovePath(platform::JoinPath(cache_, e.name));
  }
  if (on.empty()) return;

  std::vector<games::common::ModFiles> folders;
  std::set<std::string> packed;  // pictures that are so already
  const auto replace = [&](const std::string& zip, const std::string& name, const std::string& folder) {
    Say("Looking through the game's textures");
    const PlacedPack pack = PlacePack(gameId_, files_, cache_, zip, folder, stop_);
    for (const PlacedPack::Texture& t : pack.textures) {
      folders.back().pictures.push_back({t.archive, t.file, t.number, t.place, t.width, t.height});
      if (t.dds) packed.insert(t.place);
    }
    if (pack.pictures > 0) log::Info("Mods: {} has {} pictures for {} of the game's textures; {} of them are for none", name, pack.Used(), pack.textures.size(), pack.pictures - pack.Used());
  };
  // What they change stays the same until one of them, their order or the install does.
  const std::string overlay = platform::JoinPath(cache_, "overlay"), list = platform::JoinPath(overlay, "files.txt"), signed_ = platform::JoinPath(overlay, "made_for.txt");
  std::vector<u8> had;
  const bool same = platform::ReadFile(signed_, had) && std::string(had.begin(), had.end()) == signature && platform::PathExists(list);
  games::common::ModOutfits outfits{OutfitRulesOf(gameId_), {}, {}};
  const games::common::LevelRules rules = LevelRulesOf(gameId_);
  std::vector<std::string> notes;
  const auto levels = [&](const Zip& z, const std::string& path) {
    if (!same && !rules.courses.empty()) folders.back().levels = games::common::FindLevels(rules, {z.id, path}, notes);
  };
  for (const Zip& z : on) {
    if (z.loose) {
      folders.push_back(FolderIn(z.path, "files"));
      folders.back().white = z.trueColours ? WhiteOf(gameId_) : nullptr;
      outfits.folders.push_back({z.id, WornFolder(z.path, "outfits", gameId_, z.trueColours, cache_, keep)});
      outfits.boards.push_back({z.id, WornFolder(z.path, "boards", gameId_, z.trueColours, cache_, keep)});
      levels(z, FolderIn(z.path, "levels"));
      if (!same && z.pack) replace("", z.name, z.path);
      continue;
    }
    const std::string folder = platform::JoinPath(cache_, z.folder);
    folders.push_back(platform::JoinPath(folder, "files"));
    folders.back().white = z.trueColours ? WhiteOf(gameId_) : nullptr;
    if (!platform::PathExists(folder)) {
      if (!platform::CreateDirectories(cache_)) return void(error_ = "The folder for unpacked mods can't be made.");
      if (!Unpack(z.path, z.name, folder)) return;
    }
    if (!same) folders.back().placed = PlacedFiles(z.path, folder);
    outfits.folders.push_back({z.id, WornFolder(folder, "outfits", gameId_, z.trueColours, cache_, keep)});
    outfits.boards.push_back({z.id, WornFolder(folder, "boards", gameId_, z.trueColours, cache_, keep)});
    levels(z, platform::JoinPath(folder, "levels"));
    if (!same && z.pack) replace(z.path, z.name, folder);
  }
  if (stop_) return;
  for (const platform::DirectoryEntry& e : platform::ListDirectory(cache_)) {
    if (e.name.starts_with("worn") && !keep.contains(e.name)) platform::RemovePath(platform::JoinPath(cache_, e.name));
  }

  if (same) {
    list_ = list;
    log::Info("Mods: {} on, as last time", on.size());
    return;
  }
  Say("Putting them in order");
  platform::RemovePath(overlay);
  games::common::ModOverlay result;
  int icons = 0;
  if (outfits.rules.pieces) {
    outfits.rules.drawIcon = [&, content = std::shared_ptr<online::Content>()](const games::common::FoundBoard& board) mutable {
      if (!content) content = online::ssx3::MakeOnlineContent(files_);
      const std::vector<online::BoardType> types = content->BoardTypes();
      const std::string& type = types[static_cast<size_t>(board.type)].id;
      const std::string path = platform::JoinPath(overlay, std::format("board{}_icon.png", icons++));
      online::Figure figure;
      std::vector<online::OutfitTexture> textures;
      std::vector<u8> png;
      Image paint;
      const auto stamp = platform::StampOf(board.picture);
      if (stop_ || !stamp || stamp->size > kMostPicture || !platform::ReadFile(board.picture, png) || !platform::DecodePng(png, 4096, paint)) return std::string();
      // Under which name its picture goes is known once it was read as the game has it.
      if (!content->LoadBoard(type, {}, figure, textures, nullptr) || textures.empty()) return std::string();
      const std::string named = textures[0].path;
      if (!content->LoadBoard(type, {{named, std::move(paint)}}, figure, textures, nullptr)) return std::string();
      Image icon = DrawBoardIcon(std::move(figure), content->PaintWhite());
      return !icon.Empty() && WritePng(path, {icon.width, icon.height, std::move(icon.rgba)}) ? path : std::string();
    };
  }
  std::string why = "its folder can't be made";
  const bool made = platform::CreateDirectories(overlay);
  size_t pictured = 0;
  constexpr float kBannerShape = 254.0f / 79.0f;
  const auto cut = [&](games::common::ModFiles::Course& course, std::span<const u8> png) {
    for (const auto& [to, shape, name] : {std::tuple{&course.screen, 16.0f / 9.0f, "screen"}, {&course.banner, kBannerShape, "banner"}}) {
      const std::string path = platform::JoinPath(overlay, std::format("course{}_{}.png", pictured, name));
      if (WriteCut(path, png, shape)) *to = path;
    }
    ++pictured;
  };
  for (size_t i = 0; i < on.size(); ++i) {
    const Zip& z = on[i];
    for (games::common::ModFiles::Course& level : folders[i].levels) {
      std::vector<u8> png;
      const auto stamp = platform::StampOf(level.picture);
      if (!level.picture.empty() && stamp && stamp->size <= kMostPicture && platform::ReadFile(level.picture, png)) cut(level, png);
      if (!level.picture.empty() && level.screen.empty()) notes.push_back(std::format("{}: {} can't be used", level.name, platform::FileName(level.picture)));
      // A mod's own picture stands for its only course.
      if (level.screen.empty() && folders[i].levels.size() == 1 && (z.picture || z.icon)) cut(level, z.picture ? *z.picture : *z.icon);
      // On the loading screen its own icon goes before the picture.
      if (level.loadingIcon.empty()) continue;
      const auto at = platform::StampOf(level.loadingIcon);
      const std::string path = platform::JoinPath(overlay, std::format("course{}_loading.png", pictured++));
      if (at && at->size <= kMostPicture && platform::ReadFile(level.loadingIcon, png) && WriteWhole(path, png, kBannerShape)) level.banner = path;
      else notes.push_back(std::format("{}: {} can't be used", level.name, platform::FileName(level.loadingIcon)));
    }
  }
  if (!made || !games::common::BuildModOverlay(files_, folders, overlay, result, why, &stop_, &outfits, &rules)) return void(error_ = std::format("The game's files couldn't be changed: {}.", why));
  notes.insert(notes.end(), result.notes.begin(), result.notes.end());
  for (const std::string& note : notes) log::Warn("Mods: {}", note);
  log::Info("Mods: {} on, {} files, {} pictures, {} outfits, {} boards and {} courses, made ready in {:.2f} s", on.size(), result.files, result.pictures, result.outfits, result.boards, result.courses, std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
  if (pack_ && !PackPictures(list, packed)) return;
  platform::WriteFile(signed_, signature);
  list_ = list;
}

std::vector<online::ModOutfit> OnlineOutfits::Of(const std::string& gameId, const std::vector<launcher::ModChoice>& choices) {
  Look(choices);
  const auto of = outfits_.find(gameId);
  return of == outfits_.end() ? std::vector<online::ModOutfit>{} : of->second;
}

std::vector<online::ModBoard> OnlineOutfits::Boards(const std::string& gameId, const std::vector<launcher::ModChoice>& choices) {
  Look(choices);
  const auto of = boards_.find(gameId);
  return of == boards_.end() ? std::vector<online::ModBoard>{} : of->second;
}

void OnlineOutfits::Look(const std::vector<launcher::ModChoice>& choices) {
  std::string wanted;
  for (const launcher::ModChoice& c : choices) wanted += c.enabled ? c.id + "\n" : "";
  if (wanted.empty() && wanted_.empty()) return;
  std::vector<std::pair<std::string, launcher::ModPlace>> places;  // and whose
  std::string signature = wanted;
  for (const platform::DirectoryEntry& game : wanted.empty() ? std::vector<platform::DirectoryEntry>{} : platform::ListDirectory(mods_)) {
    if (!game.isDirectory || OutfitRulesOf(game.name).boardTypes.empty()) continue;
    for (launcher::ModPlace& place : launcher::FindMods(platform::JoinPath(mods_, game.name))) signature += game.name + "/" + place.stamp + "\n", places.emplace_back(game.name, std::move(place));
  }
  if (signature != signature_) {
    wanted_ = wanted, signature_ = signature;
    outfits_.clear(), boards_.clear();
    const std::atomic<bool> stop{false};
    std::set<std::string> keep;
    struct On {
      std::string game;
      games::common::ModOutfits::Folder folder, boards;
    };
    std::multimap<std::string, On> found;  // by the mod's id, which one of each game may have
    for (const auto& [game, place] : places) {
      const launcher::WorkshopMod m = launcher::ReadMod(place.path);
      if (!m.fault.empty() || m.gameId != game || !m.onlyLooks || !m.wears || ("\n" + wanted).find("\n" + m.id + "\n") == std::string::npos) continue;
      std::string folder = place.path;
      if (!place.folder) {
        const std::string name = std::format("{:016x}", Hash(game + "/" + place.stamp));
        folder = platform::JoinPath(cache_, name);
        keep.insert(name);
        std::string error;
        if (!platform::PathExists(folder) && (!platform::CreateDirectories(cache_) || !UnpackMod(place.path, m.name, folder, error, [](std::string) {}, stop))) {
          log::Warn("Mods: {}", error.empty() ? "the folder for unpacked mods can't be made" : error);
          continue;
        }
      }
      found.emplace(m.id, On{game, {m.id, WornFolder(folder, "outfits", game, m.trueColours, cache_, keep)}, {m.id, WornFolder(folder, "boards", game, m.trueColours, cache_, keep)}});
    }
    for (const platform::DirectoryEntry& e : platform::ListDirectory(cache_)) {
      if (!keep.contains(e.name)) platform::RemovePath(platform::JoinPath(cache_, e.name));
    }
    size_t count = 0, boards = 0;
    // As an outfit's text can have them: '%' stands for others, and '+' or '^' comes before an outfit's.
    const auto idOf = [](const std::string& id, char notThis) {
      std::string out;
      for (const char ch : id) out += ch > ' ' && ch < 0x7F && ch != '%' && ch != '^' && ch != notThis ? std::string(1, ch) : std::format("%{:02x}", static_cast<u8>(ch));
      return out;
    };
    for (const launcher::ModChoice& c : choices) {  // in the order of the list
      if (!c.enabled) continue;
      for (auto [on, last] = found.equal_range(c.id); on != last; ++on) {
        std::vector<std::string> notes;
        const games::common::OutfitRules rules = OutfitRulesOf(on->second.game);
        for (const games::common::FoundOutfit& o : games::common::FindOutfits(rules, on->second.folder, notes)) {
          online::ModOutfit outfit{.id = idOf(o.id, '%'), .character = o.character, .name = o.name, .pictures = {}, .piece = o.piece, .icon = o.icon};
          for (const auto& [texture, png] : o.pictures) outfit.pictures.emplace(texture->name, png);
          if (outfit.id.size() > kLongestId) notes.push_back(o.name + ": the name of its folder is too long for SSX Online");
          else outfits_[on->second.game].push_back(std::move(outfit)), ++count;
        }
        for (const games::common::FoundBoard& b : games::common::FindBoards(rules, on->second.boards, notes)) {
          online::ModBoard board{.id = idOf(b.id, '+'), .name = b.name, .type = b.type, .picture = b.picture};
          if (board.id.size() > kLongestId) notes.push_back(b.name + ": the name of its folder is too long for SSX Online");
          else boards_[on->second.game].push_back(std::move(board)), ++boards;
        }
        for (const std::string& note : notes) log::Warn("Mods: {}: {}", c.id, note);
      }
    }
    log::Info("SSX Online: {} outfits and {} boards from mods", count, boards);
  }
}

OnlinePictures::~OnlinePictures() {
  stop_ = true;
  if (pictures_.valid()) pictures_.wait();
  games::common::SetShownPictures({});
}

void OnlinePictures::Look(const std::vector<launcher::ModChoice>& choices, const std::vector<Install>& installs) {
  std::vector<std::string> wanted;
  for (const launcher::ModChoice& c : choices) {
    if (c.enabled) wanted.push_back(c.id);
  }
  std::vector<std::pair<Install, launcher::ModPlace>> places;
  std::string signature;
  for (const std::string& id : wanted) signature += id + "\n";
  for (const Install& game : wanted.empty() ? std::vector<Install>{} : installs) {
    const auto stamp = platform::StampOf(platform::JoinPath(game.files, "../install.cfg"));
    signature += std::format("{}/{}/{}\n", game.files, stamp ? stamp->size : 0, stamp ? stamp->time : 0);
    for (launcher::ModPlace& place : launcher::FindMods(platform::JoinPath(mods_, game.gameId))) signature += place.stamp + "\n", places.emplace_back(game, std::move(place));
  }
  if (signature == signature_) return;
  signature_ = signature;
  stop_ = true;  // what is under way is of no use any more
  if (pictures_.valid()) pictures_.wait();
  stop_ = false;
  pictures_ = std::async(std::launch::async, [this, wanted = std::move(wanted), places = std::move(places)] { return Make(wanted, places); }).share();
  games::common::SetShownPictures(pictures_);
}

std::shared_ptr<const games::common::ShownPictures> OnlinePictures::Make(const std::vector<std::string>& wanted, const std::vector<std::pair<Install, launcher::ModPlace>>& places) {
  using namespace games::common;
  const auto started = std::chrono::steady_clock::now();
  auto shown = std::make_shared<ShownPictures>();
  std::set<std::string> keep{"pictures", "shapes"}, large, packs;  // packs: pictures that lie packed in a texture pack
  const std::string shapes = platform::JoinPath(cache_, "shapes");
  std::set<std::string> written;  // into that
  struct On {
    std::string id, name, zip, folder;
    const Install* game;
    bool pack = false;  // a texture pack made for PCSX2
    bool trueColours = false;
  };
  std::vector<On> on;
  for (const auto& [game, place] : places) {
    // What is in the mod itself says that it changes nothing but what is seen, not what it says of itself.
    const launcher::WorkshopMod m = launcher::ReadMod(place.path);
    if (stop_ || !m.fault.empty() || m.gameId != game.gameId || !m.onlyLooks || !m.textures || std::find(wanted.begin(), wanted.end(), m.id) == wanted.end()) continue;
    On mod{m.id, m.name, place.folder ? "" : place.path, place.path, &game, m.pack, m.trueColours};
    if (!place.folder) {
      const std::string name = std::format("{:016x}", Hash(game.gameId + "/" + place.stamp + "/2"));
      mod.folder = platform::JoinPath(cache_, name);
      keep.insert(name);
      std::string error;
      if (!platform::PathExists(mod.folder) && (!platform::CreateDirectories(cache_) || !UnpackMod(place.path, m.name, mod.folder, error, [](std::string) {}, stop_))) {
        if (!stop_) log::Warn("Mods: {}", error.empty() ? "the folder for unpacked mods can't be made" : error);
        continue;
      }
    }
    on.push_back(std::move(mod));
  }
  for (const platform::DirectoryEntry& e : platform::ListDirectory(cache_)) {
    if (!keep.contains(e.name) && !stop_) platform::RemovePath(platform::JoinPath(cache_, e.name));
  }
  std::stable_sort(on.begin(), on.end(), [&](const On& a, const On& b) { return std::find(wanted.begin(), wanted.end(), a.id) < std::find(wanted.begin(), wanted.end(), b.id); });

  std::map<std::string, std::vector<IndexedTexture>> textures;  // by game
  std::map<std::string, std::multimap<std::string, size_t>> byPath;
  for (const On& mod : on) {
    if (stop_) return nullptr;
    const auto its = textures.try_emplace(mod.game->gameId).first;
    std::multimap<std::string, size_t>& paths = byPath[mod.game->gameId];
    if (its->second.empty() && (!mod.pack || platform::IsDirectory(FolderIn(mod.folder, "files")))) {
      its->second = TexturesOf(mod.game->gameId, mod.game->files, platform::JoinPath(cache_, "../" + mod.game->gameId + ".textures"), stop_);
      // By the paths that a mod can have a texture file under (mod_overlay.h).
      for (size_t i = 0; i < its->second.size(); ++i) {
        const IndexedTexture& t = its->second[i];
        const std::string file = t.file.substr(0, t.file.size() - 4);
        std::set<std::string> names{file};
        if (!t.archive.empty()) {
          for (const std::string& archive : {t.archive, t.archive.substr(0, t.archive.size() - 4)}) names.insert(archive + "/" + file), names.insert(archive + "/" + file.substr(file.rfind('/') + 1));
        }
        for (const std::string& name : names) paths.emplace(name, i);
      }
    }
    const std::vector<IndexedTexture>& all = its->second;
    size_t count = 0;
    platform::PartReader head;
    const auto large = [&](const std::string& place) {
      std::array<u8, 24> h{};
      if (!head.Open(place) || head.Size() < h.size() || !head.ReadAt(0, h.data(), h.size()) || h[0] != 0x89) return false;
      const auto size = [&](size_t at) { return u32{h[at]} << 24 | u32{h[at + 1]} << 16 | u32{h[at + 2]} << 8 | h[at + 3]; };
      return u64{size(16)} * size(20) >= kLarge && CanPack(size(16), size(20));
    };
    const auto show = [&](const std::string& file, u32 number, const std::string& place, bool white) {
      for (auto [t, last] = paths.equal_range(file); t != last; ++t) {
        const IndexedTexture& its = all[t->second];
        if (its.number != number) continue;
        const TextureWhite whiteOf = white ? WhiteOf(mod.game->gameId) : nullptr;
        const int to = whiteOf ? whiteOf(its.archive, its.file) : 255;
        std::string as = place;
        int shownWhite = to;
        if (to != 255 && pack_ && large(place)) {  // it will be packed, and is at the game's brightness before that
          const auto stamp = platform::StampOf(place.substr(0, place.rfind('*')));
          const std::string out = std::format("{:016x}.png", Hash(std::format("{}/{}/{}/white{}", place, stamp ? stamp->size : 0, stamp ? stamp->time : 0, to)));
          as = platform::JoinPath(shapes, out);
          written.insert(out);
          if (!platform::PathExists(as) && (!platform::CreateDirectories(shapes) || !WriteAs(as, place, to))) as = place;
          else shownWhite = 255;
        }
        (*shown)[its.key] = {as, shownWhite}, ++count;
      }
    };
    const std::string files = FolderIn(mod.folder, "files");
    std::vector<std::pair<std::string, std::string>> pngs;  // and where
    const auto look = [&](const std::string& name, const std::string& path) {
      const std::string low = Lower(name);
      if (low.ends_with(".png")) return pngs.push_back({name, path});
      std::vector<u8> bytes;
      std::vector<ShapeImage> pictures;
      const std::string file = low.substr(0, low.size() - std::min<size_t>(low.size(), 4));
      if (stop_ || !low.ends_with(".ssh") || paths.count(file) == 0 || !ReadPlace(path, bytes) || !ReadShapeFile(bytes, pictures)) return;
      // A whole texture file: those of its pictures that are others than the game's.
      const auto stamp = platform::StampOf(path.substr(0, path.rfind('*')));
      for (size_t i = 0; i < pictures.size(); ++i) {
        ShapeImage& p = pictures[i];
        if (p.image.Empty()) continue;
        const u64 key = PictureKey(p.image, p.storedAlpha);
        const auto [from, to] = paths.equal_range(file);
        if (std::any_of(from, to, [&](const auto& t) { return all[t.second].number == i && all[t.second].key == key; })) continue;
        const std::string out = std::format("{:016x}.png", Hash(std::format("{}/{}/{}/{}", path, stamp ? stamp->size : 0, stamp ? stamp->time : 0, i)));
        const std::string place = platform::JoinPath(shapes, out);
        written.insert(out);
        if (p.storedAlpha) online::WidenAlpha(p.image);
        if (!platform::PathExists(place) && (!platform::CreateDirectories(shapes) || !WritePng(place, {p.image.width, p.image.height, std::move(p.image.rgba)}))) continue;
        show(file, static_cast<u32>(i), place, false);
      }
    };
    vfs::WalkFolder(files, [&](const std::string& name, const platform::DirectoryEntry&) { look(name, platform::JoinPath(files, name)); });
    for (const ModFiles::Placed& p : mod.zip.empty() ? std::vector<ModFiles::Placed>{} : PlacedFiles(mod.zip, mod.folder)) look(p.name, platform::NameOfPart(p.path, p.offset, p.size));
    for (const auto& [name, place] : pngs) {  // over whole files, as in the game
      const std::string low = Lower(name);
      const size_t slash = low.rfind('/');
      if (slash == std::string::npos || low.ends_with("_b.png") || low.ends_with("_g.png")) continue;  // its maps aren't shown here yet
      std::string file = low.substr(0, slash);
      if (file.ends_with(".ssh")) file.resize(file.size() - 4);
      show(file, static_cast<u32>(std::strtoul(low.c_str() + slash + 1, nullptr, 10)), place, mod.trueColours);
    }
    if (mod.pack) {
      for (const PlacedPack::Texture& t : PlacePack(mod.game->gameId, mod.game->files, platform::JoinPath(cache_, "../" + mod.game->gameId), mod.zip, mod.folder, stop_).textures) {
        (*shown)[t.key] = {t.place}, ++count;
        if (t.dds) packs.insert(t.place);
      }
    }
    log::Info("SSX Online: {} has pictures for {} textures", mod.name, count);
  }
  for (const platform::DirectoryEntry& e : platform::ListDirectory(shapes)) {
    if (!written.contains(e.name)) platform::RemovePath(platform::JoinPath(shapes, e.name));
  }
  // Large PNGs are packed, which takes a while once.
  platform::PartReader file;
  for (const auto& [key, picture] : *shown) {
    const std::string& place = picture.place;
    std::array<u8, 24> head{};
    if (picture.white != 255 || !pack_ || packs.contains(place) || !file.Open(place) || file.Size() < head.size() || !file.ReadAt(0, head.data(), head.size()) || head[0] != 0x89) continue;
    const auto size = [&](size_t at) { return u32{head[at]} << 24 | u32{head[at + 1]} << 16 | u32{head[at + 2]} << 8 | head[at + 3]; };
    if (u64{size(16)} * size(20) >= kLarge && CanPack(size(16), size(20))) large.insert(place);
  }
  const auto packed = PackPngs(large, platform::JoinPath(cache_, "pictures"), [](std::string) {}, stop_);
  if (!packed) return nullptr;
  for (auto& [key, picture] : *shown) {
    if (const auto it = packed->find(picture.place); it != packed->end() && picture.white == 255) picture.place = it->second;
  }
  if (!on.empty()) log::Info("SSX Online: pictures of {} mods for {} textures, ready in {:.2f} s", on.size(), shown->size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
  return shown;
}

}  // namespace ssx::app
