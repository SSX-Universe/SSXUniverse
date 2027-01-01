#include "ssx/launcher/mod_library.h"

#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/render/utf8.h"
#include "ssx/vfs/file_set.h"
#include "ssx/vfs/zip_writer.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <set>
#include <utility>

namespace ssx::launcher {
namespace {

constexpr double kFormat = 2;                  // of mod.json: since 2 its pictures are as people see them
constexpr u64 kMostJson = 64 * 1024;
constexpr u64 kMostPicture = 8 * 1024 * 1024;  // of a PNG as it is in the zip
constexpr size_t kMostTags = 8, kMostTag = 20, kMostNeeds = 16;
constexpr u64 kMostTable = 16 * 1024 * 1024;  // of texts or songs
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

// Whether a file of a mod's can only be what a texture looks like: a texture file, one of its pictures by its number
// ("files/data/textures/hud/0003.png"), or one of a pack.
bool IsTexture(const std::string& name) {
  const std::string file = name.substr(name.rfind('/') + 1);
  if (name.starts_with("replacements/")) return file.ends_with(".dds") || file.ends_with(".png");
  if (name.ends_with(".ssh")) return true;
  const size_t digits = file.find_first_not_of("0123456789");
  const std::string rest = file.substr(std::min(digits, file.size()));
  return digits > 0 && digits <= 6 && (rest == ".png" || rest == "_b.png" || rest == "_g.png") && std::count(name.begin(), name.end(), '/') > 1;
}

std::shared_ptr<const ModChanges> Sorted(ModChanges changes) {
  std::sort(changes.begin(), changes.end());
  changes.erase(std::unique(changes.begin(), changes.end()), changes.end());
  return std::make_shared<const ModChanges>(std::move(changes));
}

constexpr const char* kAdding = "adding.part";  // what is being copied into a mods folder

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
    constexpr std::pair<const char*, ModKind> kKinds[] = {{"outfit", ModKind::Outfit}, {"board", ModKind::Board}, {"music", ModKind::Music}, {"level", ModKind::Level}, {"texture", ModKind::Texture}};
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
  if (const JsonValue* needs = json.Find("requires")) {
    for (const JsonValue& n : needs->items) {
      if (n.type == JsonValue::Type::String && IsModId(n.text) && n.text != m.id && m.requires_.size() < kMostNeeds) m.requires_.push_back(n.text);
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
  m.trueColours = format->number >= 2;
  if (!hasId) return bad("Its mod.json has no \"id\" that can be used: small letters, digits, dots and dashes.");
  if (!json.Text("name") || say("name", 64).empty()) return bad("Its mod.json has no \"name\".");
  if (m.gameId.empty()) return bad("Its mod.json doesn't say which \"game\" it is for.");
  return true;
}

}  // namespace

bool IsModProgram(const std::string& name) {
  const std::string lower = Lower(name);
  for (const char* end : {".exe", ".dll", ".com", ".scr", ".bat", ".cmd", ".ps1", ".vbs", ".msi", ".lnk", ".so", ".dylib"}) {
    if (lower.ends_with(end)) return true;
  }
  return false;
}

const char* ModKindName(ModKind kind) {
  switch (kind) {
    case ModKind::Outfit: return "Outfit";
    case ModKind::Board: return "Board";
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

int BaseOrder(const WorkshopMod& mod) {
  const auto tagged = [&](const char* tag) { return std::any_of(mod.tags.begin(), mod.tags.end(), [&](const std::string& t) { return Lower(t) == Lower(tag); }); };
  return tagged(kXboxTag) ? 0 : tagged(kTexturePackTag) ? 1 : 2;
}

void ArrangeMods(std::vector<WorkshopMod>& mods, const std::string& gameId, const std::vector<ModChoice>& chosen) {
  std::vector<WorkshopMod> own;
  std::vector<size_t> places;
  for (size_t i = 0; i < mods.size(); ++i) {
    if (mods[i].gameId == gameId) places.push_back(i), own.push_back(std::move(mods[i]));
  }
  // New ones that others go over get their place at the top, after those of their kind there.
  std::vector<ModChoice> choices = chosen;
  std::vector<const WorkshopMod*> base;
  for (const WorkshopMod& m : own) {
    if (BaseOrder(m) < 2 && m.fault.empty() && std::none_of(choices.begin(), choices.end(), [&](const ModChoice& c) { return c.id == m.id; })) base.push_back(&m);
  }
  std::sort(base.begin(), base.end(), [](const WorkshopMod* a, const WorkshopMod* b) { return std::pair(BaseOrder(*a), Lower(a->name)) < std::pair(BaseOrder(*b), Lower(b->name)); });
  for (const WorkshopMod* m : base) {
    size_t at = 0;
    for (size_t i = 0; i < choices.size(); ++i) {
      const auto it = std::find_if(own.begin(), own.end(), [&](const WorkshopMod& o) { return o.id == choices[i].id; });
      if (it == own.end()) continue;  // gone
      if (BaseOrder(*it) > BaseOrder(*m)) break;
      at = i + 1;
    }
    choices.insert(choices.begin() + static_cast<std::ptrdiff_t>(at), {m->id, false});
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

std::string NewModId(std::string_view author, std::string_view name) {
  const auto part = [](std::string_view s) {
    std::string out;
    u32 other = 0;
    for (const char c : Lower(s)) {
      if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += c;
      else if (!out.empty() && out.back() != '-') out += '-';
      if (static_cast<u8>(c) >= 0x80) other = (other ^ static_cast<u8>(c)) * 16777619u + 1;
    }
    out = out.substr(0, 40);
    while (out.ends_with('-')) out.pop_back();
    if (other != 0 || out.empty()) out += std::format("{}{:x}", out.empty() ? "" : "-", other & 0xFFFFFF);  // of letters that an id can't have
    return out;
  };
  return part(author).substr(0, 14) + "." + part(name);
}

bool WriteMod(const std::string& path, const NewMod& mod) {
  std::string tags;
  for (const std::string& t : mod.tags) tags += (tags.empty() ? "" : ", ") + JsonQuoted(t);
  std::string json = std::format("{{\n  \"format\": 1,\n  \"id\": {},\n  \"game\": {},\n  \"name\": {},\n", JsonQuoted(mod.id), JsonQuoted(mod.gameId), JsonQuoted(mod.name));
  if (!mod.author.empty()) json += std::format("  \"author\": {},\n", JsonQuoted(mod.author));
  json += std::format("  \"type\": {},\n  \"tags\": [{}],\n  \"description\": {}\n}}\n", JsonQuoted(mod.type), tags, JsonQuoted(mod.description));
  vfs::ZipWriter zip;
  bool good = zip.Open(path) && zip.Add("mod.json", {reinterpret_cast<const u8*>(json.data()), json.size()});
  if (!mod.icon.empty()) good = good && zip.Add("icon.png", mod.icon);
  if (!mod.picture.empty()) good = good && zip.Add("picture.png", mod.picture);
  for (const auto& [name, bytes] : mod.files) good = good && zip.Add(name, bytes);
  return good && zip.Close();
}

bool AddToMod(const std::string& from, const std::string& path, const std::string& folder, const std::vector<std::pair<std::string, std::vector<u8>>>& files) {
  constexpr u64 kMost = u64{256} << 20;  // of one file
  vfs::ZipReader zip;
  std::string why;
  if (files.empty() || !zip.Open(from, why)) return false;
  const auto& entries = zip.Entries();
  // All of it can be in one folder.
  std::string top;
  for (const auto& e : entries) {
    if (Lower(e.name).ends_with("mod.json") && std::count(e.name.begin(), e.name.end(), '/') <= 1) top = e.name.substr(0, e.name.size() - 8);
    if (Lower(e.name) == "mod.json") break;
  }
  const auto in = [&](const std::string& name, const std::string& where) { return Lower(name).starts_with(Lower(top + where)); };
  std::string to = folder;
  bool replaces = false;
  std::vector<u8> bytes;
  for (int n = 2;; ++n) {
    const auto there = std::find_if(entries.begin(), entries.end(), [&](const auto& e) { return in(e.name, to); });
    if (there == entries.end()) break;
    // The first of the new ones says what it is.
    const std::string details = to + files.front().first.substr(folder.size());
    const auto same = std::find_if(entries.begin(), entries.end(), [&](const auto& e) { return Lower(e.name) == Lower(top + details); });
    if (same != entries.end() && zip.Read(*same, kMostJson, bytes) && bytes == files.front().second) {
      replaces = true;
      break;
    }
    to = std::format("{} {}/", folder.substr(0, folder.size() - 1), n);
  }
  vfs::ZipWriter out;
  bool good = out.Open(path);
  for (const auto& e : entries) {
    if (!good) break;
    if (e.name.ends_with('/') || (replaces && in(e.name, to))) continue;
    good = zip.Read(e, kMost, bytes) && out.Add(e.name, bytes);
  }
  for (const auto& [name, file] : files) good = good && out.Add(top + to + name.substr(folder.size()), file);
  return good && out.Close();
}

std::vector<ModPlace> FindMods(const std::string& folder) {
  std::vector<ModPlace> places;
  for (const platform::DirectoryEntry& e : platform::ListDirectory(folder)) {
    if (e.name.starts_with('.') || (!e.isDirectory && !Lower(e.name).ends_with(".zip")) || e.name == kAdding) continue;
    ModPlace place{platform::JoinPath(folder, e.name), e.name, e.isDirectory, std::format("{}/{}/{}", e.name, e.size, e.modifiedUnix)};
    if (e.isDirectory) {
      std::string all;
      vfs::WalkFolder(place.path, [&](const std::string& name, const platform::DirectoryEntry& file) { all += std::format("{}/{}/{}\n", name, file.size, file.modifiedUnix); });
      u64 hash = 14695981039346656037ull;  // FNV-1a
      for (const char c : all) hash = (hash ^ static_cast<u8>(c)) * 1099511628211ull;
      place.stamp = std::format("{}/{:016x}", e.name, hash);
    }
    places.push_back(std::move(place));
  }
  std::sort(places.begin(), places.end(), [](const ModPlace& a, const ModPlace& b) { return a.folder != b.folder ? a.folder : a.name < b.name; });
  return places;
}

WorkshopMod ReadMod(const std::string& path) {
  WorkshopMod m;
  m.file = platform::FileName(path);
  m.id = "zip:" + m.file;  // no mod's id: it can't be mistaken for one
  m.name = Clean(m.file, 64);
  vfs::FileSet zip;
  m.folder = platform::IsDirectory(path);
  if (!zip.Open(path, m.fault)) return m;

  // At the top, or all in one folder of the zip.
  std::string top;
  const auto find = [&](const std::string& name) -> const vfs::ZipReader::Entry* {
    for (const auto& e : zip.Entries()) {
      if (Lower(e.name) == Lower(top) + name) return &e;
    }
    return nullptr;
  };
  if (!m.folder && !find("mod.json") && !zip.Entries().empty()) {
    const std::string& first = zip.Entries().front().name;
    if (const size_t slash = first.find('/'); slash != std::string::npos) top = first.substr(0, slash + 1);
    if (!std::all_of(zip.Entries().begin(), zip.Entries().end(), [&](const auto& e) { return e.name.starts_with(top); })) top.clear();
  }
  const vfs::ZipReader::Entry* const details = find("mod.json");
  if (!details && zip.Find("ModInfo.json")) return m.fault = "It is made for SSX Mod Manager. Drop it on this window to have it converted.", m;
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
  m.onlyLooks = true;
  ModChanges changes;
  std::vector<std::string> pictures;
  bool levels = false, untagged = false;
  const bool pack = std::any_of(m.tags.begin(), m.tags.end(), [](const std::string& t) { return Lower(t) == Lower(kTexturePackTag); });
  for (const auto& e : zip.Entries()) {
    const std::string name = Lower(e.name);
    if (!name.starts_with(Lower(top))) continue;
    const std::string within = name.substr(top.size()), kind = within.substr(0, within.find('/') + 1);
    if (kind != "files/" && kind != "outfits/" && kind != "boards/" && kind != "levels/" && kind != "replacements/") continue;
    if (kind == "replacements/" && !pack) {
      untagged = true;
      continue;
    }
    m.files += IsModProgram(name) ? 0 : 1;
    if (kind == "replacements/") pictures.push_back(within.substr(within.rfind('/') + 1));
    if (kind == "files/" && !IsModProgram(name)) {
      const std::string file = within.substr(kind.size());
      if (!file.ends_with(".csv") && !file.ends_with(".add.inf")) changes.push_back(ChangedPlace(file));
      else if (zip.Read(e, kMostTable, bytes)) std::ranges::copy(ChangedWithin(file, {reinterpret_cast<const char*>(bytes.data()), bytes.size()}), std::back_inserter(changes));
    }
    if (kind == "levels/") m.levels += within.ends_with("/level.json") ? 1 : 0, levels = true;
    else if (kind == "outfits/" || kind == "boards/") m.wears = true;
    else if (IsTexture(within)) m.textures = true;
    else if (kind == "files/") m.onlyLooks = false;
  }
  m.onlyLooks = m.onlyLooks && !levels && (m.wears || m.textures);
  m.changes = Sorted(std::move(changes));
  m.pack = !pictures.empty();
  if (untagged && m.files == 0) m.fault = "It only has pictures by PCSX2's names, which SSX Universe takes from texture packs alone. Add the pack as it was made for the emulator.";
  if (m.pack) m.unplaced = std::make_shared<const std::vector<std::string>>(std::move(pictures));
  return m;
}

ModLibrary::ModLibrary(std::string root, std::vector<std::string> gameIds, ConvertMod convert, PlacePictures place)
    : root_(std::move(root)), gameIds_(std::move(gameIds)), convert_(std::move(convert)), place_(std::move(place)) {
  thread_ = std::thread([this] { Work(); });
}

ModLibrary::~ModLibrary() {
  {
    const std::lock_guard lock(mutex_);
    stop_ = true, stopAhead_ = true;
  }
  wake_.notify_all();
  thread_.join();
  if (ahead_.valid()) ahead_.wait();
}

std::string ModLibrary::FolderOf(const std::string& gameId) const { return platform::JoinPath(root_, gameId); }

void ModLibrary::Ask(Job job) {
  {
    const std::lock_guard lock(mutex_);
    jobs_.push_back(std::move(job));
  }
  wake_.notify_all();
}

void ModLibrary::SetInstalls(std::map<std::string, std::string> files) {
  const std::lock_guard lock(mutex_);
  installs_ = std::move(files);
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
    if (job.what != Job::What::Refresh) StopAhead();  // it may have the file open
    if (job.what == Job::What::Refresh) {
      done.mods = List();
    } else if (job.what == Job::What::Add) {
      done = AddNow(job);
    } else {
      const std::string path = platform::JoinPath(FolderOf(job.gameId), job.file);
      done.mod.gameId = job.gameId, done.mod.file = job.file;
      done.what = !platform::IsDirectory(path) && platform::RemovePath(path) ? Done::What::Removed : Done::What::NotRemoved;
      done.why = "The file couldn't be deleted. Another program may have it open.";
    }
    const std::vector<WorkshopMod> listed = job.what == Job::What::Refresh ? done.mods : std::vector<WorkshopMod>{};
    lock.lock();
    done_.push_back(std::move(done));
    lock.unlock();
    if (Done more; Place(listed)) {  // the list is shown meanwhile
      more.mods = List();
      lock.lock();
      done_.push_back(std::move(more));
      lock.unlock();
    }
    lock.lock();
  }
}

std::vector<WorkshopMod> ModLibrary::List() {
  std::vector<WorkshopMod> mods;
  std::map<std::string, WorkshopMod> now;
  for (const std::string& gameId : gameIds_) {
    std::map<std::string, std::string> ids;  // with the file each is in
    for (const ModPlace& place : FindMods(FolderOf(gameId))) {
      const std::string& path = place.path;
      const std::string stamp = gameId + "/" + place.stamp;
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

void ModLibrary::StopAhead() {
  if (!ahead_.valid()) return;
  stopAhead_ = true;
  ahead_.get();
  stopAhead_ = false;
}

bool ModLibrary::Place(const std::vector<WorkshopMod>& mods) {
  bool any = false;
  std::vector<std::array<std::string, 4>> later;  // game, its files, the pack and its stamp
  const bool busy = ahead_.valid() && ahead_.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
  for (const WorkshopMod& m : mods) {
    if (!place_ || stop_ || !m.pack || !m.unplaced || !m.fault.empty()) continue;
    const auto compares = [&](const WorkshopMod& o) { return o.gameId == m.gameId && o.file != m.file && o.textures && o.fault.empty(); };
    // Without another to compare it with it is only looked through ahead, so that the first start with it doesn't have to wait.
    const bool ahead = std::none_of(mods.begin(), mods.end(), compares);
    if (ahead) {
      const std::lock_guard lock(mutex_);
      if (placed_.contains(m.stamp)) continue;
    }
    std::string files;
    {
      const std::lock_guard lock(mutex_);
      if (const auto it = installs_.find(m.gameId); it != installs_.end()) files = it->second;
    }
    const auto own = read_.find(platform::JoinPath(FolderOf(m.gameId), m.file));
    if (files.empty() || own == read_.end()) continue;
    if (ahead) {
      if (!busy) later.push_back({m.gameId, files, own->first, m.stamp});
      continue;
    }
    const std::vector<std::string> places = place_(m.gameId, files, own->first, stop_);
    if (stop_) break;
    ModChanges changes = own->second.changes ? *own->second.changes : ModChanges{};
    for (const std::string& path : places) changes.push_back(ChangedPlace(path));
    own->second.changes = Sorted(std::move(changes));
    own->second.unplaced = nullptr;
    any = true;
  }
  if (!later.empty() && !stop_) {
    StopAhead();  // it is done
    ahead_ = std::async(std::launch::async, [this, later = std::move(later)] {
      for (const auto& [gameId, files, pack, stamp] : later) {
        if (stopAhead_) return;
        place_(gameId, files, pack, stopAhead_);
        const std::lock_guard lock(mutex_);
        if (!stopAhead_) placed_.insert(stamp);
      }
    });
  }
  return any && !stop_;
}

bool ModLibrary::Copy(const std::string& from, const std::string& to) {
  if (platform::IsDirectory(from)) {
    bool good = platform::CreateDirectories(to);
    vfs::WalkFolder(from, [&](const std::string& name, const platform::DirectoryEntry&) {
      const std::string file = platform::JoinPath(to, name);
      good = good && platform::CreateDirectories(file.substr(0, file.find_last_of("/\\"))) && Copy(platform::JoinPath(from, name), file);
    });
    return good;
  }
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
  // One of another kind is turned into a zip of ours first, which then takes its place.
  std::string from = job.path;
  const std::string converted = platform::JoinPath(root_, kAdding);
  struct Tidy {
    const std::string& file;
    ~Tidy() { platform::RemovePath(file); }
  } tidy{converted};
  if (convert_ && platform::CreateDirectories(root_)) {
    std::map<std::string, std::string> installs;
    {
      const std::lock_guard lock(mutex_);
      installs = installs_;
    }
    const Conversion made = convert_(job.path, converted, done.why, [this](float far) {
      converted_ = far;
      const std::lock_guard lock(mutex_);
      return !stop_;
    }, installs);
    converted_ = 0.0f;
    if (made == Conversion::Refused) return done;
    if (made == Conversion::Converted) from = converted;
  }
  done.mod = ReadMod(from);
  if (!done.mod.fault.empty()) return done.why = done.mod.fault, done;
  if (from == converted) {  // under its name, as far as a file can have it
    done.mod.file = done.mod.name;
    std::erase_if(done.mod.file, [](char c) { return static_cast<u8>(c) < 32 || std::string_view("/\\:*?\"<>|").find(c) != std::string_view::npos; });
    while (done.mod.file.ends_with('.') || done.mod.file.ends_with(' ')) done.mod.file.pop_back();
    done.mod.file = (done.mod.file.empty() ? done.mod.id : done.mod.file) + ".zip";
  }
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
    if (m.folder) return done.why = std::format("You have it as a folder already, {}. Take that out of the mods folder first.", Clean(m.file, 64)), done;
    older.push_back(path);
    if (m.fault.empty()) done.had = m.version;
  }
  if (!older.empty() && !job.replace) return done.what = Done::What::Exists, done;

  const std::string part = platform::JoinPath(folder, kAdding);
  platform::RemovePath(part);  // of a copy that was cut off
  if (from == converted ? !platform::RenamePath(from, part) : !Copy(from, part)) {
    platform::RemovePath(part);
    return done.why = "It couldn't be copied into the mods folder. Is the disk full?", done;
  }
  // Under its own name, or with a number when another mod has that.
  std::string name = done.mod.file;
  for (const std::string& path : older) names.erase(Lower(platform::FileName(path)));
  const std::string stem = done.mod.folder ? name : name.substr(0, name.size() - 4);
  for (int n = 2; names.contains(Lower(name)); ++n) name = std::format("{} ({}){}", stem, n, done.mod.folder ? "" : ".zip");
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
