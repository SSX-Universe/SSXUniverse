#include "ssx/games/common/manager_mod.h"

#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/games/common/loc.h"
#include "ssx/vfs/file_set.h"
#include "ssx/vfs/zip_writer.h"

#include <algorithm>
#include <charconv>
#include <format>
#include <map>
#include <set>
#include <vector>

namespace ssx::games::common {
namespace {

using Entry = vfs::FileSet::Entry;

constexpr int kVersion = 3;  // of ModInfo.json (ModInfo.MainModPackVersion)
constexpr u64 kMostText = 4 * 1024 * 1024;
constexpr u64 kMostFile = u64{1} << 30;

std::string Lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  return out;
}

const JsonValue* Member(const JsonValue& json, const char* name) {  // whatever case it is in, as its own reader takes it
  for (const auto& [key, value] : json.members) {
    if (Lower(key) == name) return &value;
  }
  return nullptr;
}

// A part of an id: small letters and digits, with dashes between words.
std::string Slug(std::string_view s, size_t most) {
  std::string out;
  for (const char c : Lower(s)) {
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += c;
    else if (c != '\'' && !out.empty() && out.back() != '-') out += '-';
  }
  out = out.substr(0, most);
  while (out.ends_with('-')) out.pop_back();
  return out;
}

// Its own reader (Newtonsoft's) takes texts that go on over several lines, as people write them.
std::string WithoutLineEnds(std::string_view json) {
  std::string out;
  bool quoted = false;
  for (size_t i = 0; i < json.size(); ++i) {
    const char c = json[i];
    if (quoted && c == '\\' && i + 1 < json.size()) out += c, out += json[++i];
    else if (quoted && static_cast<u8>(c) < 0x20) out += c == '\n' ? "\\n" : c == '\t' ? " " : "";
    else out += c, quoted ^= c == '"';
  }
  return out;
}

struct Step {
  std::string what, from, to;  // in small letters, with '/'
};
std::vector<Step> Steps(std::string_view text) {
  std::vector<Step> steps;
  while (!text.empty()) {
    const size_t end = std::min(text.find('\n'), text.size());
    std::string_view line = text.substr(0, end);
    text.remove_prefix(std::min(end + 1, text.size()));
    std::string part[3];
    for (std::string& p : part) {
      const size_t comma = std::min(line.find(','), line.size());
      std::string_view cell = line.substr(0, comma);
      line.remove_prefix(std::min(comma + 1, line.size()));
      while (!cell.empty() && static_cast<u8>(cell.front()) <= ' ') cell.remove_prefix(1);
      while (!cell.empty() && static_cast<u8>(cell.back()) <= ' ') cell.remove_suffix(1);
      p = Lower(cell);
      std::replace(p.begin(), p.end(), '\\', '/');
      while (p.ends_with('/') && p != "game/" && p != "mod/") p.pop_back();
    }
    if (!part[0].empty()) steps.push_back({part[0], part[1], part[2]});
  }
  return steps;
}

struct Converter {
  vfs::FileSet from;
  std::string top;  // the folder in the zip that everything is in, if there is one
  std::string& error;
  std::map<std::string, std::pair<std::string, const Entry*>> files;   // for files/, by the name in small letters
  std::map<std::string, std::pair<std::string, std::string>> written;  // those that are made here
  std::vector<std::pair<std::string, std::string>> unpacked;           // folders of the game that are an archive, by its path

  void Put(const std::string& to, const Entry* e) { files[Lower(to)] = {to, e}, written.erase(Lower(to)); }

  // Whether nothing of ours can use it: for the emulator, or left beside the mod's files.
  static bool Left(const std::string& name) {
    const std::string lower = Lower(name);
    if (lower.starts_with("pcsx2")) return true;
    if (lower.find('/') != std::string::npos) return false;
    return lower == "modinfo.json" || lower == "modinstructions.txt" || lower == "icon.png" || lower.ends_with(".zip") || lower.ends_with(".rar") ||
           lower.ends_with(".7z") || lower.ends_with(".txt") || lower.ends_with(".md") || lower.ends_with(".elf") || lower.starts_with("slus_") || lower.starts_with("sles_");
  }

  bool Text(const Entry& e, std::string& out) {
    std::vector<u8> bytes;
    if (!from.Read(e, kMostText, bytes)) return false;
    out.assign(bytes.begin(), bytes.end());
    if (out.starts_with("\xEF\xBB\xBF")) out.erase(0, 3);
    return true;
  }

  static std::string Bare(std::string archive) { return archive.ends_with(".big") ? archive.substr(0, archive.size() - 4) : archive; }

  // Where in files/ a path of the game's is: in an archive if the folder was made by unpacking one.
  std::string Place(const std::string& path) const {
    for (const auto& [folder, archive] : unpacked) {
      if (path == folder) return Bare(archive);
      if (path.starts_with(folder + "/")) return Bare(archive) + path.substr(folder.size());
    }
    return path;
  }

  bool Do(const Step& s) {
    const auto game = [](const std::string& p) { return p.starts_with("game/") ? p.substr(5) : std::string(); };
    const auto refuse = [&](std::string why) { return error = std::format("Its instructions have a step that SSX Universe can't do: {}{}.", s.what, why), false; };
    const std::string to = game(s.to);
    if (s.what == "big extract") {
      if (!s.from.starts_with("game/") || !s.to.starts_with("game/")) return refuse(", from outside the game");
      if (!to.empty()) unpacked.push_back({to, game(s.from)});  // into the game's folder itself: names in the archive are whole paths
      return true;
    }
    if (s.what == "delete") {
      const std::string gone = game(s.from);
      const bool own = std::any_of(unpacked.begin(), unpacked.end(), [&](const auto& u) { return u.first == gone || u.second == gone; });
      return own || s.from.starts_with("mod/") || refuse(" of the game's files");
    }
    const bool make = s.what == "bigf make" || s.what == "bigc0fb make" || s.what == "big4 make";
    if (make && s.from.starts_with("game/") && Place(game(s.from)) == Bare(to)) return true;  // packed again after its files were changed
    if (!s.from.starts_with("mod/") || to.empty()) return refuse(", with the game's own files");
    const std::string source = s.from.substr(4);

    // A file of the mod, or all in a folder.
    std::vector<std::pair<std::string, const Entry*>> found;
    for (const Entry& e : from.Entries()) {
      if (!Lower(e.name).starts_with(Lower(top))) continue;
      const std::string name = e.name.substr(top.size()), lower = Lower(name);
      if (lower == source) found.push_back({"", &e});
      else if (source.empty() ? !Left(name) : lower.starts_with(source + "/")) found.push_back({name.substr(source.empty() ? 0 : source.size() + 1), &e});
    }
    if (found.empty()) return error = std::format("Its instructions ask for {}, which isn't in it.", source), false;

    if (s.what == "copy" || s.what == "big insert" || make) {
      const std::string place = s.what == "copy" ? Place(to) : Bare(Place(to));
      for (const auto& [name, e] : found) {
        const std::string inside = name.empty() && s.what != "copy" ? e->name.substr(e->name.rfind('/') + 1) : name;
        Put(inside.empty() ? place : place + "/" + inside, e);
      }
      return true;
    }
    const Entry& file = *found.front().second;
    std::string text;
    if (s.what == "ssh insert") {
      const size_t dash = to.rfind('-');
      u32 index = 0;
      if (dash == std::string::npos || std::from_chars(to.data() + dash + 1, to.data() + to.size(), index).ec != std::errc() || index > 9999) return refuse(", without a number");
      if (!Lower(file.name).ends_with(".png")) return refuse(" of a picture that isn't a PNG");
      std::string shapes = Place(to.substr(0, dash));
      if (shapes.ends_with(".ssh")) shapes.resize(shapes.size() - 4);
      Put(std::format("{}/{:04}.png", shapes, index), &file);
      return true;
    }
    if (s.what != "loc insert" && s.what != "ssx3 music insert" && s.what != "ssx3 playlist insert") return refuse("");
    if (!Text(file, text)) return error = file.name + " in it is damaged.", false;
    const std::string bare = to.substr(0, to.rfind('.'));
    if (s.what == "loc insert") {
      // "###", an index, "###" and its text, again and again.
      std::vector<std::string> parts;
      for (size_t at = 0;;) {
        const size_t end = text.find("###", at);
        parts.push_back(text.substr(at, end == std::string::npos ? end : end - at));
        if (end == std::string::npos) break;
        at = end + 3;
      }
      std::string& csv = written.try_emplace(bare + ".csv", bare + ".csv", "\xEF\xBB\xBFindex,hash,text\r\n").first->second.second;
      for (size_t i = 1; i + 1 < parts.size(); i += 2) {
        std::string line = parts[i + 1];
        line.erase(0, std::min(line.find_first_not_of("\r\n"), line.size()));
        csv += parts[i] + ",,\"";
        for (const char c : line) csv += c == '"' ? "\"\"" : std::string(1, c);
        csv += "\"\r\n";
      }
    } else {
      std::string& all = written.try_emplace(bare + ".add.inf", bare + ".add.inf", "").first->second.second;
      all += text + "\r\n";
    }
    return true;
  }
};

const char* KindOf(const Converter& c) {
  bool level = false, music = false, outfit = false, board = false, textures = !c.files.empty() && c.written.empty();
  for (const auto& [name, file] : c.files) {
    level |= name.ends_with(".pbd") || name.ends_with(".ssb") || name.ends_with(".wdf");
    music |= name.ends_with(".mus");
    if (name.find("data/char/") != std::string::npos) (name.find("bord.") != std::string::npos || name.find("/board") != std::string::npos ? board : outfit) = true;
    textures &= name.ends_with(".ssh") || name.ends_with(".png");
  }
  return level ? "level" : outfit ? "outfit" : board ? "board" : music ? "music" : textures ? "texture" : "other";
}

// The course of the game's that the mod has another for, and which of its files are that one's. Null if there isn't just one, or if
// some of it is there in a way that a level's folder can't have.
const LevelRules::Course* LevelOf(const Converter& c, const LevelRules& rules, std::vector<std::string>& its) {
  constexpr size_t kAllFiles = 11;  // that a course has
  const LevelRules::Course* found = nullptr;
  std::set<std::string> endings;
  std::string archive;
  for (const auto& [name, file] : c.files) {
    if (!name.starts_with(rules.folder)) continue;
    const std::string last = name.substr(name.rfind('/') + 1);
    if (last.ends_with(".big") && archive.empty()) {
      archive = name;
      continue;
    }
    const char* const ending = LevelEnding(last);
    const std::string stem = ending ? last.substr(0, last.size() - std::string_view(ending).size()) : "";
    // Some names are cut short ("elysiu_L.ssh").
    const auto of = std::find_if(rules.courses.begin(), rules.courses.end(), [&](const LevelRules::Course& k) { return stem == k.code || (stem.size() == 6 && k.code.starts_with(stem)); });
    if (of == rules.courses.end() || (found && found != &*of)) return nullptr;
    found = &*of;
    endings.insert(ending);
    its.push_back(name);
  }
  if (!archive.empty()) {  // of no use only if all of it is there as files too, which go over it
    if (!found || archive != rules.folder + found->code + ".big" || endings.size() < kAllFiles) return nullptr;
    its.push_back(archive);
  }
  return endings.contains(".pbd") ? found : nullptr;
}

}  // namespace

ManagerMod ConvertManagerMod(const std::string& path, const std::string& zipPath, std::string& error, const std::map<std::string, LevelRules>& levels) {
  Converter c{{}, {}, error, {}, {}, {}};
  if (!c.from.Open(path, error)) return ManagerMod::NotOne;
  const Entry* details = c.from.Find("ModInfo.json");
  if (!details && !c.from.IsFolder() && !c.from.Entries().empty()) {
    const std::string& first = c.from.Entries().front().name;
    c.top = first.substr(0, first.find('/') + 1);
    details = c.top.empty() ? nullptr : c.from.Find(c.top + "ModInfo.json");
  }
  if (!details) return ManagerMod::NotOne;

  const auto refuse = [&](std::string why) { return error = std::move(why), ManagerMod::Refused; };
  std::string text, why;
  JsonValue json;
  if (!c.Text(*details, text) || !ParseJson(WithoutLineEnds(text), json, why) || json.type != JsonValue::Type::Object) return refuse("Its ModInfo.json can't be read" + (why.empty() ? "." : ", " + why + "."));
  const auto number = [&](const char* name) {
    const JsonValue* const v = Member(json, name);
    return v && v->type == JsonValue::Type::Number ? v->number : 0.0;
  };
  const auto say = [&](const char* name) {
    const JsonValue* const v = Member(json, name);
    return v && v->type == JsonValue::Type::String ? v->text : std::string();
  };
  if (number("modpackversion") > kVersion) return refuse("It is made for a newer SSX Mod Manager than SSX Universe knows.");
  constexpr const char* kGames[] = {"", "ssx", "tricky", "ssx3", "ontour", "blur", "ssx2012"};  // by its number
  const double game = number("game");
  if (game < 1 || game > 6 || game != static_cast<int>(game)) return refuse("Its ModInfo.json doesn't say which game it is for.");
  const std::string name = say("name"), author = say("author");
  if (Slug(name, 40).empty()) return refuse("Its ModInfo.json has no name.");

  if (const Entry* const steps = c.from.Find(c.top + "ModInstructions.txt")) {
    if (!c.Text(*steps, text)) return refuse("Its ModInstructions.txt is damaged.");
    for (const Step& s : Steps(text)) {
      if (!c.Do(s)) return ManagerMod::Refused;
    }
  } else {
    for (const Entry& e : c.from.Entries()) {
      if (Lower(e.name).starts_with(Lower(c.top)) && !c.Left(e.name.substr(c.top.size()))) c.Put(e.name.substr(c.top.size()), &e);
    }
  }
  if (c.files.empty() && c.written.empty()) return refuse("It only has things for the PCSX2 emulator, which SSX Universe can't use.");

  std::string version = say("version");
  if (version.size() > 1 && (version[0] == 'v' || version[0] == 'V') && version[1] >= '0' && version[1] <= '9') version.erase(0, 1);
  const std::string by = Slug(author.substr(0, author.find_first_of(",/&")), 20);
  std::string mod = std::format("{{\n  \"format\": 1,\n  \"id\": \"{}.{}\",\n  \"game\": \"{}\",\n  \"name\": {},\n  \"author\": {},\n  \"version\": {},\n  \"type\": \"{}\",\n  \"description\": {}",
                                by.empty() ? "unknown" : by, Slug(name, 40), kGames[static_cast<int>(game)], JsonQuoted(name), JsonQuoted(author), JsonQuoted(version), KindOf(c), JsonQuoted(say("description")));
  if (const JsonValue* const tags = Member(json, "tags"); tags && !tags->items.empty()) {
    std::string list;
    for (const JsonValue& t : tags->items) {
      if (t.type == JsonValue::Type::String) list += (list.empty() ? "" : ", ") + JsonQuoted(t.text);
    }
    mod += ",\n  \"tags\": [" + list + "]";
  }
  mod += "\n}\n";

  vfs::ZipWriter zip;
  const auto put = [&](const std::string& to, const Entry& e) {
    std::vector<u8> bytes;
    if (!c.from.Read(e, kMostFile, bytes)) return error = e.name + " in it is damaged or too big.", false;
    return zip.Add(to, bytes) || (error = "It couldn't be written to the mods folder. Is the disk full?", false);
  };
  const auto bytesOf = [](const std::string& s) { return std::span<const u8>(reinterpret_cast<const u8*>(s.data()), s.size()); };
  error = "It couldn't be written to the mods folder. Is the disk full?";
  if (!zip.Open(zipPath) || !zip.Add("mod.json", bytesOf(mod))) return ManagerMod::Refused;
  if (const Entry* const icon = c.from.Find(c.top + "icon.png"); icon && !put("icon.png", *icon)) return ManagerMod::Refused;
  std::vector<std::string> its;
  const auto rules = levels.find(kGames[static_cast<int>(game)]);
  if (const LevelRules::Course* const base = rules == levels.end() ? nullptr : LevelOf(c, rules->second, its)) {
    std::string folder;
    for (const char ch : name) folder += static_cast<u8>(ch) < 0x20 || std::string_view("<>:\"/\\|?*").find(ch) != std::string_view::npos ? '-' : ch;
    while (folder.ends_with('.') || folder.ends_with(' ')) folder.pop_back();
    if (folder.empty()) folder = "Level";
    folder = "Levels/" + folder + "/";
    const std::string level = std::format("{{\n  \"name\": {},\n  \"base\": {},\n  \"about\": {}\n}}\n", JsonQuoted(name), JsonQuoted(base->name),
                                          JsonQuoted(author.empty() ? "A course from a mod." : std::format("A course from a mod by {}.", author)));
    if (!zip.Add(folder + "level.json", bytesOf(level))) return ManagerMod::Refused;
    for (const std::string& key : its) {
      const auto [to, e] = c.files.at(key);
      if (!key.ends_with(".big") && !put(folder + to.substr(to.rfind('/') + 1), *e)) return ManagerMod::Refused;
      c.files.erase(key);
    }
  }
  for (const auto& [key, file] : c.files) {
    if (!put("files/" + file.first, *file.second)) return ManagerMod::Refused;
  }
  for (const auto& [key, file] : c.written) {
    if (!zip.Add("files/" + file.first, bytesOf(file.second))) return ManagerMod::Refused;
  }
  if (!zip.Close()) return ManagerMod::Refused;
  error.clear();
  log::Info("Converted {} for SSX Mod Manager: {} files", name, its.size() + c.files.size() + c.written.size());
  return ManagerMod::Converted;
}

}  // namespace ssx::games::common
