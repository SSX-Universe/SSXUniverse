#include "ssx/launcher/mod_overlap.h"

#include "ssx/launcher/mod_library.h"

#include <algorithm>
#include <charconv>
#include <format>

namespace ssx::launcher {
namespace {

std::string Lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  return out;
}

bool Digits(std::string_view s) { return !s.empty() && s.size() <= 6 && s.find_first_not_of("0123456789") == std::string_view::npos; }

// The one of `sorted` that `path` is a part of, or is; nothing otherwise.
bool Within(const ModChanges& sorted, const std::string& path) {
  for (size_t end = path.size(); end != std::string::npos && end > 0; end = path.rfind('/', end - 1)) {
    if (std::binary_search(sorted.begin(), sorted.end(), std::string_view(path).substr(0, end))) return true;
  }
  return false;
}

}  // namespace

std::string ChangedPlace(std::string_view path) {
  std::vector<std::string> parts;
  const std::string low = Lower(path);
  for (size_t at = 0; at <= low.size();) {
    const size_t slash = std::min(low.find('/', at), low.size());
    std::string part = low.substr(at, slash - at);
    // An archive and a texture file can be there as folders, with the end of their names or without.
    for (const char* end : {".big", ".ssh"}) {
      if (part.size() > 4 && part.ends_with(end)) part.resize(part.size() - 4);
    }
    if (!part.empty()) parts.push_back(std::move(part));
    at = slash + 1;
  }
  if (parts.empty()) return {};
  size_t name = parts.size() - 1;  // of the file
  if (std::string& last = parts.back(); name > 0 && last.ends_with(".png") && Digits(std::string_view(last).substr(0, last.size() - 4))) {
    u32 number = 0;
    std::from_chars(last.data(), last.data() + last.size() - 4, number);
    last = std::to_string(number);
    --name;
  }
  // In some archives the names are whole paths of the disc, of which a mod can leave out all but the last part.
  for (size_t i = 1; i < name; ++i) {
    if (parts[i] != "data") continue;
    parts.erase(parts.begin() + static_cast<std::ptrdiff_t>(i), parts.begin() + static_cast<std::ptrdiff_t>(name));
    break;
  }
  std::string place;
  for (const std::string& part : parts) place += (place.empty() ? "" : "/") + part;
  return place;
}

std::string OwnCourse(const ModChanges& changes, const CourseFiles& game) {
  std::string found;
  for (const std::string& place : game.places) {
    const std::string ground = place.substr(place.rfind('/') + 1) + game.ground;
    const bool own = std::any_of(changes.begin(), changes.end(), [&](const std::string& c) { return c == place || c == place + game.ground || c == place + "/" + ground; });
    if (own && !found.empty()) return {};
    if (own) found = place;
  }
  return found;
}

ModChanges Besides(const ModChanges& changes, const std::string& course) {
  ModChanges rest = changes;
  // Some of a course's files have names that are cut short, but none is anywhere else.
  std::erase_if(rest, [&](const std::string& c) { return c.starts_with(course.substr(0, course.rfind('/') + 1)); });
  return rest;
}

ModChanges ChangedWithin(std::string_view path, std::string_view text) {
  std::string file = Lower(path);
  ModChanges changes;
  if (file.ends_with(".csv")) {
    file.resize(file.size() - 4);
    if (!file.ends_with(".loc")) file += ".loc";
    // index,hash,text: the hash says which one it is where there is one. A text in quotes can have lines and commas in it.
    std::string field[2];
    int column = 0;
    bool quoted = false;
    const auto line = [&] {
      const auto trim = [](std::string s) {
        std::erase_if(s, [](char c) { return c == ' ' || c == '"' || c == '\r'; });
        return Lower(s);
      };
      const std::string index = trim(field[0]), hash = trim(field[1]);
      if (Digits(index)) changes.push_back(ChangedPlace(file) + "/" + (hash.empty() || hash.find_first_not_of("0x") == std::string::npos ? index : "#" + hash));
      field[0].clear(), field[1].clear(), column = 0;
    };
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    for (const char c : text) {
      if (c == '"') quoted = !quoted;
      if (c == '\n' && !quoted) line();
      else if (c == ',' && !quoted) ++column;
      else if (column < 2) field[column] += c;
    }
    line();
  } else if (file.ends_with(".add.inf") && !file.ends_with("playlist.add.inf")) {  // what is added to a playlist takes nothing's place
    const std::string songs = ChangedPlace(file.substr(0, file.size() - 8) + ".inf");
    for (size_t at = 0; at < text.size();) {
      const size_t end = std::min(text.find('\n', at), text.size());
      std::string_view line = text.substr(at, end - at);
      at = end + 1;
      line.remove_prefix(std::min(line.find_first_not_of(" \t"), line.size()));
      if (const size_t close = line.find(']'); line.starts_with('[') && close != std::string_view::npos) changes.push_back(songs + "/" + Lower(line.substr(1, close - 1)));
    }
  }
  return changes;
}

Overlap OverlapOf(const ModChanges& of, const ModChanges& with) {
  Overlap o;
  for (size_t i = 0; i < of.size(); ++i) {
    if (std::binary_search(with.begin(), with.end(), of[i])) o.same.push_back(static_cast<u32>(i));
    if (Within(with, of[i])) {
      o.covered.push_back(static_cast<u32>(i));
    } else {
      const std::string folder = of[i] + "/";
      const auto part = std::lower_bound(with.begin(), with.end(), folder);
      if (part == with.end() || !part->starts_with(folder)) continue;
    }
    ++o.count;
  }
  return o;
}

std::vector<ModRelations> ModRelating::Of(const std::vector<WorkshopMod>& mods) {
  std::map<std::pair<Changes, Changes>, Overlap> now;
  std::vector<ModRelations> all(mods.size());
  for (size_t i = 0; i < mods.size(); ++i) {
    const WorkshopMod& m = mods[i];
    if (!m.fault.empty()) continue;
    ModRelations& r = all[i];
    std::vector<u32> covered;
    for (size_t j = 0; j < mods.size(); ++j) {
      const WorkshopMod& o = mods[j];
      if (i == j || !o.enabled || !o.fault.empty() || o.gameId != m.gameId || o.listedFrom != m.listedFrom || !m.changes || !o.changes) continue;
      const std::pair key{m.changes, o.changes};
      const auto had = known_.find(key);
      const Overlap& shared = now.emplace(key, had != known_.end() ? had->second : OverlapOf(*m.changes, *o.changes)).first->second;
      // A pack for PCSX2 goes only over textures that are still the game's own, so one that comes after a mod with other files
      // takes nothing from it: they go together.
      const bool apart = mods[std::max(i, j)].pack;
      const std::vector<u32>& lost = apart ? shared.same : shared.covered;
      const int count = apart ? static_cast<int>(shared.same.size()) : shared.count;
      if (count == 0) continue;
      r.others.push_back({o.name, count, j > i});
      if (j > i) covered.insert(covered.end(), lost.begin(), lost.end());
    }
    std::sort(covered.begin(), covered.end());
    covered.erase(std::unique(covered.begin(), covered.end()), covered.end());
    r.hidden = !covered.empty() && covered.size() == m.changes->size() && !m.wears;
    std::stable_sort(r.others.begin(), r.others.end(), [](const auto& a, const auto& b) { return a.count > b.count; });
    for (const std::string& id : m.requires_) {
      const auto it = std::find_if(mods.begin(), mods.end(), [&](const WorkshopMod& o) { return o.gameId == m.gameId && o.id == id && o.fault.empty(); });
      if (it != mods.end() && !it->enabled) r.needs.push_back(std::format("{}, which is off", it->name));
      // SSX Online's list leaves mods out that are for the game itself, and what such a one brings isn't needed there.
      else if (it == mods.end() && m.listedFrom.empty()) r.needs.push_back(std::format("{}, which isn't here", id));
    }
  }
  known_ = std::move(now);
  return all;
}

}  // namespace ssx::launcher
