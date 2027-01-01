#include "ssx/install/update.h"

#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/core/sha256.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/signature.h"
#include "ssx/vfs/zip_reader.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <sstream>

namespace ssx::install {
namespace {

constexpr std::string_view kSignedAs = "SSX Universe update 1\n";  // so that a signature made for something else is worth nothing here
constexpr const char* kFolder = ".ssx-update";
constexpr int kMostTries = 2;  // starts that the new version gets to show that it works

char Small(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
std::string Small(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = Small(c);
  return out;
}

int HexDigit(char c) { return c >= '0' && c <= '9' ? c - '0' : Small(c) >= 'a' && Small(c) <= 'f' ? Small(c) - 'a' + 10 : -1; }

std::string_view Trimmed(std::string_view s) {
  while (!s.empty() && static_cast<unsigned char>(s.front()) <= ' ') s.remove_prefix(1);
  while (!s.empty() && static_cast<unsigned char>(s.back()) <= ' ') s.remove_suffix(1);
  return s;
}

bool FromBase64(std::string_view text, std::vector<u8>& out) {
  constexpr std::string_view kLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  if (text.empty() || text.size() % 4 != 0) return false;
  size_t pad = 0;
  while (pad < 2 && text[text.size() - 1 - pad] == '=') ++pad;
  u32 bits = 0;
  for (size_t i = 0; i < text.size(); ++i) {
    const size_t at = i >= text.size() - pad ? 0 : kLetters.find(text[i]);
    if (at == std::string_view::npos) return false;
    bits = (bits << 6) | static_cast<u32>(at);
    if (i % 4 == 3) {
      for (int k = 16; k >= 0; k -= 8) out.push_back(static_cast<u8>(bits >> k));
      bits = 0;
    }
  }
  out.resize(out.size() - pad);
  return true;
}

// A whole number of a JSON object, from 0 to `most`.
std::optional<u64> Whole(const JsonValue& object, std::string_view name, u64 most) {
  const JsonValue* v = object.Find(name);
  if (!v || v->type != JsonValue::Type::Number || !(v->number >= 0.0) || v->number > static_cast<double>(most) || v->number != std::floor(v->number)) return std::nullopt;
  return static_cast<u64>(v->number);
}

bool HashText(const std::string* text, std::string& out) {
  if (!text || text->size() != 64 || !std::all_of(text->begin(), text->end(), [](char c) { return HexDigit(c) >= 0; })) return false;
  out = Small(*text);
  return true;
}

std::string At(const std::string& folder, const std::string& path) { return platform::JoinPath(folder, path); }

// ---------------------------------------------------------------------------
// The journal: what an update that is swapped in, or half in, consists of. It is what a start after a power cut goes by, so it is
// replaced as a whole and is on the disk before the step it is about.
// ---------------------------------------------------------------------------
struct Journal {
  std::string from, to;
  bool done = false;  // it works: only the old files are left to delete
  int tries = 0;      // starts of the new version
  std::vector<std::pair<std::string, bool>> files;  // in the order they are swapped, and whether there was one before
};

std::string JournalPath(const std::string& folder) { return At(UpdateFolder(folder), "journal.txt"); }

bool Save(const Journal& j, const std::string& folder) {
  std::string text = std::format("ssx-universe update 1\nfrom {}\nto {}\ndone {}\ntries {}\n", j.from, j.to, j.done ? 1 : 0, j.tries);
  for (const auto& [path, before] : j.files) text += std::format("{} {}\n", before ? "replace" : "add", path);
  text += "end\n";
  const std::string path = JournalPath(folder), fresh = path + ".new";
  return platform::WriteFile(fresh, text) && platform::SyncFile(fresh) && platform::RenamePath(fresh, path);
}

std::optional<Journal> Load(const std::string& folder) {
  std::vector<u8> bytes;
  if (!platform::PathExists(JournalPath(folder)) || !platform::ReadFile(JournalPath(folder), bytes)) return std::nullopt;
  std::istringstream in(std::string(bytes.begin(), bytes.end()));
  std::string line;
  Journal j;
  if (!std::getline(in, line) || Trimmed(line) != "ssx-universe update 1") return std::nullopt;
  while (std::getline(in, line)) {
    const std::string_view text = Trimmed(line);
    if (text == "end") return !j.from.empty() && !j.to.empty() ? std::optional(j) : std::nullopt;
    const size_t space = text.find(' ');
    if (space == std::string_view::npos) return std::nullopt;
    const std::string_view key = text.substr(0, space), value = text.substr(space + 1);
    if (key == "from") j.from = value;
    else if (key == "to") j.to = value;
    else if (key == "done") j.done = value == "1";
    else if (key == "tries") std::from_chars(value.data(), value.data() + value.size(), j.tries);
    else if ((key == "replace" || key == "add") && UpdatePath(value)) j.files.emplace_back(value, key == "replace");
    else return std::nullopt;
  }
  return std::nullopt;  // it breaks off
}

// Everything back where it was, from wherever the swap got to. Each step can be done again, so this may break off as well.
bool Undo(const Journal& j, const std::string& folder) {
  const std::string fresh = At(UpdateFolder(folder), "new"), old = At(UpdateFolder(folder), "old");
  bool good = true;
  for (auto it = j.files.rbegin(); it != j.files.rend(); ++it) {
    const auto& [path, before] = *it;
    const std::string here = At(folder, path), kept = At(old, path), away = At(fresh, path);
    const bool swapped = before ? platform::PathExists(kept) : !platform::PathExists(away) && platform::PathExists(here);
    if (!swapped) continue;
    if (platform::PathExists(here)) {
      // The way it came, which works for a program that runs too.
      platform::CreateDirectories(away.substr(0, away.find_last_of("/\\")));
      if (!platform::RenamePath(here, away)) {
        log::Error("Update: {} can't be taken out again", path);
        good = false;
        continue;
      }
    }
    if (before && !platform::RenamePath(kept, here)) {
      log::Error("Update: the old {} can't be put back", path);
      good = false;
    }
  }
  return good;
}

bool RemoveWork(const std::string& folder) {
  const std::string work = UpdateFolder(folder);
  if (!platform::PathExists(work)) return true;
  // Only what is ours in there, the journal last: while it stands, the next start goes on with this.
  bool gone = platform::RemovePath(At(work, "package.zip"));
  gone = platform::RemovePath(At(work, "new")) && gone;
  gone = platform::RemovePath(At(work, "old")) && gone;
  if (gone) {
    platform::RemovePath(JournalPath(folder) + ".new");
    platform::RemovePath(JournalPath(folder));
    platform::RemoveEmptyDirectory(work);
  }
  return gone;
}

}  // namespace

std::optional<Version> ParseVersion(std::string_view text) {
  int part[3] = {};
  for (int i = 0; i < 3; ++i) {
    if (i > 0) {
      if (text.empty() || text[0] != '.') return std::nullopt;
      text.remove_prefix(1);
    }
    size_t digits = 0;
    while (digits < text.size() && text[digits] >= '0' && text[digits] <= '9') part[i] = digits < 6 ? part[i] * 10 + (text[digits] - '0') : 0, ++digits;
    if (digits == 0 || digits > 6) return std::nullopt;
    text.remove_prefix(digits);
  }
  if (!text.empty()) return std::nullopt;
  return Version{part[0], part[1], part[2]};
}

std::optional<UpdateKey> ParseUpdateKey(std::string_view hex) {
  hex = Trimmed(hex);
  UpdateKey key;
  if (hex.size() != key.size() * 2) return std::nullopt;
  for (size_t i = 0; i < key.size(); ++i) {
    const int high = HexDigit(hex[i * 2]), low = HexDigit(hex[i * 2 + 1]);
    if (high < 0 || low < 0) return std::nullopt;
    key[i] = static_cast<u8>(high * 16 + low);
  }
  return key[0] == 4 ? std::optional(key) : std::nullopt;
}

bool SignedUpdate(std::string_view json, std::string_view signature, std::span<const UpdateKey> keys) {
  std::vector<u8> raw;
  signature = Trimmed(signature);
  if (signature.size() != 88 || !FromBase64(signature, raw) || raw.size() != 64) return false;
  Sha256 hash;
  hash.Update(kSignedAs.data(), kSignedAs.size());
  hash.Update(json.data(), json.size());
  const Sha256::Digest digest = hash.Finish();
  return std::any_of(keys.begin(), keys.end(), [&](const UpdateKey& key) { return platform::VerifyP256(key, digest, raw); });
}

bool UpdatePath(std::string_view path) {
  if (path.empty() || path.size() > 200) return false;
  const std::string small = Small(path);
  if (small == "portable.ini") return false;
  size_t from = 0;
  for (bool first = true;; first = false) {
    const size_t to = std::min(small.find('/', from), small.size());
    const std::string_view part = std::string_view(small).substr(from, to - from);
    if (part.empty() || part.front() == '.' || part.front() == ' ' || part.back() == '.' || part.back() == ' ') return false;
    for (const char c : part) {
      if (c < ' ' || c > '~' || std::string_view("\\:*?\"<>|").find(c) != std::string_view::npos) return false;
    }
    // Devices, whatever comes after a dot.
    const std::string_view stem = Trimmed(part.substr(0, part.find('.')));
    if (stem == "con" || stem == "prn" || stem == "aux" || stem == "nul" || stem == "conin$" || stem == "conout$") return false;
    if (stem.size() == 4 && (stem.starts_with("com") || stem.starts_with("lpt")) && stem[3] >= '0' && stem[3] <= '9') return false;
    if (first && part == "data") return false;  // a portable build's settings, saves and games
    if (to == small.size()) return true;
    from = to + 1;
  }
}

bool ReadUpdate(std::string_view json, std::string_view platformName, std::string_view channel, UpdateInfo& out, std::string& error) {
  const auto wrong = [&](std::string what) { return error = std::move(what), false; };
  JsonValue root;
  if (json.size() > kMostUpdateText) return wrong("update.json is too long");
  if (!ParseJson(json, root, error)) return false;
  if (root.type != JsonValue::Type::Object || Whole(root, "format", 1000) != 1) return wrong("It is of a kind this version doesn't know");
  if (const std::string* c = root.Text("channel"); !c || *c != channel) return wrong("It is for another channel");
  UpdateInfo info;
  const std::string* version = root.Text("version");
  const std::optional<Version> number = version ? ParseVersion(*version) : std::nullopt;
  if (!number) return wrong("Its version isn't one");
  info.version = *version, info.number = *number;
  if (const std::string* date = root.Text("date"); date && date->size() == 10 && std::all_of(date->begin(), date->end(), [](char c) { return c == '-' || (c >= '0' && c <= '9'); })) info.date = *date;
  if (const std::string* notes = root.Text("notes")) {
    if (notes->size() > kMostNotes) return wrong("Its notes are too long");
    for (const char c : *notes) {
      if (c == '\n' || static_cast<unsigned char>(c) >= ' ') info.notes += c;
    }
  }
  if (const JsonValue* importers = root.Find("importers"); importers && importers->type == JsonValue::Type::Object) {
    for (const auto& [game, value] : importers->members) {
      if (const auto n = Whole(*importers, game, 1000000)) info.importers.emplace_back(game, static_cast<int>(*n));
    }
  }
  const JsonValue* packages = root.Find("packages");
  const JsonValue* package = nullptr;
  if (packages && packages->type == JsonValue::Type::Array) {
    for (const JsonValue& p : packages->items) {
      if (const std::string* name = p.Text("platform"); !package && name && *name == platformName) package = &p;
    }
  }
  if (!package) return wrong("It has nothing for this system");
  const std::string* url = package->Text("url");
  const auto size = Whole(*package, "size", kMostUpdateSize);
  if (!url || url->empty() || url->size() > 2000 || !size || *size == 0 || !HashText(package->Text("sha256"), info.sha256)) return wrong("Its download isn't described in full");
  info.url = *url, info.size = *size;
  const JsonValue* files = package->Find("files");
  if (!files || files->type != JsonValue::Type::Array || files->items.empty() || files->items.size() > 200) return wrong("Its files aren't listed");
  u64 total = 0;
  for (const JsonValue& f : files->items) {
    UpdateFile file;
    const std::string* path = f.Text("path");
    const auto bytes = Whole(f, "size", kMostUpdateSize);
    if (!path || !UpdatePath(*path)) return wrong("One of its files would go where it mustn't");
    if (!bytes || !HashText(f.Text("sha256"), file.sha256)) return wrong("One of its files isn't described in full");
    file.path = *path, file.size = *bytes;
    if (std::any_of(info.files.begin(), info.files.end(), [&](const UpdateFile& o) { return Small(o.path) == Small(file.path); })) return wrong("It lists a file twice");
    if ((total += file.size) > kMostUpdateSize) return wrong("It is too big");
    info.files.push_back(std::move(file));
  }
  out = std::move(info);
  return true;
}

std::string UpdateFolder(const std::string& programFolder) { return At(programFolder, kFolder); }

bool UnpackUpdate(const std::string& zip, const UpdateInfo& info, const std::string& programFolder, const std::atomic<bool>& stop, std::string& error) {
  const std::string fresh = At(UpdateFolder(programFolder), "new");
  if (!platform::RemovePath(fresh)) return error = "What an earlier update left can't be deleted", false;
  {
    platform::FileReader file;
    if (!file.Open(zip) || file.Size() != info.size) return error = "The download isn't whole", false;
    Sha256 hash;
    std::vector<u8> piece(1 << 20);
    for (u64 at = 0; at < file.Size();) {
      if (stop) return error = "Stopped", false;
      const size_t n = static_cast<size_t>(std::min<u64>(piece.size(), file.Size() - at));
      if (!file.ReadAt(at, piece.data(), n)) return error = "The download can't be read", false;
      hash.Update(piece.data(), n);
      at += n;
    }
    if (Sha256::ToHex(hash.Finish()) != info.sha256) return error = "The download isn't what it should be", false;
  }
  if (info.OneFile()) {
    const std::string to = At(fresh, info.files[0].path);
    return (platform::CreateDirectories(to.substr(0, to.find_last_of("/\\"))) && platform::RenamePath(zip, to) && platform::SyncFile(to)) || (error = "The files can't be written. Is there room on the disk?", false);
  }
  vfs::ZipReader reader;
  if (!reader.Open(zip, error)) return false;
  for (const UpdateFile& f : info.files) {
    if (stop) return error = "Stopped", false;
    const auto entry = std::find_if(reader.Entries().begin(), reader.Entries().end(), [&](const auto& e) { return e.name == f.path; });
    std::vector<u8> bytes;
    if (entry == reader.Entries().end() || entry->size != f.size || !reader.Read(*entry, f.size, bytes) || bytes.size() != f.size ||
        Sha256::ToHex(Sha256::Of(bytes.data(), bytes.size())) != f.sha256) {
      return error = std::format("{} isn't what it should be", f.path), false;
    }
    const std::string to = At(fresh, f.path);
    if (!platform::CreateDirectories(to.substr(0, to.find_last_of("/\\"))) || !platform::WriteFile(to, std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())) || !platform::SyncFile(to)) {
      return error = "The files can't be written. Is there room on the disk?", false;
    }
  }
  return true;
}

void DropUpdate(const std::string& programFolder) {
  if (!Load(programFolder)) RemoveWork(programFolder);
}

bool SwapUpdate(const UpdateInfo& info, std::string_view from, std::string_view program, const std::string& programFolder, std::string& error) {
  const std::string work = UpdateFolder(programFolder), fresh = At(work, "new"), old = At(work, "old");
  if (Load(programFolder)) return error = "Another update isn't finished yet", false;
  Journal j;
  j.from = from, j.to = info.version;
  for (const UpdateFile& f : info.files) j.files.emplace_back(f.path, platform::PathExists(At(programFolder, f.path)));
  std::stable_partition(j.files.begin(), j.files.end(), [&](const auto& f) { return Small(f.first) != Small(program); });
  if (Small(j.files.back().first) != Small(program) || !j.files.back().second) return error = std::format("It has no {}", program), false;
  if (!platform::RemovePath(old) || !Save(j, programFolder)) return error = "This folder can't be written to", false;
  for (const auto& [path, before] : j.files) {
    const std::string here = At(programFolder, path), kept = At(old, path);
    const bool room = platform::CreateDirectories(kept.substr(0, kept.find_last_of("/\\"))) && platform::CreateDirectories(here.substr(0, here.find_last_of("/\\")));
    if (room && (!before || platform::RenamePath(here, kept)) && platform::RenamePath(At(fresh, path), here)) continue;
    error = std::format("{} can't be replaced", path);
    if (Undo(j, programFolder)) RemoveWork(programFolder);  // else the next start tries again
    return false;
  }
  return true;
}

UpdateStarted StartAfterUpdate(const std::string& programFolder, std::string_view running) {
  std::optional<Journal> j = Load(programFolder);
  if (!j) return {};
  UpdateStarted started{UpdateStart::Nothing, j->from, j->to};
  if (j->done) {
    RemoveWork(programFolder);
    return started;
  }
  if (running == j->to && ++j->tries <= kMostTries) {
    Save(*j, programFolder);
    started.what = UpdateStart::New;
    return started;
  }
  const bool back = Undo(*j, programFolder);
  if (running == j->to) {
    // The journal stays for the old version, which then says so and tidies up.
    log::Error("Update: version {} didn't come up, going back to {}", j->to, j->from);
    started.what = back ? UpdateStart::GoBack : UpdateStart::New;
    return started;
  }
  if (back) {
    j->done = true;  // the new program may still be on its way out, and then goes at the next start
    Save(*j, programFolder);
    RemoveWork(programFolder);
  }
  started.what = UpdateStart::Undone;
  return started;
}

bool ConfirmUpdate(const std::string& programFolder) {
  std::optional<Journal> j = Load(programFolder);
  if (!j) return true;
  if (!j->done) {
    j->done = true;
    if (!Save(*j, programFolder)) return false;
  }
  return RemoveWork(programFolder);
}

}  // namespace ssx::install
