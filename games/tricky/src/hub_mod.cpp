#include "ssx/games/tricky/hub_mod.h"

#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/games/tricky/events.h"
#include "ssx/platform/png.h"
#include "ssx/vfs/file_set.h"
#include "ssx/vfs/zip_writer.h"

#include <algorithm>
#include <format>
#include <map>
#include <set>

namespace ssx::games::tricky {
namespace {

constexpr u64 kMostFile = 32u << 20;
constexpr u64 kMostText = 4u << 20;
constexpr u32 kLongestSide = 4096;  // as for any mod's picture
constexpr u32 kLongestPreview = 2048;
constexpr size_t kMostPictures = 200;
constexpr const char* kTypes[] = {"BX", "Freestyle", "Alpine"};

std::string Lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  return out;
}

// The words of a name, in small letters: "bx and freestyle" and "mac1_suit_st_b" alike. Numbers at the end of one don't count.
std::vector<std::string> Words(std::string_view name) {
  std::vector<std::string> words(1);
  for (const char c : Lower(name)) {
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) words.back() += c;
    else if (!words.back().empty()) words.emplace_back();
  }
  for (std::string& w : words) {
    while (!w.empty() && w.back() >= '0' && w.back() <= '9') w.pop_back();
  }
  std::erase(words, std::string());
  return words;
}
bool Has(const std::vector<std::string>& words, std::string_view word) { return std::find(words.begin(), words.end(), word) != words.end(); }

// What of a rider a picture is: our name for it, the game's, what its maps' names begin with, and what else its folder is called.
struct Part {
  const char *ours, *game, *maps;
  std::initializer_list<const char*> folders;
};
const Part kParts[] = {{"Suit", "suit", "st", {"suit", "body", "suits", "outfit"}}, {"Boots", "boot", "bt", {"boot", "boots"}}, {"Headwear", "helm", "hm", {"helm", "helmet", "headwear"}}, {"Head", "head", "hd", {"head"}}, {"Board", "bord", "bd", {"bord", "board", "boards"}}};

struct Found {
  const Part* part = nullptr;
  const char* map = "";  // "_b" a bump map, "_g" a gloss map
  std::string rider;     // whose it says it is; may be empty
  std::vector<int> types;  // of boards, by kTypes
  const vfs::FileSet::Entry* file = nullptr;
};

const EventCharacter* RiderIn(const std::vector<std::string>& words) {
  for (const EventCharacter& c : EventCharacters()) {
    if (!c.cheat && (Has(words, c.artKey) || Has(words, Words(c.name).front()))) return &c;
  }
  return nullptr;
}

Found Look(const vfs::FileSet::Entry& e) {
  Found f{.file = &e};
  const size_t slash = e.name.rfind('/');
  const std::string last = e.name.substr(slash == std::string::npos ? 0 : slash + 1);
  const std::vector<std::string> words = Words(std::string_view(last).substr(0, last.size() - 4));
  for (const Part& p : kParts) {
    for (size_t i = 0; i + 1 < words.size(); ++i) {
      if (words[i] == p.maps && (words[i + 1] == "b" || words[i + 1] == "g")) f.part = &p, f.map = words[i + 1] == "b" ? "_b" : "_g";
    }
  }
  for (const Part& p : kParts) {
    if (!f.part && Has(words, p.game)) f.part = &p;
  }
  if (const EventCharacter* const rider = RiderIn(words)) f.rider = rider->artKey;
  for (int t = 0; t < 3; ++t) {
    if (Has(words, Lower(kTypes[t]))) f.types.push_back(t);
  }
  if (!f.part && !f.types.empty()) f.part = &kParts[4];
  if (!f.part && slash != std::string::npos) {
    const std::string path = Lower(e.name.substr(0, slash)), folder = path.substr(path.rfind('/') + 1);
    for (const Part& p : kParts) {
      if (std::any_of(p.folders.begin(), p.folders.end(), [&](const char* name) { return folder == name; })) f.part = &p;
    }
  }
  return f;
}

std::string Cut(std::string text, size_t most) {  // never within a letter
  if (text.size() > most) {
    while (most > 0 && (static_cast<u8>(text[most]) & 0xC0) == 0x80) --most;
    text.resize(most);
  }
  while (text.ends_with(' ')) text.pop_back();
  return text;
}

std::string FolderName(std::string_view name) {
  std::string out;
  for (const char c : name) out += static_cast<u8>(c) < 0x20 || std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos ? '-' : c;
  while (out.ends_with('.') || out.ends_with(' ')) out.pop_back();
  return out.empty() ? "Mod" : out;
}

}  // namespace

HubMod ConvertHubMod(const std::string& path, const HubListing& listing, const std::function<std::vector<u8>(const Image&)>& png, const std::string& to, std::string& error) {
  const auto refuse = [&](std::string why) { return error = std::move(why), HubMod::Refused; };
  const bool listed = !listing.name.empty();
  vfs::FileSet from;
  if (!from.Open(path, error)) return listed ? HubMod::Refused : HubMod::NotOne;

  const vfs::FileSet::Entry *preview = nullptr, *details = nullptr;
  std::vector<const vfs::FileSet::Entry*> open, loose;  // those in OpenTricky's folder, and in none of the two
  for (const vfs::FileSet::Entry& e : from.Entries()) {
    const std::string low = "/" + Lower(e.name), last = low.substr(low.rfind('/') + 1);
    if (last == "preview.png" && !preview) preview = &e;
    else if (last == "texture.json" && !details) details = &e;
    else if (!last.ends_with(".png") || last == "preview.png" || low.find("/retricky/") != std::string::npos) continue;
    else (low.find("/opentricky/") != std::string::npos ? open : loose).push_back(&e);
  }
  if (!listed && open.empty()) return HubMod::NotOne;
  const std::vector<const vfs::FileSet::Entry*>& pictures = open.empty() ? loose : open;
  if (pictures.size() > kMostPictures) return refuse("It has more pictures than a mod for a rider or a board can have.");

  // What ReTricky's half says of both: what the mod is called, whose outfits are in it and for which types of boards it is.
  std::string title, author, version, about;
  std::string rider;
  std::set<int> types;
  std::vector<u8> bytes;
  JsonValue json;
  if (std::string wrong; details && from.Read(*details, kMostText, bytes) && ParseJson({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, json, wrong)) {
    const auto text = [&](const char* name) { return json.Text(name) ? *json.Text(name) : std::string(); };
    title = text("title"), author = text("author"), version = text("version"), about = text("description");
    if (const JsonValue* const items = json.Find("items"); items && items->type == JsonValue::Type::Array) {
      for (const JsonValue& item : items->items) {
        if (const std::string* const who = item.Text("rider"); who && rider.empty()) {
          if (const EventCharacter* const c = RiderIn(Words(*who))) rider = c->artKey;
        }
        for (int t = 0; t < 3; ++t) {
          if (const std::string* const type = item.Text("boardType"); type && Lower(*type) == Lower(kTypes[t])) types.insert(t);
        }
      }
    }
  }
  if (listed) author = listing.author, version = listing.version, about = listing.about;
  std::string name = listed ? listing.name : title;
  if (name.empty()) {
    name = path.substr(path.find_last_of("/\\") + 1);
    name = name.substr(0, name.rfind('.'));
  }
  if (title.empty()) {  // "... for Kaori": the outfit is in her list anyway, where only 32 letters fit
    title = name;
    const size_t end = Lower(title).rfind(" for ");
    if (end != std::string::npos && end > 0 && RiderIn(Words(title.substr(end + 5)))) title.resize(end);
  }
  const std::vector<std::string> said = Words(name + " " + about);

  std::map<std::string, std::map<std::string, const vfs::FileSet::Entry*>> outfits;  // by rider, by our name for the picture
  std::map<int, std::map<std::string, const vfs::FileSet::Entry*>> boards;           // by type
  std::vector<Found> found;
  for (const vfs::FileSet::Entry* const e : pictures) found.push_back(Look(*e));
  for (const Found& f : found) {  // whoever one of the pictures names has those that name nobody
    if (rider.empty() && f.part && f.part != &kParts[4]) rider = f.rider;
  }
  if (const EventCharacter* const c = rider.empty() ? RiderIn(said) : nullptr) rider = c->artKey;
  if (types.empty()) {
    for (int t = 0; t < 3; ++t) {
      if (Has(said, Lower(kTypes[t]))) types.insert(t);
    }
  }
  for (Found& f : found) {
    if (!f.part && found.size() == 1) f.part = &kParts[0];  // one picture for a rider, with a name that says nothing: what they wear
    if (!f.part) {
      log::Info("Tricky Hub: {} in {} is left out: its name doesn't say what it is", f.file->name, name);
      continue;
    }
    if (f.part == &kParts[4]) {
      if (f.types.empty()) f.types.assign(types.begin(), types.end());
      for (const int t : f.types) boards[t].emplace(std::string("Board") + f.map, f.file);
    } else if (const std::string who = f.rider.empty() ? rider : f.rider; !who.empty()) {
      outfits[who].emplace(std::string(f.part->ours) + f.map, f.file);
    }
  }
  std::erase_if(boards, [](const auto& b) { return !b.second.contains("Board"); });  // maps alone are no board
  std::erase_if(outfits, [](const auto& o) { return std::all_of(o.second.begin(), o.second.end(), [](const auto& p) { return p.first.find('_') != std::string::npos; }); });
  if (outfits.empty() && boards.empty()) return refuse("There are no pictures in it that SSX Universe knows a place for.");

  std::string id = listing.id;
  if (id.empty()) {
    for (const char c : Lower(title)) id += (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ? c : id.empty() || id.back() == '-' ? '\0' : '-';
    std::erase(id, '\0');
    id = id.substr(0, 40);
    while (id.ends_with('-')) id.pop_back();
    id = "tricky-hub." + (id.empty() ? "mod" : id);
  }
  const auto bytesOf = [](const std::string& s) { return std::span<const u8>(reinterpret_cast<const u8*>(s.data()), s.size()); };
  const std::string full = "It couldn't be written. Is the disk full?";
  vfs::ZipWriter zip;
  const std::string mod = std::format("{{\n  \"format\": 2,\n  \"id\": {},\n  \"game\": \"tricky\",\n  \"name\": {},\n  \"author\": {},\n  \"version\": {},\n  \"type\": \"{}\",\n  \"description\": {}\n}}\n", JsonQuoted(id), JsonQuoted(Cut(name, 64)), JsonQuoted(author), JsonQuoted(version),
                                      outfits.empty() ? "board" : "outfit", JsonQuoted(about));
  if (!zip.Open(to) || !zip.Add("mod.json", bytesOf(mod))) return refuse(full);

  Image image;
  std::map<const vfs::FileSet::Entry*, std::vector<u8>> packed;  // one can be for several types of boards
  const auto put = [&](const std::string& folder, const std::map<std::string, const vfs::FileSet::Entry*>& parts) {
    for (const auto& [as, e] : parts) {
      std::vector<u8>& its = packed[e];
      if (its.empty()) {
        if (!from.Read(*e, kMostFile, bytes) || !platform::DecodePng(bytes, kLongestSide, image)) return error = e->name.substr(e->name.rfind('/') + 1) + " in it is damaged or too big.", false;
        if (as.ends_with("_b")) {  // the Xbox's have red to the left and green up, a mod's right and down
          for (size_t p = 0; p < image.rgba.size(); p += 4) image.rgba[p] = static_cast<u8>(255 - image.rgba[p]), image.rgba[p + 1] = static_cast<u8>(255 - image.rgba[p + 1]);
        }
        its = png(image);
      }
      if (!zip.Add(folder + as + ".png", its, true)) return error = full, false;
    }
    return true;
  };
  for (const auto& [who, parts] : outfits) {
    const auto c = std::find_if(EventCharacters().begin(), EventCharacters().end(), [&](const EventCharacter& k) { return k.artKey == who; });
    const std::string folder = std::format("Outfits/{}{}/", FolderName(title), outfits.size() > 1 ? " " + who : "");
    if (!zip.Add(folder + "outfit.json", bytesOf(std::format("{{ \"name\": {}, \"character\": {} }}\n", JsonQuoted(Cut(title, 32)), JsonQuoted(c->name))))) return refuse(full);
    if (!put(folder, parts)) return HubMod::Refused;
  }
  for (const auto& [type, parts] : boards) {
    const std::string folder = std::format("Boards/{} {}/", FolderName(title), kTypes[type]);
    if (!zip.Add(folder + "board.json", bytesOf(std::format("{{ \"name\": {}, \"type\": \"{}\" }}\n", JsonQuoted(Cut(title, 32)), kTypes[type])))) return refuse(full);
    if (!put(folder, parts)) return HubMod::Refused;
  }
  if (preview && from.Read(*preview, kMostFile, bytes) && platform::DecodePng(bytes, kLongestPreview, image) && !zip.Add("icon.png", png(image))) return refuse(full);
  if (!zip.Close()) return refuse(full);
  error.clear();
  log::Info("Tricky Hub: {} converted, {} outfits and {} boards", name, outfits.size(), boards.size());
  return HubMod::Converted;
}

}  // namespace ssx::games::tricky
