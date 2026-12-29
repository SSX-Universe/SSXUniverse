#include "mod_files.h"

#include "screenshot.h"
#include "ssx/core/log.h"
#include "ssx/core/packed_image.h"
#include "ssx/games/common/art.h"
#include "ssx/games/common/ea_archive.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/loc.h"
#include "ssx/games/common/manager_mod.h"
#include "ssx/games/common/mod_overlay.h"
#include "ssx/games/ssx/events.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/games/tricky/events.h"
#include "ssx/online/course_build.h"
#include "ssx/online/ssx3/content.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/png.h"
#include "ssx/vfs/file_set.h"
#include "ssx/vfs/zip_reader.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <format>
#include <functional>
#include <map>
#include <set>
#include <thread>

namespace ssx::app {
namespace {

// More than any game has: past it a zip is only there to fill the disk.
constexpr u64 kMostUnpacked = u64{16} << 30;
constexpr u64 kMostFile = u64{1} << 30;  // each is unpacked in memory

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
    for (const online::BoardType& type : online::ssx3::MakeOnlineContent({})->BoardTypes()) rules.boardTypes.push_back(type.name);  // for SSX Online: the game itself has no way to choose them
  }
  return rules;
}

// A picture for a texture whose alpha says how much it shines (ModOutfits::finish).
bool KeepShine(const std::string& png, std::span<const u8> rgba, u32 width, u32 height, const std::string& to) {
  constexpr u32 kLongest = 4096;
  std::vector<u8> file;
  Image image;
  return platform::ReadFile(png, file) && platform::DecodePng(file, kLongest, image) && games::common::TakeAlpha(image.rgba, image.width, image.height, rgba, width, height) &&
         WritePng(to, {image.width, image.height, std::move(image.rgba)});
}

// A folder of that name in another, whatever case it is in.
std::string FolderIn(const std::string& path, const std::string& name) {
  for (const platform::DirectoryEntry& e : platform::ListDirectory(path)) {
    if (e.isDirectory && Lower(e.name) == name) return platform::JoinPath(path, e.name);
  }
  return platform::JoinPath(path, name);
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
  for (const auto& e : entries) {
    if (stop) break;
    done += e.size;
    if (launcher::IsModProgram(e.name) || !Lower(e.name).starts_with(top)) continue;
    std::string within = e.name.substr(top.size());
    const size_t slash = within.find('/');
    const std::string kind = slash == std::string::npos ? "" : Lower(within.substr(0, slash));
    if (kind != "files" && kind != "outfits" && kind != "boards") continue;
    within.replace(0, slash, kind);
    const std::string file = platform::JoinPath(part, within);
    if (!zip.Read(e, kMostFile, bytes)) return platform::RemovePath(part), error = std::format("{}: {} in it is damaged or too big.", name, e.name), false;
    if (!platform::CreateDirectories(file.substr(0, file.find_last_of("/\\"))) || !platform::WriteFile(file, {reinterpret_cast<const char*>(bytes.data()), bytes.size()}))
      return platform::RemovePath(part), error = std::format("{} couldn't be unpacked. Is the disk full?", name), false;
    if (whole > 0) say(std::format("Unpacking {} ({}%)", name, done * 100 / whole));
  }
  if (stop) return platform::RemovePath(part), false;
  platform::CreateDirectories(part);  // one with no files at all
  if (!platform::RenamePath(part, to) && !platform::PathExists(to)) return platform::RemovePath(part), error = std::format("{} couldn't be unpacked.", name), false;
  return true;
}

}  // namespace

launcher::Conversion ConvertOtherMods(const std::string& path, const std::string& zip, std::string& error) {
  using games::common::ManagerMod;
  const ManagerMod made = games::common::ConvertManagerMod(path, zip, error);
  return made == ManagerMod::NotOne ? launcher::Conversion::NotOne : made == ManagerMod::Refused ? launcher::Conversion::Refused : launcher::Conversion::Converted;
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

int ExportTextures(const std::string& files, const std::string& to) {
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
  const auto shapes = [&](const std::string& name, const std::vector<u8>& bytes) {
    std::vector<games::common::ShapeImage> all;
    if (!games::common::ReadShapeFile(bytes, all)) return;
    for (size_t i = 0; i < all.size(); ++i) {
      if (all[i].storedAlpha) online::WidenAlpha(all[i].image);
      write(platform::JoinPath(to, name.substr(0, name.size() - 4)), i, std::move(all[i].image));
    }
  };
  vfs::WalkFolder(files, [&](const std::string& name, const platform::DirectoryEntry&) {
    std::vector<u8> bytes;
    const std::string low = Lower(name), path = platform::JoinPath(files, name);
    if (low.ends_with(".ssh") && platform::ReadFile(path, bytes)) shapes(name, bytes);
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
        if (!games::common::IsRefPack(stored) || games::common::RefPackDecompress(stored, file)) shapes(platform::JoinPath(folder, m.path), file);
      }
      return;
    }
    for (const games::common::EaArchive::File& f : archive.Files()) {
      if (Lower(f.path).ends_with(".ssh") && archive.Read(f, bytes)) shapes(platform::JoinPath(folder, f.path), bytes);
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

// Packs the list's large pictures, each once, and has it name those instead. False if it was called off.
bool ModsAhead::PackPictures(const std::string& list) {
  constexpr u32 kLarge = 512 * 512;  // smaller ones are read at once and take little as they are
  constexpr u32 kSolid = 128;        // on the PS2, for whose games the ports ask (set_mod_picture)
  std::vector<u8> bytes;
  if (!platform::ReadFile(list, bytes)) return true;
  struct Line {
    std::string start, png, packed;
  };
  std::vector<std::string> lines;
  std::map<size_t, Line> pictures;  // by line
  const std::string folder = platform::JoinPath(cache_, "pictures"), text(bytes.begin(), bytes.end());
  std::set<std::string> wanted;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find('\n', at), text.size());
    lines.push_back(text.substr(at, end - at));
    at = end + 1;
    unsigned id = 0, width = 0, height = 0;
    int length = 0;
    if (std::sscanf(lines.back().c_str(), "picture %u %u %u %n", &id, &width, &height, &length) != 3 || length == 0 || u64{width} * height < kLarge || !CanPack(width, height)) continue;
    const std::string png = lines.back().substr(static_cast<size_t>(length));
    const auto stamp = platform::StampOf(png);
    if (!stamp) continue;
    const std::string name = std::format("{:016x}.dds", Hash(std::format("{}/{}/{}/1", png, stamp->size, stamp->time)));  // the last number goes up when the packing changes
    wanted.insert(name);
    pictures[lines.size() - 1] = {lines.back().substr(0, static_cast<size_t>(length)), png, platform::JoinPath(folder, name)};
  }
  for (const platform::DirectoryEntry& e : platform::ListDirectory(folder)) {
    if (!wanted.contains(e.name)) platform::RemovePath(platform::JoinPath(folder, e.name));
  }
  std::vector<const Line*> missing;
  std::set<std::string> asked;
  for (const auto& [at, line] : pictures) {
    if (!platform::PathExists(line.packed) && asked.insert(line.packed).second) missing.push_back(&line);
  }
  if (!missing.empty() && platform::CreateDirectories(folder)) {
    const auto started = std::chrono::steady_clock::now();
    std::atomic<size_t> next{0}, done{0};
    const auto work = [&] {
      for (size_t i; !stop_ && (i = next++) < missing.size();) {
        std::vector<u8> png;
        Image image;
        if (platform::ReadFile(missing[i]->png, png) && platform::DecodePng(png, 4096, image)) {
          const std::vector<u8> packed = PackImage(image, kSolid);
          const std::string part = missing[i]->packed + ".part";
          if (packed.empty() || !platform::WriteFile(part, {reinterpret_cast<const char*>(packed.data()), packed.size()}) || !platform::RenamePath(part, missing[i]->packed)) platform::RemovePath(part);
        }
        Say(std::format("Preparing pictures ({} of {})", ++done, missing.size()));
      }
    };
    // One of 4096 pixels a side takes some 150 MB while it is worked on.
    std::vector<std::future<void>> others;
    for (u32 i = 1; i < std::clamp(std::thread::hardware_concurrency() / 2, 1u, 8u); ++i) others.push_back(std::async(std::launch::async, work));
    work();
    for (std::future<void>& f : others) f.wait();
    if (stop_) return false;
    log::Info("Mods: {} pictures packed in {:.1f} s", missing.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
  }
  std::string out;
  for (size_t i = 0; i < lines.size(); ++i) {
    const auto it = pictures.find(i);
    out += (it != pictures.end() && platform::PathExists(it->second.packed) ? it->second.start + it->second.packed : lines[i]) + "\n";  // one that wouldn't is shown from its PNG
  }
  platform::WriteFile(list, out);
  return true;
}

void ModsAhead::Work() {
  const auto started = std::chrono::steady_clock::now();
  struct Zip {
    std::string path, id, name, folder;
    bool loose = false;  // a folder already: used where it is, so that who makes it sees a change at the next start
  };
  std::map<std::string, Zip> zips;
  std::set<std::string> keep;
  const bool any = std::any_of(choices_.begin(), choices_.end(), [](const launcher::ModChoice& c) { return c.enabled; });
  for (const launcher::ModPlace& place : any ? launcher::FindMods(mods_) : std::vector<launcher::ModPlace>{}) {
    const launcher::WorkshopMod m = launcher::ReadMod(place.path);
    const bool fits = m.gameVersions.empty() || std::find(m.gameVersions.begin(), m.gameVersions.end(), versionId_) != m.gameVersions.end();
    if (m.fault.empty() && m.gameId == gameId_ && fits) zips.emplace(m.id, Zip{place.path, m.id, m.name, std::format("{:016x}", Hash(place.stamp + "/3")), place.folder});
  }
  std::vector<Zip> on;
  std::string signature = files_ + (pack_ ? "\n8 packed\n" : "\n8\n");  // the number goes up when BuildModOverlay's list changes
  if (const auto stamp = platform::StampOf(platform::JoinPath(files_, "../install.cfg")); stamp) signature += std::format("{}/{}\n", stamp->size, stamp->time);
  for (const launcher::ModChoice& c : choices_) {
    const auto it = zips.find(c.id);
    if (!c.enabled || it == zips.end()) continue;
    on.push_back(it->second);
    if (!it->second.loose) keep.insert(it->second.folder);
    signature += it->second.folder + "\n";
  }
  if (!on.empty()) keep.insert({"overlay", "pictures"});
  for (const platform::DirectoryEntry& e : platform::ListDirectory(cache_)) {
    if (!keep.contains(e.name) && !stop_) platform::RemovePath(platform::JoinPath(cache_, e.name));
  }
  if (on.empty()) return;

  std::vector<std::string> folders;
  games::common::ModOutfits outfits{OutfitRulesOf(gameId_), {}, {}, KeepShine};
  for (const Zip& z : on) {
    if (z.loose) {
      folders.push_back(FolderIn(z.path, "files"));
      outfits.folders.push_back({z.id, FolderIn(z.path, "outfits")});
      outfits.boards.push_back({z.id, FolderIn(z.path, "boards")});
      continue;
    }
    const std::string folder = platform::JoinPath(cache_, z.folder);
    folders.push_back(platform::JoinPath(folder, "files"));
    outfits.folders.push_back({z.id, platform::JoinPath(folder, "outfits")});
    outfits.boards.push_back({z.id, platform::JoinPath(folder, "boards")});
    if (platform::PathExists(folder)) continue;
    if (!platform::CreateDirectories(cache_)) return void(error_ = "The folder for unpacked mods can't be made.");
    if (!Unpack(z.path, z.name, folder)) return;
  }
  if (stop_) return;

  // What they change stays the same until one of them, their order or the install does.
  const std::string overlay = platform::JoinPath(cache_, "overlay"), list = platform::JoinPath(overlay, "files.txt"), signed_ = platform::JoinPath(overlay, "made_for.txt");
  std::vector<u8> had;
  if (platform::ReadFile(signed_, had) && std::string(had.begin(), had.end()) == signature && platform::PathExists(list)) {
    list_ = list;
    log::Info("Mods: {} on, as last time", on.size());
    return;
  }
  Say("Putting them in order");
  platform::RemovePath(overlay);
  games::common::ModOverlay result;
  std::string why = "its folder can't be made";
  if (!platform::CreateDirectories(overlay) || !games::common::BuildModOverlay(files_, folders, overlay, result, why, &stop_, &outfits)) return void(error_ = std::format("The game's files couldn't be changed: {}.", why));
  for (const std::string& note : result.notes) log::Warn("Mods: {}", note);
  log::Info("Mods: {} on, {} files, {} pictures, {} outfits and {} boards, made ready in {:.2f} s", on.size(), result.files, result.pictures, result.outfits, result.boards, std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
  if (pack_ && !PackPictures(list)) return;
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
      if (!m.fault.empty() || m.gameId != game || !m.onlyLooks || ("\n" + wanted).find("\n" + m.id + "\n") == std::string::npos) continue;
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
      found.emplace(m.id, On{game, {m.id, FolderIn(folder, "outfits")}, {m.id, FolderIn(folder, "boards")}});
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
          online::ModOutfit outfit{.id = idOf(o.id, '%'), .character = o.character, .name = o.name, .pictures = {}, .clothes = o.wears};
          for (const auto& [texture, png] : o.pictures) outfit.pictures.emplace(texture->name, png);
          for (const auto& [texture, png] : o.painted) outfit.pictures.emplace(texture, png);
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

}  // namespace ssx::app
