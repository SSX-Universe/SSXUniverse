#include "ssx/launcher/mod_library.h"

#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/render/utf8.h"
#include "ssx/vfs/zip_reader.h"

#include <algorithm>
#include <format>
#include <set>
#include <utility>

namespace ssx::launcher {
namespace {

constexpr double kFormat = 1;                  // of mod.json
constexpr u64 kMostJson = 64 * 1024;
constexpr u64 kMostPicture = 8 * 1024 * 1024;  // of a PNG as it is in the zip
constexpr size_t kMostTags = 8, kMostTag = 20;
const char* const kGames[] = {"ssx", "tricky", "ssx3", "ontour", "blur", "ssx2012"};

std::string Lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  return out;
}

// Text from a mod as it can be shown: on one line, without what can't be drawn, and not longer than `most` letters.
std::string Clean(std::string_view text, size_t most) {
  std::string out;
  size_t letters = 0;
  bool gap = false;
  for (size_t i = 0; i < text.size() && letters < most;) {
    const size_t from = i;
    const char32_t c = render::DecodeUtf8(text, i);
    // Spaces of all kinds become one; marks that turn the direction round or show nothing are left out.
    if (c <= 0x20 || c == 0x7F || c == 0xA0) {
      gap = !out.empty();
      continue;
    }
    if (c == 0xFFFD || (c > 0x7F && c < 0xA0) || (c >= 0x200B && c <= 0x200F) || (c >= 0x2028 && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F) || c == 0xFEFF) continue;
    if (std::exchange(gap, false)) out += ' ', ++letters;
    out += text.substr(from, i - from);
    ++letters;
  }
  return out;
}

bool Runs(const std::string& name) {
  const std::string lower = Lower(name);
  for (const char* end : {".exe", ".dll", ".com", ".scr", ".bat", ".cmd", ".ps1", ".vbs", ".msi", ".lnk", ".so", ".dylib"}) {
    if (lower.ends_with(end)) return true;
  }
  return false;
}

// What of mod.json there is goes into `m`; false with m.fault if it is of no use.
bool ReadDetails(std::string_view text, WorkshopMod& m) {
  JsonValue json;
  std::string error;
  const auto bad = [&](std::string why) { return m.fault = std::move(why), false; };
  if (!ParseJson(text, json, error)) return bad("Its mod.json can't be read, " + error + ".");
  if (json.type != JsonValue::Type::Object) return bad("Its mod.json has no details in it.");
  const auto say = [&](std::string_view name, size_t most) {
    const std::string* value = json.Text(name);
    return value ? Clean(*value, most) : std::string();
  };
  // As much as there is comes first, so that one that can't be used can still be told by its name.
  if (const std::string name = say("name", 64); !name.empty()) m.name = name;
  m.author = say("author", 64), m.version = say("version", 32), m.about = say("description", 1000);
  const std::string* const id = json.Text("id");
  const bool hasId = id && IsModId(*id);
  if (hasId) m.id = *id;
  const std::string* const game = json.Text("game");
  if (game && std::find(std::begin(kGames), std::end(kGames), *game) != std::end(kGames)) m.gameId = *game;
  if (const std::string* type = json.Text("type")) {
    constexpr std::pair<const char*, ModKind> kKinds[] = {{"outfit", ModKind::Outfit}, {"music", ModKind::Music}, {"level", ModKind::Level}, {"texture", ModKind::Texture}};
    for (const auto& [word, kind] : kKinds) {
      if (*type == word) m.kind = kind;
    }
  }
  if (const JsonValue* tags = json.Find("tags")) {
    for (const JsonValue& tag : tags->items) {
      const std::string word = tag.type == JsonValue::Type::String ? Clean(tag.text, kMostTag) : std::string();
      const auto same = [&](const std::string& t) { return Lower(t) == Lower(word); };
      if (!word.empty() && m.tags.size() < kMostTags && std::none_of(m.tags.begin(), m.tags.end(), same)) m.tags.push_back(word);
    }
  }
  if (const JsonValue* versions = json.Find("gameVersions")) {
    for (const JsonValue& v : versions->items) {
      if (v.type == JsonValue::Type::String) m.gameVersions.push_back(v.text);
    }
  }

  const JsonValue* const format = json.Find("format");
  if (!format || format->type != JsonValue::Type::Number || format->number < 1) return bad("Its mod.json doesn't say its \"format\".");
  if (format->number > kFormat) return bad("It needs a newer version of SSX Universe.");
  if (!hasId) return bad("Its mod.json has no \"id\" that can be used: small letters, digits, dots and dashes.");
  if (!json.Text("name") || say("name", 64).empty()) return bad("Its mod.json has no \"name\".");
  if (m.gameId.empty()) return bad("Its mod.json doesn't say which \"game\" it is for.");
  return true;
}

}  // namespace

const char* ModKindName(ModKind kind) {
  switch (kind) {
    case ModKind::Outfit: return "Outfit";
    case ModKind::Music: return "Music";
    case ModKind::Level: return "Level";
    case ModKind::Texture: return "Textures";
    case ModKind::Other: break;
  }
  return "Other";
}

bool IsModId(std::string_view id) {
  const auto plain = [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); };
  return !id.empty() && id.size() <= 64 && plain(id.front()) && plain(id.back()) &&
         std::all_of(id.begin(), id.end(), [&](char c) { return plain(c) || c == '.' || c == '-'; });
}

void ArrangeMods(std::vector<WorkshopMod>& mods, const std::string& gameId, const std::vector<ModChoice>& choices) {
  std::vector<WorkshopMod> own;
  std::vector<size_t> places;
  for (size_t i = 0; i < mods.size(); ++i) {
    if (mods[i].gameId == gameId) places.push_back(i), own.push_back(std::move(mods[i]));
  }
  const auto place = [&](const WorkshopMod& m) {
    if (!m.fault.empty()) return choices.size() + 1;
    return static_cast<size_t>(std::find_if(choices.begin(), choices.end(), [&](const ModChoice& c) { return c.id == m.id; }) - choices.begin());
  };
  for (WorkshopMod& m : own) {
    const size_t at = place(m);
    m.enabled = at < choices.size() && choices[at].enabled;
  }
  std::stable_sort(own.begin(), own.end(), [&](const WorkshopMod& a, const WorkshopMod& b) {
    const size_t x = place(a), y = place(b);
    if (x != y) return x < y;
    const std::string p = Lower(a.name), q = Lower(b.name);
    return p != q ? p < q : a.file < b.file;
  });
  for (size_t i = 0; i < own.size(); ++i) mods[places[i]] = std::move(own[i]);
}

std::vector<ModChoice> ChoicesOf(const std::vector<WorkshopMod>& mods, const std::string& gameId) {
  std::vector<ModChoice> choices;
  for (const WorkshopMod& m : mods) {
    if (m.gameId == gameId && m.fault.empty() && IsModId(m.id)) choices.push_back({m.id, m.enabled});
  }
  return choices;
}

WorkshopMod ReadMod(const std::string& zipPath) {
  WorkshopMod m;
  m.file = platform::FileName(zipPath);
  m.id = "zip:" + m.file;  // no mod's id: it can't be mistaken for one
  m.name = Clean(m.file, 64);
  vfs::ZipReader zip;
  if (!zip.Open(zipPath, m.fault)) return m;

  // At the top, or all in one folder.
  std::string top;
  const auto find = [&](const std::string& name) -> const vfs::ZipReader::Entry* {
    for (const auto& e : zip.Entries()) {
      if (Lower(e.name) == Lower(top) + name) return &e;
    }
    return nullptr;
  };
  if (!find("mod.json") && !zip.Entries().empty()) {
    const std::string& first = zip.Entries().front().name;
    if (const size_t slash = first.find('/'); slash != std::string::npos) top = first.substr(0, slash + 1);
    if (!std::all_of(zip.Entries().begin(), zip.Entries().end(), [&](const auto& e) { return e.name.starts_with(top); })) top.clear();
  }
  const vfs::ZipReader::Entry* const details = find("mod.json");
  if (!details) return m.fault = "There is no mod.json in it, so it isn't a mod for SSX Universe.", m;
  std::vector<u8> bytes;
  if (!zip.Read(*details, kMostJson, bytes)) return m.fault = "Its mod.json is damaged or too big.", m;
  if (!ReadDetails({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, m)) return m;

  const auto picture = [&](const char* name) -> std::shared_ptr<const std::vector<u8>> {
    const vfs::ZipReader::Entry* const e = find(name);
    if (!e) return nullptr;
    auto png = std::make_shared<std::vector<u8>>();
    if (zip.Read(*e, kMostPicture, *png)) return png;
    log::Warn("Mod {}: its {} is damaged or too big", m.id, name);
    return nullptr;
  };
  m.iconPng = picture("icon.png");
  m.picturePng = picture("picture.png");
  const std::string files = Lower(top) + "files/";
  for (const auto& e : zip.Entries()) m.files += Lower(e.name).starts_with(files) && !Runs(e.name) ? 1 : 0;
  return m;
}

ModLibrary::ModLibrary(std::string root, std::vector<std::string> gameIds) : root_(std::move(root)), gameIds_(std::move(gameIds)) {
  thread_ = std::thread([this] { Work(); });
}

ModLibrary::~ModLibrary() {
  {
    const std::lock_guard lock(mutex_);
    stop_ = true;
  }
  wake_.notify_all();
  thread_.join();
}

std::string ModLibrary::FolderOf(const std::string& gameId) const { return platform::JoinPath(root_, gameId); }

void ModLibrary::Ask(Job job) {
  {
    const std::lock_guard lock(mutex_);
    jobs_.push_back(std::move(job));
  }
  wake_.notify_all();
}

void ModLibrary::Refresh() {
  if (!std::exchange(refreshing_, true)) Ask({.what = Job::What::Refresh});
}
void ModLibrary::Add(const std::string& path, bool replace) {
  ++adding_;
  Ask({.what = Job::What::Add, .path = path, .replace = replace});
}
void ModLibrary::Remove(const std::string& gameId, const std::string& file) { Ask({.what = Job::What::Remove, .gameId = gameId, .file = file}); }

std::vector<ModLibrary::Done> ModLibrary::Take() {
  std::vector<Done> done;
  {
    const std::lock_guard lock(mutex_);
    done.swap(done_);
  }
  for (const Done& d : done) {
    if (d.what == Done::What::Listed) refreshing_ = false;
    else if (d.what == Done::What::Added || d.what == Done::What::Exists || d.what == Done::What::Refused) --adding_;
  }
  return done;
}

void ModLibrary::Work() {
  std::unique_lock lock(mutex_);
  for (;;) {
    wake_.wait(lock, [&] { return stop_ || !jobs_.empty(); });
    if (stop_) return;
    const Job job = std::move(jobs_.front());
    jobs_.pop_front();
    lock.unlock();
    Done done;
    if (job.what == Job::What::Refresh) {
      done.mods = List();
    } else if (job.what == Job::What::Add) {
      done = AddNow(job);
    } else {
      const std::string path = platform::JoinPath(FolderOf(job.gameId), job.file);
      done.mod.gameId = job.gameId, done.mod.file = job.file;
      done.what = platform::RemovePath(path) ? Done::What::Removed : Done::What::NotRemoved;
      done.why = "The file couldn't be deleted. Another program may have it open.";
    }
    lock.lock();
    done_.push_back(std::move(done));
  }
}

std::vector<WorkshopMod> ModLibrary::List() {
  std::vector<WorkshopMod> mods;
  std::map<std::string, WorkshopMod> now;
  for (const std::string& gameId : gameIds_) {
    std::vector<platform::DirectoryEntry> files = platform::ListDirectory(FolderOf(gameId));
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return a.name < b.name; });
    std::map<std::string, std::string> ids;  // with the file each is in
    for (const platform::DirectoryEntry& file : files) {
      if (file.isDirectory || !Lower(file.name).ends_with(".zip")) continue;
      const std::string path = platform::JoinPath(FolderOf(gameId), file.name);
      const std::string stamp = std::format("{}/{}/{}/{}", gameId, file.name, file.size, file.modifiedUnix);
      const auto had = read_.find(path);
      WorkshopMod m = had != read_.end() && had->second.stamp == stamp ? had->second : ReadMod(path);
      m.stamp = stamp;
      now[path] = m;
      if (m.fault.empty() && m.gameId != gameId) m.fault = "It is for another game, so it belongs in that game's folder.";
      if (const auto [first, fresh] = ids.emplace(m.id, m.file); !fresh && m.fault.empty()) {
        m.fault = std::format("It is there twice: {} is the same mod.", Clean(first->second, 64));
      }
      if (!m.fault.empty()) m.id = "zip:" + m.file;  // two can have the same
      m.gameId = gameId;
      mods.push_back(std::move(m));
    }
  }
  read_ = std::move(now);
  return mods;
}

bool ModLibrary::Copy(const std::string& from, const std::string& to) {
  platform::FileReader in;
  platform::FileWriter out;
  if (!in.Open(from) || !out.Open(to)) return false;
  std::vector<u8> part(1024 * 1024);
  for (u64 at = 0; at < in.Size(); at += part.size()) {
    part.resize(static_cast<size_t>(std::min<u64>(part.size(), in.Size() - at)));
    if (!in.ReadAt(at, part.data(), part.size()) || !out.Write(part.data(), part.size())) return false;
    const std::lock_guard lock(mutex_);
    if (stop_) return false;
  }
  return out.Close();
}

ModLibrary::Done ModLibrary::AddNow(const Job& job) {
  Done done;
  done.path = job.path;
  done.what = Done::What::Refused;
  done.mod = ReadMod(job.path);
  if (!done.mod.fault.empty()) return done.why = done.mod.fault, done;
  if (std::find(gameIds_.begin(), gameIds_.end(), done.mod.gameId) == gameIds_.end()) return done.why = "Its game isn't in SSX Universe yet.", done;

  const std::string folder = FolderOf(done.mod.gameId);
  if (!platform::CreateDirectories(folder)) return done.why = "The mods folder can't be made: " + folder, done;
  std::vector<std::string> older;  // the same mod, as it is there
  std::set<std::string> names;
  const auto unify = [](std::string p) {
    std::replace(p.begin(), p.end(), '\\', '/');
    return Lower(p);
  };
  for (const WorkshopMod& m : List()) {
    if (m.gameId != done.mod.gameId) continue;
    const std::string path = platform::JoinPath(folder, m.file);
    names.insert(Lower(m.file));
    if (unify(path) == unify(job.path)) return done.what = Done::What::Added, done;  // dragged out of the folder itself
    if (read_[path].id != done.mod.id) continue;
    older.push_back(path);
    if (m.fault.empty()) done.had = m.version;
  }
  if (!older.empty() && !job.replace) return done.what = Done::What::Exists, done;

  const std::string part = platform::JoinPath(folder, "adding.part");
  if (!Copy(job.path, part)) {
    platform::RemovePath(part);
    return done.why = "It couldn't be copied into the mods folder. Is the disk full?", done;
  }
  // Under its own name, or with a number when another mod has that.
  std::string name = done.mod.file;
  for (const std::string& path : older) names.erase(Lower(platform::FileName(path)));
  const std::string stem = Lower(name).ends_with(".zip") ? name.substr(0, name.size() - 4) : name;
  for (int n = 2; names.contains(Lower(name)); ++n) name = std::format("{} ({}).zip", stem, n);
  const std::string to = platform::JoinPath(folder, name);
  if (!platform::RenamePath(part, to)) {
    platform::RemovePath(part);
    return done.why = "It couldn't be put into the mods folder. Another program may have the one that is there open.", done;
  }
  for (const std::string& path : older) {  // only now that the new one is there
    if (Lower(path) != Lower(to) && !platform::RemovePath(path)) log::Warn("The older {} couldn't be deleted", path);
  }
  log::Info("Mod {} {} added to {}", done.mod.id, done.mod.version, folder);
  done.mod.file = name;
  done.what = Done::What::Added;
  return done;
}

}  // namespace ssx::launcher
