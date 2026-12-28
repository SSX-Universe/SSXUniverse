#include "mod_files.h"

#include "ssx/core/log.h"
#include "ssx/games/common/loc.h"
#include "ssx/games/common/manager_mod.h"
#include "ssx/games/common/mod_overlay.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/vfs/file_set.h"
#include "ssx/vfs/zip_reader.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <map>
#include <set>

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

ModsAhead::ModsAhead(std::string gameId, std::string versionId, std::vector<launcher::ModChoice> choices, std::string mods, std::string files, std::string cache)
    : gameId_(std::move(gameId)), versionId_(std::move(versionId)), choices_(std::move(choices)), mods_(std::move(mods)), files_(std::move(files)), cache_(std::move(cache)), doing_("...") {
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
  Say(std::format("Unpacking {}", name));
  vfs::ZipReader zip;
  std::string why;
  if (!zip.Open(path, why)) return error_ = std::format("{}: {}", name, why), false;
  const auto& entries = zip.Entries();
  // Beside its mod.json, which may be in one folder with everything else.
  std::string inside = "files/";
  for (const auto& e : entries) {
    if (Lower(e.name).ends_with("/mod.json") && std::count(e.name.begin(), e.name.end(), '/') == 1) inside = Lower(e.name.substr(0, e.name.find('/') + 1)) + "files/";
    if (Lower(e.name) == "mod.json") {
      inside = "files/";
      break;
    }
  }
  u64 whole = 0;
  for (const auto& e : entries) whole += e.size;
  if (whole > kMostUnpacked) return error_ = std::format("{} is too big: it has {} GB in it.", name, whole >> 30), false;

  const std::string part = to + ".part";
  platform::RemovePath(part);
  u64 done = 0;
  std::vector<u8> bytes;
  for (const auto& e : entries) {
    if (stop_) break;
    done += e.size;
    if (!Lower(e.name).starts_with(inside) || launcher::IsModProgram(e.name)) continue;
    const std::string file = platform::JoinPath(part, e.name.substr(inside.size()));
    if (!zip.Read(e, kMostFile, bytes)) return platform::RemovePath(part), error_ = std::format("{}: {} in it is damaged or too big.", name, e.name), false;
    if (!platform::CreateDirectories(file.substr(0, file.find_last_of("/\\"))) || !platform::WriteFile(file, {reinterpret_cast<const char*>(bytes.data()), bytes.size()}))
      return platform::RemovePath(part), error_ = std::format("{} couldn't be unpacked. Is the disk full?", name), false;
    if (whole > 0) Say(std::format("Unpacking {} ({}%)", name, done * 100 / whole));
  }
  if (stop_) return platform::RemovePath(part), false;
  platform::CreateDirectories(part);  // one with no files at all
  if (!platform::RenamePath(part, to)) return platform::RemovePath(part), error_ = std::format("{} couldn't be unpacked.", name), false;
  return true;
}

void ModsAhead::Work() {
  const auto started = std::chrono::steady_clock::now();
  struct Zip {
    std::string path, name, folder;
    bool loose = false;  // a folder already: used where it is, so that who makes it sees a change at the next start
  };
  std::map<std::string, Zip> zips;
  std::set<std::string> keep;
  const bool any = std::any_of(choices_.begin(), choices_.end(), [](const launcher::ModChoice& c) { return c.enabled; });
  for (const launcher::ModPlace& place : any ? launcher::FindMods(mods_) : std::vector<launcher::ModPlace>{}) {
    const launcher::WorkshopMod m = launcher::ReadMod(place.path);
    const bool fits = m.gameVersions.empty() || std::find(m.gameVersions.begin(), m.gameVersions.end(), versionId_) != m.gameVersions.end();
    if (m.fault.empty() && m.gameId == gameId_ && fits) zips.emplace(m.id, Zip{place.path, m.name, std::format("{:016x}", Hash(place.stamp)), place.folder});
  }
  std::vector<Zip> on;
  std::string signature = files_ + "\n3\n";  // the number goes up when BuildModOverlay's list changes
  if (const auto stamp = platform::StampOf(platform::JoinPath(files_, "../install.cfg")); stamp) signature += std::format("{}/{}\n", stamp->size, stamp->time);
  for (const launcher::ModChoice& c : choices_) {
    const auto it = zips.find(c.id);
    if (!c.enabled || it == zips.end()) continue;
    on.push_back(it->second);
    if (!it->second.loose) keep.insert(it->second.folder);
    signature += it->second.folder + "\n";
  }
  if (!on.empty()) keep.insert("overlay");
  for (const platform::DirectoryEntry& e : platform::ListDirectory(cache_)) {
    if (!keep.contains(e.name) && !stop_) platform::RemovePath(platform::JoinPath(cache_, e.name));
  }
  if (on.empty()) return;

  std::vector<std::string> folders;
  for (const Zip& z : on) {
    if (z.loose) {
      std::string files = "files";
      for (const platform::DirectoryEntry& e : platform::ListDirectory(z.path)) {
        if (e.isDirectory && Lower(e.name) == "files") files = e.name;
      }
      folders.push_back(platform::JoinPath(z.path, files));
      continue;
    }
    folders.push_back(platform::JoinPath(cache_, z.folder));
    if (platform::PathExists(folders.back())) continue;
    if (!platform::CreateDirectories(cache_)) return void(error_ = "The folder for unpacked mods can't be made.");
    if (!Unpack(z.path, z.name, folders.back())) return;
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
  if (!platform::CreateDirectories(overlay) || !games::common::BuildModOverlay(files_, folders, overlay, result, why, &stop_)) return void(error_ = std::format("The game's files couldn't be changed: {}.", why));
  for (const std::string& note : result.notes) log::Warn("Mods: {}", note);
  log::Info("Mods: {} on, {} files and {} pictures, made ready in {:.2f} s", on.size(), result.files, result.pictures, std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
  platform::WriteFile(signed_, signature);
  list_ = list;
}

}  // namespace ssx::app
