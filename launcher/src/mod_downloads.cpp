#include "ssx/launcher/mod_downloads.h"

#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/core/sha256.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/http.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace ssx::launcher {
namespace {

constexpr u64 kLongestList = 4u << 20;    // of all sources together
constexpr size_t kMostMods = 20000;       // the same
constexpr size_t kMostSources = 200;
constexpr double kLargestMod = 2.0 * 1024 * 1024 * 1024;
constexpr u64 kLargestUnknown = 512u << 20;  // of one whose list doesn't say how large it is
constexpr size_t kMostPrograms = 4;

bool AllOf(std::string_view text, std::string_view letters) { return text.find_first_not_of(letters) == std::string_view::npos; }

// One line that shows as what it is: control characters become spaces, and it ends after `most` bytes, never within a letter.
std::string Line(const std::string* text, size_t most) {
  if (!text) return {};
  std::string out = *text;
  for (char& c : out) {
    if (static_cast<u8>(c) < 32 || c == 127) c = ' ';
  }
  if (out.size() > most) {
    while (most > 0 && (static_cast<u8>(out[most]) & 0xC0) == 0x80) --most;
    out.resize(most);
  }
  while (out.ends_with(' ')) out.pop_back();
  return out;
}

bool Fetchable(const std::string& url, bool thisMachine) {
  if (url.size() > 1000 || std::any_of(url.begin(), url.end(), [](char c) { return static_cast<u8>(c) <= 32 || static_cast<u8>(c) >= 127; })) return false;
  return url.starts_with("https://") || (thisMachine && url.starts_with("http://127.0.0.1:"));
}

ModKind KindOf(const std::string* type) {
  constexpr std::pair<const char*, ModKind> kKinds[] = {{"outfit", ModKind::Outfit}, {"board", ModKind::Board}, {"music", ModKind::Music}, {"level", ModKind::Level}, {"texture", ModKind::Texture}};
  for (const auto& [name, kind] : kKinds) {
    if (type && *type == name) return kind;
  }
  return ModKind::Other;
}

const ModImporter* ImporterOf(const std::vector<ModImporter>& importers, std::string_view kind) {
  const auto it = std::find_if(importers.begin(), importers.end(), [&](const ModImporter& i) { return i.kind == kind; });
  return it == importers.end() || kind.empty() ? nullptr : &*it;
}

bool ReadListed(const JsonValue& v, const ModCatalog& catalog, bool thisMachine, ListedMod& m) {
  const auto text = [](const std::string* t) { return t ? *t : std::string(); };
  m.source = text(v.Text("source")), m.id = text(v.Text("id")), m.gameId = text(v.Text("game"));
  m.name = Line(v.Text("name"), 128), m.author = Line(v.Text("author"), 128), m.version = Line(v.Text("version"), 40), m.about = Line(v.Text("description"), 2000), m.updated = Line(v.Text("updated"), 10);
  m.kind = KindOf(v.Text("type"));
  const JsonValue* const file = v.Find("file");
  const JsonValue* const size = file ? file->Find("size") : nullptr;
  const ModSource* const source = catalog.Source(m.source);
  if (!source || !file || !IsModId(m.id)) return false;
  const bool imported = !source->importer.empty();
  if (imported) {
    m.importer = source->importer, m.id = m.source + "." + m.id;
    if (!IsModId(m.id)) return false;  // too long
    if (const JsonValue* const programs = v.Find("for"); programs && programs->type == JsonValue::Type::Array) {
      for (const JsonValue& p : programs->items) {
        if (p.type == JsonValue::Type::String && m.madeFor.size() < kMostPrograms) m.madeFor.push_back(Line(&p.text, 40));
      }
    }
  }
  const bool open = imported && !size;
  if (!open && (!size || size->type != JsonValue::Type::Number || !(size->number >= 1.0) || size->number > kLargestMod || size->number != std::floor(size->number))) return false;
  m.size = open ? 0 : static_cast<u64>(size->number);
  if (m.picture = text(v.Text("picture")); !Fetchable(m.picture, thisMachine)) m.picture.clear();  // the mod is as good without
  m.url = text(file->Text("url")), m.sha256 = text(file->Text("sha256"));
  return IsModId(m.gameId) && !m.name.empty() && Fetchable(m.url, thisMachine) && (m.sha256.size() == 64 || (imported && m.sha256.empty())) && AllOf(m.sha256, "0123456789abcdef");
}

// The name a zip gets, which the player sees in the mods folder: as it is called where it is from, if any file can be called that.
std::string FileNameFor(const ListedMod& m) {
  std::string name = m.url.substr(m.url.find_last_of('/') + 1);
  const bool plain = name.size() > 4 && name.size() <= 120 && name.ends_with(".zip") && !name.starts_with('.') && AllOf(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.+-");
  return plain ? name : m.id + ".zip";
}

bool Same(const ListedMod& a, const ListedMod& b) { return a.source == b.source && a.id == b.id && a.gameId == b.gameId; }

}  // namespace

const ModSource* ModCatalog::Source(std::string_view id) const {
  const auto it = std::find_if(sources.begin(), sources.end(), [&](const ModSource& s) { return s.id == id; });
  return it == sources.end() ? nullptr : &*it;
}

bool ReadModCatalog(std::string_view json, bool thisMachine, ModCatalog& out, std::string& error, const std::vector<ModImporter>& importers) {
  out = {};
  JsonValue v;
  if (!ParseJson(json, v, error)) return false;
  const JsonValue *const format = v.Find("format"), *const sources = v.Find("sources"), *const mods = v.Find("mods");
  if (!format || format->number != 2.0) return error = "the list is in a form that this version doesn't know", false;
  if (!sources || sources->type != JsonValue::Type::Array || !mods || mods->type != JsonValue::Type::Array) return error = "the list isn't whole", false;
  std::vector<std::string> others;  // sources whose mods are for another program, and that nothing here can import: only the website has those
  for (const JsonValue& s : sources->items) {
    ModSource one{s.Text("id") ? *s.Text("id") : std::string(), Line(s.Text("name"), 64), s.Text("url") ? *s.Text("url") : std::string()};
    if (!IsModId(one.id) || one.name.empty() || out.Source(one.id) || out.sources.size() >= kMostSources) continue;
    if (const JsonValue* works = s.Find("works"); works && works->type == JsonValue::Type::Bool && !works->boolean) {
      if (const std::string* const kind = s.Text("import"); kind && ImporterOf(importers, *kind)) one.importer = *kind;
      if (one.importer.empty()) {
        others.push_back(std::move(one.id));
        continue;
      }
    }
    if (!one.url.empty() && !Fetchable(one.url, false)) one.url.clear();
    out.sources.push_back(std::move(one));
  }
  std::vector<std::string> keys;  // what is there already
  for (const JsonValue& m : mods->items) {
    if (const std::string* from = m.Text("source"); from && std::find(others.begin(), others.end(), *from) != others.end()) continue;
    ListedMod one;
    if (out.mods.size() >= kMostMods || !ReadListed(m, out, thisMachine, one)) {
      ++out.leftOut;
      continue;
    }
    if (const ModImporter* const importer = ImporterOf(importers, out.Source(one.source)->importer); importer && !importer->takes(one)) continue;
    keys.push_back(one.source + "/" + one.gameId + "/" + one.id);
    out.mods.push_back(std::move(one));
  }
  std::sort(keys.begin(), keys.end());
  if (std::adjacent_find(keys.begin(), keys.end()) != keys.end()) {  // of the same one twice, the first
    std::vector<ListedMod> once;
    std::vector<std::string> had;
    for (ListedMod& m : out.mods) {
      std::string key = m.source + "/" + m.gameId + "/" + m.id;
      const auto at = std::lower_bound(had.begin(), had.end(), key);
      if (at != had.end() && *at == key) {
        ++out.leftOut;
        continue;
      }
      had.insert(at, std::move(key));
      once.push_back(std::move(m));
    }
    out.mods = std::move(once);
  }
  // The newest first.
  std::stable_sort(out.mods.begin(), out.mods.end(), [](const ListedMod& a, const ListedMod& b) { return a.updated > b.updated; });
  return true;
}

ModDownloads::ModDownloads(Setup setup) : setup_(std::move(setup)), pictures_(setup_.thisMachine) {
  thread_ = std::thread([this] { Work(); });
}

ModDownloads::~ModDownloads() {
  {
    const std::lock_guard lock(mutex_);
    quit_ = true, stop_ = true;
  }
  wake_.notify_all();
  thread_.join();
}

void ModDownloads::AskForList() {
  if (state_ == State::Asking) return;
  if (setup_.list.empty()) return state_ = State::Failed, error_ = "This build of SSX Universe has no server to ask.", void();
  state_ = State::Asking;
  {
    const std::lock_guard lock(mutex_);
    ask_ = true;
  }
  wake_.notify_all();
}

void ModDownloads::Get(const ListedMod& mod) {
  {
    const std::lock_guard lock(mutex_);
    if (Same(loading_, mod) || std::any_of(waiting_.begin(), waiting_.end(), [&](const ListedMod& m) { return Same(m, mod); })) return;
    waiting_.push_back(mod);
  }
  wake_.notify_all();
}

void ModDownloads::Cancel(const ListedMod& mod) {
  const std::lock_guard lock(mutex_);
  if (Same(loading_, mod)) stop_ = true;
  std::erase_if(waiting_, [&](const ListedMod& m) { return Same(m, mod); });
}

void ModDownloads::Update() {
  const std::lock_guard lock(mutex_);
  if (!std::exchange(answered_, false)) return;
  error_ = std::exchange(answerError_, {});
  state_ = error_.empty() ? State::Here : State::Failed;
  if (error_.empty()) catalog_ = std::exchange(answer_, {});
}

ModDownloads::Progress ModDownloads::Of(const ListedMod& mod) const {
  const std::lock_guard lock(mutex_);
  if (!loading_.id.empty() && Same(loading_, mod)) return {checking_ ? Step::Checking : Step::Loading, loading_.size ? static_cast<float>(static_cast<double>(got_.load()) / static_cast<double>(loading_.size)) : -1.0f, got_.load()};
  return {std::any_of(waiting_.begin(), waiting_.end(), [&](const ListedMod& m) { return Same(m, mod); }) ? Step::Waiting : Step::None};
}

bool ModDownloads::Busy() const {
  const std::lock_guard lock(mutex_);
  return !loading_.id.empty() || !waiting_.empty();
}

std::vector<ModDownloads::Done> ModDownloads::Take() {
  const std::lock_guard lock(mutex_);
  return std::exchange(done_, {});
}

void ModDownloads::Forget(const std::string& path) {
  {
    const std::lock_guard lock(mutex_);
    forget_.push_back(path);
  }
  wake_.notify_all();
}

void ModDownloads::Work() {
  std::unique_lock lock(mutex_);
  bool used = false;  // the folder
  while (true) {
    wake_.wait(lock, [&] { return quit_ || ask_ || !waiting_.empty() || !forget_.empty(); });
    if (quit_) break;
    if (!forget_.empty()) {
      const std::vector<std::string> gone = std::exchange(forget_, {});
      lock.unlock();
      for (const std::string& path : gone) platform::RemovePath(path.substr(0, path.find_last_of("/\\")));  // each has a folder of its own
      lock.lock();
      continue;
    }
    if (std::exchange(ask_, false)) {
      stop_ = false;  // of a download that was given up
      lock.unlock();
      std::string json, error;
      ModCatalog catalog;
      const platform::HttpRules rules{.most = kLongestList, .thisMachine = setup_.thisMachine, .stop = &stop_};
      const bool got = platform::HttpGet(setup_.list, rules, [&](const void* data, size_t size) { return json.append(static_cast<const char*>(data), size), true; }, error);
      if (!got) log::Warn("Mods: no list: {}", error), error = "The list of mods can't be reached. Check your internet connection, then try again.";
      else if (!ReadModCatalog(json, setup_.thisMachine, catalog, error, setup_.importers)) log::Warn("Mods: {}", error), error = "The list of mods can't be read. A newer version of SSX Universe may be needed.";
      else log::Info("Mods: {} listed by {} sources, {} left out", catalog.mods.size(), catalog.sources.size(), catalog.leftOut), error.clear();
      lock.lock();
      answer_ = std::move(catalog), answerError_ = std::move(error), answered_ = true;
      continue;
    }
    loading_ = waiting_.front();
    waiting_.pop_front();
    stop_ = false, checking_ = false, got_ = 0;
    const ListedMod mod = loading_;
    lock.unlock();
    if (!std::exchange(used, true)) platform::RemovePath(setup_.folder);  // what a run that was cut off left
    Done done = Load(mod);
    if (done.path.empty()) platform::RemovePath(platform::JoinPath(setup_.folder, std::to_string(number_)));
    if (!done.why.empty()) log::Warn("Mods: {} of {}: {}", mod.id, mod.source, done.why);
    lock.lock();
    loading_ = {};
    if (!stop_) done_.push_back(std::move(done));
  }
  lock.unlock();
  if (used) platform::RemovePath(setup_.folder);
}

ModDownloads::Done ModDownloads::Load(const ListedMod& mod) {
  Done done{.mod = mod};
  const std::string folder = platform::JoinPath(setup_.folder, std::to_string(++number_)), ours = platform::JoinPath(folder, FileNameFor(mod));
  const ModImporter* const importer = ImporterOf(setup_.importers, mod.importer);
  const std::string path = importer ? platform::JoinPath(folder, "download") : ours;
  if (!platform::CreateDirectories(folder)) return done.why = "The mods folder can't be written to.", done;
  if (platform::FreeDiskSpace(folder) < mod.size * 2 + (16u << 20)) return done.why = "There isn't enough room on the disk.", done;  // it is copied from here
  Sha256 sum;
  {
    platform::FileWriter file;
    if (!file.Open(path)) return done.why = "The mods folder can't be written to.", done;
    std::string error;
    bool wrote = true;
    const platform::HttpRules rules{.most = mod.size ? mod.size : kLargestUnknown, .thisMachine = setup_.thisMachine, .stop = &stop_};
    const bool whole = platform::HttpGet(mod.url, rules, [&](const void* data, size_t size) { return sum.Update(data, size), got_ += size, wrote = file.Write(data, size); }, error);
    if (!file.Close() || !wrote) return done.why = "It couldn't be written. Is the disk full?", done;
    if (!whole && !stop_) log::Warn("Mods: {}: {}", mod.url, error);
    if (!whole) return done.why = "It couldn't be downloaded. Try again later.", done;
  }
  checking_ = true;
  if ((mod.size && got_ != mod.size) || (!mod.sha256.empty() && Sha256::ToHex(sum.Finish()) != mod.sha256)) return done.why = "The file isn't the one that was listed. It may have been changed since, so it wasn't added.", done;
  if (importer) {
    const bool made = importer->convert(mod, path, ours, done.why);
    platform::RemovePath(path);
    if (!made) return done.why = done.why.empty() ? "It couldn't be converted." : done.why, done;
  }
  // One that says of itself that it is another mod would take the place of that one.
  const WorkshopMod is = ReadMod(ours);
  if (is.fault.empty() && (is.id != mod.id || is.gameId != mod.gameId)) return done.why = "The file is another mod than the one that was listed, so it wasn't added.", done;
  done.same = is.fault.empty();
  done.path = ours;
  return done;
}

}  // namespace ssx::launcher
