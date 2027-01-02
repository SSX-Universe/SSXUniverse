#include "ssx/games/common/mod_overlay.h"

#include "ssx/core/json.h"
#include "ssx/core/packed_image.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/loc.h"
#include "ssx/games/common/song_list.h"
#include "ssx/platform/file_part.h"
#include "ssx/platform/filesystem.h"

#include "../port/mod_files.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <future>
#include <mutex>
#include <optional>
#include <set>
#include <thread>
#include <utility>

namespace ssx::games::common {
namespace {

using Bytes = std::vector<u8>;

constexpr u32 kSector = 2048;              // archives begin their files on whole ones of the disc
constexpr u64 kMostArchive = 0x7FFFFFFF;   // the games count in signed 32 bits
constexpr u64 kMostMade = 64 * 1024 * 1024;  // a texture file; the discs' largest are a few MB
constexpr u32 kLongestSide = 4096;         // of a picture, as platform::DecodePng is asked for
constexpr u64 kMostDetails = 64 * 1024;    // an outfit.json or a board.json
constexpr size_t kLongestName = 32;        // of an outfit or a board, in letters
constexpr size_t kLongestCourse = 48, kLongestAbout = 120;
constexpr size_t kLongestDetail = 29;      // of what a loading screen says of a course (loadmodules.h)
constexpr u64 kMostBank = 16 * 1024 * 1024, kMostCameras = 4 * 1024 * 1024;
constexpr int kMostPiece = 0x7FFF;         // the game's numbers for pieces are 16 bits
constexpr int kTries = 4;                // somebody waits for thousands of these

std::string Lower(std::string s) {
  for (char& c : s) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  return s;
}

u32 Le32(const Bytes& d, size_t at) { return d[at] | (u32{d[at + 1]} << 8) | (u32{d[at + 2]} << 16) | (u32{d[at + 3]} << 24); }
void PutLe32(Bytes& d, size_t at, u32 v) {
  for (int i = 0; i < 4; ++i) d[at + static_cast<size_t>(i)] = static_cast<u8>(v >> (8 * i));
}
u32 Be(const Bytes& d, size_t at, u32 bytes) {
  u32 v = 0;
  for (u32 i = 0; i < bytes; ++i) v = (v << 8) | d[at + i];
  return v;
}
void PutBe(Bytes& d, size_t at, u32 bytes, u64 v) {
  for (u32 i = 0; i < bytes; ++i) d[at + i] = static_cast<u8>(v >> (8 * (bytes - 1 - i)));
}

u64 Be64(const u8* d) {
  u64 v = 0;
  for (int i = 0; i < 8; ++i) v = (v << 8) | d[i];
  return v;
}

// A file, or a part of one.
struct Part {
  std::string path;
  u64 offset = 0, size = 0;
};

bool ReadPart(const Part& p, Bytes& out) {
  platform::FileReader file;
  out.resize(static_cast<size_t>(p.size));
  return file.Open(p.path) && (out.empty() || file.ReadAt(p.offset, out.data(), out.size()));
}

// An archive's table: BIGF and BIG4 (places and sizes of 4 bytes) and the older C0 FB (3 bytes).
struct Table {
  bool old = false;
  Bytes bytes;             // the header with all of its entries
  size_t trailer = 0;      // of its end: a note of the tool that made it
  struct Entry {
    size_t at = 0;         // in bytes
    std::string name;      // lower case, with '/'
    u64 offset = 0, size = 0;
  };
  std::vector<Entry> entries;
  u32 Width() const { return old ? 3 : 4; }
};

bool ReadTable(const Part& archive, Table& t) {
  Bytes head;
  if (!ReadPart({archive.path, archive.offset, std::min<u64>(archive.size, 16)}, head) || head.size() < 16) return false;
  t.old = head[0] == 0xC0 && head[1] == 0xFB;
  if (!t.old && (std::memcmp(head.data(), "BIG", 3) != 0 || (head[3] != 'F' && head[3] != '4'))) return false;
  const u64 size = t.old ? Be(head, 2, 2) + 4 : Be(head, 12, 4);
  if (size < 16 || size > archive.size || size > kMostMade || !ReadPart({archive.path, archive.offset, size}, t.bytes)) return false;
  const u32 count = t.old ? Be(head, 4, 2) : Be(head, 8, 4), width = t.Width();
  size_t at = t.old ? 6 : 16;
  for (u32 i = 0; i < count; ++i) {
    if (t.bytes.size() - at < 2 * width + 1) return false;
    const size_t name = at + 2 * width;
    const void* const end = std::memchr(t.bytes.data() + name, 0, t.bytes.size() - name);
    if (!end) return false;
    const size_t length = static_cast<size_t>(static_cast<const u8*>(end) - t.bytes.data()) - name;
    t.entries.push_back({at, Lower(std::string(reinterpret_cast<const char*>(t.bytes.data()) + name, length)), Be(t.bytes, at, width), Be(t.bytes, at + width, width)});
    at = name + length + 1;
    if (at > t.bytes.size()) return false;
  }
  t.trailer = t.bytes.size() - at;
  return true;
}

// Puts marks into a texture file's pictures (SHPS). Those that can't have one are noted.
struct Mark {
  u32 id = 0;
  std::string file;  // for a note
  std::array<u8, kPictureMark> own = {};  // what the mark went over
};
bool MarkShapes(Bytes& d, std::map<u32, Mark>& marks, std::vector<std::string>& notes) {
  if (d.size() < 16 || std::memcmp(d.data(), "SHPS", 4) != 0) return false;
  const u32 count = Le32(d, 8);
  if (count > (d.size() - 16) / 8) return false;
  std::vector<u32> starts;
  for (u32 i = 0; i < count; ++i) starts.push_back(Le32(d, 16 + size_t{i} * 8 + 4));
  std::sort(starts.begin(), starts.end());
  const size_t whole = d.size();
  std::set<u32> done;  // two names can be of one picture
  for (auto& [index, mark] : marks) {
    const auto note = [&](const char* why) {
      if (!mark.file.empty()) notes.push_back(mark.file + ": " + why);
    };
    if (index >= count) {
      note("the game's file has no picture of that number");
      continue;
    }
    const u32 begin = Le32(d, 16 + size_t{index} * 8 + 4);
    const auto next = std::upper_bound(starts.begin(), starts.end(), begin);
    const size_t end = next == starts.end() ? whole : std::min<size_t>(*next, whole);
    if (begin >= end || !done.insert(begin).second) {
      note(begin >= end ? "the game's picture is damaged" : "that picture is the same one as another");
      continue;
    }
    // Records, each with its type, its length and, for pictures, its size. The picture's comes first, or after others' tables.
    size_t at = begin;
    u8 type = 0;
    while (at + 16 <= end) {
      type = d[at];
      if ((type & 0x7F) == 1 || (type & 0x7F) == 2 || (type & 0x7F) == 5 || type == 0 || type == 112) break;
      const size_t length = type == 124 ? ((size_t{Le32(d, at + 4)} * 8 + 8 + 15) & ~size_t{15}) : size_t{d[at + 1]} | (size_t{d[at + 2]} << 8) | (size_t{d[at + 3]} << 16);
      if (length == 0 || length > end - at) break;
      at += length;
      type = 0;
    }
    const u8 kind = type & 0x7F;
    if (at + 16 > end || (kind != 1 && kind != 2 && kind != 5)) {
      note("the game's picture is of a kind that can't be replaced yet");
      continue;
    }
    const size_t length = size_t{d[at + 1]} | (size_t{d[at + 2]} << 8) | (size_t{d[at + 3]} << 16);
    const size_t recordEnd = length >= 16 && length <= end - at ? at + length : end;
    const size_t texels = size_t{d[at + 4]} * 1 + (size_t{d[at + 5]} << 8), rows = size_t{d[at + 6]} + (size_t{d[at + 7]} << 8);
    const size_t pixels = kind == 1 ? texels * rows / 2 : kind == 2 ? texels * rows : texels * rows * 4;
    u8 bytes[kPictureMark];
    ::port::write_picture_mark(bytes, mark.id);
    if (pixels < kPictureMark) {
      note("the game's picture is too small to be replaced");
    } else if (type & 0x80) {  // packed: unpacked, marked and packed again, in a copy at the file's end
      Bytes unpacked;
      if (!RefPackDecompress(std::span<const u8>(d).subspan(at + 16, recordEnd - at - 16), unpacked) || unpacked.size() < kPictureMark) {
        note("the game's picture is damaged");
        continue;
      }
      std::memcpy(mark.own.data(), unpacked.data(), kPictureMark);
      std::memcpy(unpacked.data(), bytes, kPictureMark);
      Bytes packed = RefPackCompress(unpacked, kTries);
      packed.resize((packed.size() + 15) & ~size_t{15});
      if (packed.size() + 16 > 0xFFFFFF) continue;
      while (d.size() % 128 != 0) d.push_back(0);
      const size_t to = d.size();
      const Bytes before(d.begin() + begin, d.begin() + static_cast<std::ptrdiff_t>(at) + 16), after(d.begin() + static_cast<std::ptrdiff_t>(recordEnd), d.begin() + static_cast<std::ptrdiff_t>(end));
      d.insert(d.end(), before.begin(), before.end());
      const size_t record = d.size() - 16;
      const u32 size = after.empty() && length == 0 ? 0 : static_cast<u32>(packed.size() + 16);
      for (int i = 0; i < 3; ++i) d[record + 1 + static_cast<size_t>(i)] = static_cast<u8>(size >> (8 * i));
      d.insert(d.end(), packed.begin(), packed.end());
      d.insert(d.end(), after.begin(), after.end());
      for (u32 i = 0; i < count; ++i) {
        if (Le32(d, 16 + size_t{i} * 8 + 4) == begin) PutLe32(d, 16 + size_t{i} * 8 + 4, static_cast<u32>(to));
      }
    } else if (recordEnd - at - 16 < kPictureMark) {
      note("the game's picture is damaged");
    } else {
      std::memcpy(mark.own.data(), d.data() + at + 16, kPictureMark);
      std::memcpy(d.data() + at + 16, bytes, kPictureMark);
    }
  }
  PutLe32(d, 4, static_cast<u32>(d.size()));
  return true;
}

// "0012.png": 12, a picture, "0012_b.png" its bump map and "0012_g.png" its gloss map. Nothing for any other name.
enum class PictureKind { Colour, Bump, Gloss };
struct PictureName {
  u32 number = 0;
  PictureKind kind = PictureKind::Colour;
};
std::optional<PictureName> PictureNumber(const std::string& name) {
  if (!name.ends_with(".png")) return {};
  std::string_view digits = std::string_view(name).substr(0, name.size() - 4);
  PictureName out;
  if (digits.ends_with("_b")) out.kind = PictureKind::Bump;
  if (digits.ends_with("_g")) out.kind = PictureKind::Gloss;
  if (out.kind != PictureKind::Colour) digits.remove_suffix(2);
  if (digits.empty() || digits.size() > 6) return {};
  for (const char c : digits) {
    if (c < '0' || c > '9') return {};
    out.number = out.number * 10 + static_cast<u32>(c - '0');
  }
  return out;
}

// The bump ("_b") or gloss map ("_g") that lies beside an outfit's or a board's picture, or none.
std::string MapBeside(const std::string& png, const char* ending) {
  const size_t dot = png.rfind('.');
  const std::string map = dot == std::string::npos ? "" : png.substr(0, dot) + ending + png.substr(dot);
  return !map.empty() && platform::PathExists(map) ? map : "";
}

// A name for a game to write, a letter with each byte.
std::string GameText(std::string_view given, size_t longest) {
  std::string name;
  for (const char c : given) {
    if ((static_cast<u8>(c) & 0xC0) == 0x80) continue;  // of one that was written already
    if (name.size() < longest) name += c >= 0x20 && c < 0x7F ? c : '?';
  }
  return name;
}

// What the game calls somebody's texture, without its ending.
std::string OutfitFile(const std::string& character, const OutfitRules::Texture& t) { return character + (t.perOutfit ? "1_" : "_") + t.part; }

struct Builder {
  std::string install, out;
  ModOverlay& result;
  std::map<std::string, Part> installed;                          // by path, lower case
  std::set<std::string> folders;                                  // the install's
  std::map<std::string, Part> files;                              // the mods' own, whole
  std::map<std::string, std::map<std::string, std::pair<Part, std::string>>> members;  // by archive, then by name; with the name as written
  struct Png {
    std::string path, shown;  // for notes; none if there are to be none
    u32 width = 0, height = 0;  // if they are known
    std::string bump = {}, gloss = {};  // its maps; there can be these alone
    int white = 255;  // what its white is to be
  };
  std::map<std::pair<std::string, std::string>, std::map<u32, Png>> pictures;  // by archive (or none) and texture file
  struct Picture {
    std::string path;  // none: the game's own stays, and has maps
    u32 width = 0, height = 0;
    struct Map {
      std::string path;
      u32 width = 0, height = 0;
    } bump = {}, gloss = {};
    int white = 255;
    std::array<u8, kPictureMark> own = {};  // without a path: what the game's has where its mark is
  };
  std::vector<Picture> marked;  // by id, from 1
  struct Numbered {
    u32 number = 0, id = 0;
    std::string archive;
  };
  std::vector<Numbered> numbered;
  platform::FileWriter made;  // what is written goes into one file: thousands of them take their time
  u64 madeSize = 0;
  std::string madePath;
  const std::atomic<bool>* stop = nullptr;
  platform::PartReader reader = {};          // of the pictures
  std::map<std::string, u32> markedAs = {};  // one picture can be for many textures
  const LevelRules* rules = nullptr;
  bool Stopped() const { return stop && *stop; }

  void List(const std::string& folder, const std::string& inside, std::vector<std::pair<std::string, Part>>& to, std::set<std::string>* dirs, int depth = 0) {
    if (depth > 32) return;
    for (const platform::DirectoryEntry& e : platform::ListDirectory(folder)) {
      const std::string path = platform::JoinPath(folder, e.name), name = inside.empty() ? e.name : inside + "/" + e.name;
      if (e.isDirectory) {
        if (dirs) dirs->insert(Lower(name));
        List(path, name, to, dirs, depth + 1);
      } else {
        to.push_back({name, {path, 0, e.size}});
      }
    }
  }

  const Part* Whole(const std::string& key) const {
    if (const auto it = files.find(key); it != files.end()) return &it->second;
    const auto it = installed.find(key);
    return it == installed.end() ? nullptr : &it->second;
  }

  // The archive that a path leads into, and what is left of the path; none for a plain one.
  // Some are in two halves, as MUSIC.BIG and MUSIC2.BIG: then it is the one that has the file, or both for a new one.
  std::pair<std::vector<std::string>, std::string> Archives(const std::string& path) {
    const auto [archive, member] = Archive(path);
    if (archive.empty()) {
      const std::string key = Lower(path);
      return {WithPath(key), path};
    }
    std::vector<std::string> both = {archive};
    if (const std::string second = archive.substr(0, archive.size() - 4) + "2.big"; Whole(second)) {
      const auto has = [&](const std::string& a) {
        const std::string name = InArchive(a, Lower(member)).first;
        const Table& t = TableOf(a);
        return std::any_of(t.entries.begin(), t.entries.end(), [&](const Table::Entry& e) { return e.name == name; });
      };
      const bool one = has(archive), two = has(second);
      if (two && !one) both = {second};
      else if (one == two) both.push_back(second);
    }
    return {both, member};
  }

  std::pair<std::string, std::string> Archive(const std::string& path) const {
    for (size_t slash = path.find('/'); slash != std::string::npos; slash = path.find('/', slash + 1)) {
      std::string folder = Lower(path.substr(0, slash));
      if (folders.contains(folder)) continue;  // of the install: its files are themselves there
      if (!folder.ends_with(".big")) folder += ".big";
      if (Whole(folder)) return {folder, path.substr(slash + 1)};
    }
    return {};
  }

  // A file's name in an archive, for the one a mod gives. SSX Tricky's and SSX (2000)'s have the whole path of the disc in it
  // ("data/models/gari.ssh" in DATA/MODELS/GARI.BIG): there the end of it is enough, if only one has that.
  // What is changed within a file that isn't in an archive: its texts, or its songs. In the order of the mods.
  struct Change {
    Part part;
    std::string shown;
  };
  std::map<std::string, std::vector<Change>> changes;

  // The file that one of a mod's says to change so, if the game has it.
  std::string Changed(const std::string& key) const {
    if (key.ends_with(".csv")) {
      std::string loc = key.substr(0, key.size() - 4);
      if (!loc.ends_with(".loc")) loc += ".loc";
      if (Whole(loc)) return loc;
    } else if (key.ends_with(".add.inf") && Whole(key.substr(0, key.size() - 8) + ".inf")) {
      return key.substr(0, key.size() - 8) + ".inf";
    }
    return {};
  }

  // The archives that have a file under its whole path, for one that lies beside them as it did when the game was made (and in
  // mods for SSX Mod Manager, which unpacks them that way).
  std::vector<std::string> WithPath(const std::string& key) {
    std::vector<std::string> found;
    if (Whole(key)) return found;
    for (const auto& [name, part] : installed) {
      if (!name.ends_with(".big")) continue;
      const Table& t = TableOf(name);
      if (std::any_of(t.entries.begin(), t.entries.end(), [&](const Table::Entry& e) { return e.name == key; })) found.push_back(name);
    }
    return found;
  }

  std::map<std::string, Table> tables;  // of the archives, until one is another file
  const Table& TableOf(const std::string& archive) {
    const auto [it, fresh] = tables.try_emplace(archive);
    if (fresh && !ReadTable(*Whole(archive), it->second)) it->second = {};
    return it->second;
  }
  // With what else is to be written before a new one's: if all names have the same folder, so has that.
  std::pair<std::string, std::string> InArchive(const std::string& archive, const std::string& name) {
    const std::string* found = nullptr;
    for (const Table::Entry& e : TableOf(archive).entries) {
      const std::string& n = e.name;
      if (n == name) return {name, ""};
      if (!n.ends_with("/" + name)) continue;
      if (found && *found != n) return {name, ""};
      found = &n;
    }
    if (found) return {*found, ""};
    const std::vector<Table::Entry>& all = TableOf(archive).entries;
    const std::string folder = all.empty() ? "" : all.front().name.substr(0, all.front().name.rfind('/') + 1);
    if (folder.empty() || name.starts_with(folder) || !std::all_of(all.begin(), all.end(), [&](const Table::Entry& e) { return e.name.starts_with(folder); })) return {name, ""};
    return {folder + name, folder};
  }

  void Add(const ModFiles& mod) {
    std::vector<std::pair<std::string, Part>> all;
    List(mod.files, "", all, nullptr);
    for (const ModFiles::Placed& p : mod.placed) all.push_back({p.name, {p.path, p.offset, p.size}});
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<std::pair<std::string, Part>> inside;
    // Whole files first, archives before all others: what folders have goes into them.
    std::stable_partition(all.begin(), all.end(), [](const auto& f) { return Lower(f.first).ends_with(".big"); });
    std::vector<std::pair<std::string, Part>> pngs;
    for (const auto& [name, part] : all) {
      const std::string key = Lower(name);
      if (PictureNumber(key.substr(key.rfind('/') + 1)) && key.find('/') != std::string::npos) {
        pngs.push_back({name, part.offset == 0 && platform::PartReader::SizeOf(part.path) == part.size ? part : Part{platform::NameOfPart(part.path, part.offset, part.size), 0, part.size}});
      } else if (const std::string changed = Changed(key); !changed.empty()) {
        changes[changed].push_back({part, name});
      } else if (const auto [archives, member] = Archives(name); !archives.empty()) {
        for (const std::string& archive : archives) {
          const auto [memberKey, folder] = InArchive(archive, Lower(member));
          members[archive][memberKey] = {part, folder + member};
          pictures.erase({archive, memberKey});
        }
      } else {
        files[key] = part;
        members.erase(key);
        tables.erase(key);
        changes.erase(key);
        std::erase_if(pictures, [&](const auto& p) { return p.first.first == key || (p.first.first.empty() && p.first.second == key); });
      }
    }
    for (const auto& [name, part] : pngs) {
      const size_t slash = name.rfind('/');
      std::string texture = name.substr(0, slash);
      if (!Lower(texture).ends_with(".ssh")) texture += ".ssh";
      const auto [archives, member] = Archives(texture);
      const PictureName its = *PictureNumber(Lower(name.substr(slash + 1)));
      // A picture comes before its maps here, and takes those of the mods above away: they were made for other art.
      const auto set = [&](const std::string& archive, const std::string& file) {
        Png& png = pictures[{archive, file}][its.number];
        if (its.kind == PictureKind::Colour) return void(png = {.path = part.path, .shown = name, .white = mod.white ? mod.white(archive, file) : 255});
        (its.kind == PictureKind::Bump ? png.bump : png.gloss) = part.path;
        if (png.path.empty()) png.shown = name;
      };
      if (archives.empty()) set("", Lower(texture));
      for (const std::string& archive : archives) set(archive, InArchive(archive, Lower(member)).first);
    }
    std::map<std::pair<std::string, std::string>, bool> untouched;
    for (const ModPicture& p : mod.pictures) {
      const auto [it, fresh] = untouched.try_emplace({p.archive, p.file});
      if (fresh) it->second = Untouched(p.archive, p.file);
      if (!it->second) continue;
      // The same art in more detail, so what maps it has still fit.
      Png& png = pictures[{p.archive, p.file}][p.number];
      png.white = 255;
      png.path = p.place, png.shown.clear(), png.width = p.width, png.height = p.height;
    }
  }

  // Whether a texture file is still what the install has. Such pictures are for the game's own textures, which a mod's file has
  // others in the place of: another course, say.
  bool Untouched(const std::string& archive, const std::string& file) {
    constexpr std::string_view kStream = "/textures.ssh";  // of SSX 3's courses: no file, but in the archive (Streamed)
    const bool stream = archive.empty() && file.ends_with(kStream) && !Whole(file);
    if (stream) {
      const std::string from = file.substr(0, file.size() - kStream.size()) + ".big";
      return !files.contains(from) && !members.contains(from);
    }
    const auto of = members.find(archive);
    if (archive.empty() ? !files.contains(file) : !files.contains(archive) && (of == members.end() || !of->second.contains(file))) return true;
    Part first;
    if (const auto it = installed.find(archive.empty() ? file : archive); it != installed.end()) first = it->second;
    else return false;
    std::optional<Part> now;
    if (archive.empty()) {
      now = files.at(file);
    } else {
      const auto [t, fresh] = installedTables.try_emplace(archive);
      if (fresh && !ReadTable(first, t->second)) t->second = {};
      const auto had = std::find_if(t->second.entries.begin(), t->second.entries.end(), [&](const Table::Entry& e) { return e.name == file; });
      if (had == t->second.entries.end() || had->offset + had->size > first.size) return false;
      first = {first.path, first.offset + had->offset, had->size};
      if (const auto member = Member(archive, file)) now = member->first;
    }
    Bytes a, b;
    return now && now->size == first.size && first.size <= kMostMade && ReadPart(first, a) && ReadPart(*now, b) && a == b;
  }
  std::map<std::string, Table> installedTables;  // of archives that a mod has whole

  std::optional<Part> Make(const Bytes& bytes) {
    if (madePath.empty()) {
      madePath = platform::JoinPath(out, "changed.bin");
      if (!made.Open(madePath)) return {};
    }
    if (!bytes.empty() && !made.Write(bytes.data(), bytes.size())) return {};
    madeSize += bytes.size();
    return Part{madePath, madeSize - bytes.size(), bytes.size()};
  }

  // A PNG's place in `marked`, from 1; 0 if it can't be used. Its size is what its header says: the host reads the rest.
  u32 AddPicture(const Png& png) {
    const std::string key = png.path + "\n" + png.bump + "\n" + png.gloss + std::format("\n{}", png.white);
    // Without a picture each keeps the game's own, so that it is for this one alone.
    if (const auto had = markedAs.find(key); had != markedAs.end() && !png.path.empty()) return had->second;
    const auto sizeOf = [&](const std::string& path, const std::string& shown, u32 width, u32 height) {
      const PictureSize its = width > 0 ? PictureSize{width, height} : ReadPictureSize(reader, path);
      if (its.width == 0) result.notes.push_back(shown + (its.png ? ": it is larger than 4096 pixels" : ": it isn't a PNG"));
      return its;
    };
    Picture made{png.path};
    made.white = png.white;
    if (!png.path.empty()) {
      const PictureSize its = sizeOf(png.path, png.shown, png.width, png.height);
      if (its.width == 0) return 0;
      made.width = its.width, made.height = its.height;
    }
    for (const auto& [path, map] : {std::pair{&png.bump, &made.bump}, std::pair{&png.gloss, &made.gloss}}) {
      if (path->empty()) continue;
      if (const PictureSize its = sizeOf(*path, platform::FileName(*path), 0, 0); its.width > 0) *map = {*path, its.width, its.height};
    }
    if (made.path.empty() && made.bump.path.empty() && made.gloss.path.empty()) return 0;
    marked.push_back(std::move(made));
    return markedAs[key] = static_cast<u32>(marked.size());
  }

  // SSX 3's courses are one stream in an archive (".ssb") that shares its textures, each with a number of its own. The folder
  // "textures" in the archive's stands for them: the port changes them as they arrive. The archive, or none.
  std::string Streamed(const std::string& archive, const std::string& texture) {
    constexpr std::string_view kFolder = "textures.ssh";
    if (texture != kFolder && !texture.ends_with("/" + std::string(kFolder))) return {};
    // With the archive unpacked to a folder, this is a path of the install.
    const std::string folder = archive.empty() ? texture.substr(0, texture.size() - std::min(texture.size(), kFolder.size() + 1)) : "";
    const std::string name = archive.empty() ? folder + ".big" : archive;
    if (Whole(name)) {
      const Table& t = TableOf(name);
      return std::any_of(t.entries.begin(), t.entries.end(), [](const Table::Entry& e) { return e.name.ends_with(".ssb"); }) ? name : "";
    }
    const auto in = installed.lower_bound(folder + "/");
    for (auto it = in; !folder.empty() && it != installed.end() && it->first.starts_with(folder + "/"); ++it) {
      if (it->first.ends_with(".ssb")) return name;
    }
    return {};
  }

  // A texture file with the marks of its PNGs. Nothing if there is no such file, or it isn't one.
  std::optional<Bytes> Marked(const Part& from, const std::map<u32, Png>& pngs, bool& packed) {
    std::map<u32, Mark> marks = Marks(pngs);
    return Marked(from, marks, packed, result.notes);
  }
  std::map<u32, Mark> Marks(const std::map<u32, Png>& pngs) {
    std::map<u32, Mark> marks;
    for (const auto& [index, png] : pngs) {
      if (const u32 id = AddPicture(png); id != 0) marks[index] = {id, png.shown};
    }
    return marks;
  }
  static std::optional<Bytes> Marked(const Part& from, std::map<u32, Mark>& marks, bool& packed, std::vector<std::string>& notes) {
    Bytes bytes;
    if (from.size > kMostMade || !ReadPart(from, bytes)) return {};
    packed = IsRefPack(bytes);
    if (Bytes unpacked; packed) {
      if (!RefPackDecompress(bytes, unpacked)) return {};
      bytes = std::move(unpacked);
    }
    if (!MarkShapes(bytes, marks, notes)) return {};
    return bytes;
  }

  // A file of an archive, as the mods have it by now, and its name as it is written there. None if it isn't there.
  std::optional<std::pair<Part, std::string>> Member(const std::string& archive, const std::string& name) {
    if (const auto of = members.find(archive); of != members.end()) {
      if (const auto it = of->second.find(name); it != of->second.end()) return it->second;
    }
    const Part* const whole = Whole(archive);
    if (!whole) return {};
    const Table& t = TableOf(archive);
    const auto had = std::find_if(t.entries.begin(), t.entries.end(), [&](const Table::Entry& e) { return e.name == name; });
    if (had == t.entries.end() || had->offset + had->size > whole->size) return {};
    return std::pair{Part{whole->path, whole->offset + had->offset, had->size}, name};
  }

  // A copy of one of the archive's texture files with a mod's picture, as a new file of it. An empty name if the picture can't
  // be used, which is noted; nothing if a file can't be written.
  std::optional<std::string> AddTexture(const std::string& archive, const std::string& file, const std::string& png, const std::string& shown, const std::string& called) {
    const std::string base = InArchive(archive, file).first;
    const auto member = Member(archive, base);
    bool packed = false;
    const size_t before = marked.size();
    std::optional<Bytes> bytes = member ? Marked(member->first, {{0, {.path = png, .shown = shown, .bump = MapBeside(png, "_b"), .gloss = MapBeside(png, "_g")}}}, packed) : std::nullopt;
    if (!bytes) {
      result.notes.push_back(shown + ": the game has no texture for it");
      return std::string();
    }
    if (marked.size() == before) return std::string();  // noted already
    if (packed) bytes = RefPackCompress(*bytes, kTries);  // SSX (2000) counts on it
    const std::optional<Part> part = Make(*bytes);
    if (!part) return std::nullopt;
    const std::string named = std::format("{}{}.ssh", base.substr(0, base.rfind('/') + 1), called);
    members[archive][named] = {*part, named};
    return named;
  }

  // The boards of one mod, the same way.
  bool AddBoards(const OutfitRules& rules, const ModOutfits::Folder& from, std::string& list) {
    for (const FoundBoard& board : FindBoards(rules, from, result.notes)) {
      if (rules.pieces) {  // as with items
        const std::string icon = board.icon.empty() && rules.drawIcon ? rules.drawIcon(board) : board.icon;
        list += std::format("board {}\t{}\t{}\t{}\t{}\n", board.type, board.id, board.name, board.picture, icon);
        ++result.boards;
        continue;
      }
      const std::string shown = std::format("boards/{}/{}", board.id.substr(from.mod.size() + 1), platform::FileName(board.picture));
      const std::optional<std::string> named = AddTexture(rules.archive, rules.board + ".ssh", board.picture, shown, std::format("mod{}_bord", result.boards));
      if (!named) return false;
      if (named->empty()) continue;
      ++result.boards;
      list += std::format("board {}\t{}\t{}\t{}\n", board.type, board.id, board.name, *named);
    }
    return true;
  }

  // The outfits of one mod, each with its lines for the list. False if a file can't be written.
  bool AddOutfits(const ModOutfits& outfits, const ModOutfits::Folder& from, std::string& list) {
    const OutfitRules& rules = outfits.rules;
    for (const FoundOutfit& outfit : FindOutfits(rules, from, result.notes)) {
      if (rules.pieces) {  // nothing of the game's files changes: its port has the host lay them over the pieces' textures
        list += std::format("item {}\t{}\t{}\t{}\nhas paint\t{}\n", outfit.character, outfit.piece, outfit.id, outfit.name, outfit.pictures.front().second);
        if (!outfit.icon.empty()) list += std::format("has icon\t{}\n", outfit.icon);
        ++result.outfits;
        continue;
      }
      const std::string dir = outfit.id.substr(from.mod.size() + 1);
      std::string wears;
      for (const auto& [t, png] : outfit.pictures) {
        const std::optional<std::string> named = AddTexture(rules.archive, OutfitFile(outfit.character, *t) + ".ssh", png, std::format("outfits/{}/{}", dir, platform::FileName(png)),
                                                            std::format("mod{}_{}", result.outfits, t->part));
        if (!named) return false;
        if (!named->empty()) wears += std::format("wears {}\t{}\n", t->part, *named);
      }
      if (wears.empty()) continue;
      ++result.outfits;
      list += std::format("outfit {}\t{}\t{}\n", outfit.character, outfit.id, outfit.name) + wears;
    }
    return true;
  }

  // A course from a folder: its files into the copy of the archive, and those that stand in for others of the game's while it is
  // ridden. False if one can't be written.
  bool AddLevel(const ModFiles::Course& level, const std::string& copy, std::string& swaps) {
    const std::string which = copy.substr(copy.rfind('#'));
    const auto note = [&](std::string_view why) { result.notes.push_back(std::format("levels/{}: {}", level.id.substr(level.id.rfind('/') + 1), why)); };
    const auto swap = [&](const std::string& game, const std::string& own) { swaps += std::format("swap {}\t{}\n", game, own); };
    const auto partOf = [](const std::string& path) {
      const auto stamp = platform::StampOf(path);
      return Part{path, 0, stamp ? stamp->size : 0};
    };
    for (const auto& [ending, path] : level.parts) {
      std::string name = rules->folder + level.code + ending;
      // Some names are cut short in the archive ("elysiu_L.ssh").
      for (const Table::Entry& e : TableOf(copy).entries) {
        const std::string file = e.name.substr(e.name.rfind('/') + 1);
        if (file.ends_with(ending) && level.code.starts_with(file.substr(0, file.size() - ending.size()))) name = e.name;
      }
      members[copy][name] = {partOf(path), name};
    }
    for (const auto& [name, path] : level.banks) {
      const std::string key = Lower(rules->bankFolder + name);
      files[key + which] = partOf(path);
      swap(key, key + which);
    }
    if (!level.bankList.empty()) {
      const Part* const game = Whole(rules->bankList);
      const Part own = partOf(level.bankList);
      Bytes had, text;
      if (!game || own.size > kMostMade || !ReadPart(*game, had) || !ReadPart(own, text)) {
        note("its list of banks can't be read");
      } else {
        std::vector<std::string> said;
        const auto view = [](const Bytes& b) { return std::string_view(reinterpret_cast<const char*>(b.data()), b.size()); };
        const std::string merged = rules->mergeBanks(view(had), view(text), level.code, said);
        for (const std::string& s : said) note(s);
        const std::optional<Part> part = Make(Bytes(merged.begin(), merged.end()));
        if (!part) return false;
        files[rules->bankList + which] = *part;
        swap(rules->bankList, rules->bankList + which);
      }
    }
    if (!level.camera.empty()) {
      const Part own = partOf(level.camera);
      Bytes camera;
      const std::string wrong = own.size > kMostCameras || !ReadPart(own, camera) ? "it can't be read" : rules->checkCamera(camera);
      if (!wrong.empty()) {
        note(std::format("its camera file can't be used, {}", wrong));
      } else {
        files[level.cameraOf + which] = own;
        swap(level.cameraOf, level.cameraOf + which);
        swap("data/camera/base.cml", level.cameraOf);  // which the port looks in for what the course's own has not
      }
    }
    return true;
  }

  struct Piece {
    u64 at = 0;
    Part part;
  };

  // The archive with the mods' files in it.
  bool BuildArchive(const std::string& key, const std::map<std::string, std::pair<Part, std::string>>& own, std::vector<Piece>& pieces) {
    const Part whole = *Whole(key);
    Table t;
    if (!ReadTable(whole, t)) {
      result.notes.push_back(key + ": it isn't an archive that can be read");
      return false;
    }
    const u32 width = t.Width();
    const u64 mostPlace = t.old ? 0xFFFFFF : kMostArchive;
    // New ones go to the end of the table, and all files make room for it if it has grown too long.
    const char slash = std::find(t.bytes.begin(), t.bytes.end(), static_cast<u8>('/')) != t.bytes.end() ? '/' : '\\';
    const size_t tableBefore = t.bytes.size();
    std::map<std::string, std::vector<size_t>> places;
    for (const Table::Entry& e : t.entries) places[e.name].push_back(e.at);
    for (const auto& [name, file] : own) {
      if (Stopped()) return false;
      if (places.contains(name)) continue;
      std::string written = file.second;
      std::replace(written.begin(), written.end(), '/', slash);
      Bytes entry(2 * width);
      entry.insert(entry.end(), written.begin(), written.end());
      entry.push_back(0);
      const size_t at = t.bytes.size() - t.trailer;
      t.bytes.insert(t.bytes.begin() + static_cast<std::ptrdiff_t>(at), entry.begin(), entry.end());
      places[name].push_back(at);
    }
    u64 first = whole.size;
    for (const Table::Entry& e : t.entries) {
      if (e.offset != 0 && e.size != 0) first = std::min(first, e.offset);
    }
    const u64 moved = t.bytes.size() > tableBefore && t.bytes.size() > first ? (t.bytes.size() - first + kSector - 1) / kSector * kSector : 0;
    for (const Table::Entry& e : t.entries) {
      if (e.offset != 0) PutBe(t.bytes, e.at, width, e.offset + moved);
    }
    const u32 count = static_cast<u32>(t.entries.size() + std::count_if(own.begin(), own.end(), [&](const auto& f) {
      return std::none_of(t.entries.begin(), t.entries.end(), [&](const Table::Entry& e) { return e.name == f.first; });
    }));
    if (t.old && (t.bytes.size() - 4 > 0xFFFF || count > 0xFFFF)) {
      result.notes.push_back(key + ": there are too many files for this kind of archive");
      return false;
    }
    PutBe(t.bytes, t.old ? 4 : 8, t.old ? 2 : 4, count);
    PutBe(t.bytes, t.old ? 2 : 12, t.old ? 2 : 4, t.bytes.size() - (t.old ? 4 : 0));

    u64 end = whole.size + moved;
    std::vector<Piece> added;
    for (const auto& [name, file] : own) {
      if (Stopped()) return false;
      Part part = file.first;
      // One that the archive has packed is packed again: a loader may count on it.
      const auto had = std::find_if(t.entries.begin(), t.entries.end(), [&](const Table::Entry& e) { return e.name == name; });
      if (part.path != madePath && had != t.entries.end() && had->size >= 5 && had->offset + had->size <= whole.size && part.size > 0 && part.size < 0xFFFFFF) {
        Bytes start, bytes;
        if (ReadPart({whole.path, whole.offset + had->offset, 5}, start) && IsRefPack(start) && ReadPart(part, bytes) && !IsRefPack(bytes)) {
          const std::optional<Part> packed = Make(RefPackCompress(bytes, kTries));
          if (!packed) return false;
          part = *packed;
        }
      }
      const u64 at = (end + kSector - 1) / kSector * kSector;
      if (at > mostPlace || part.size > mostPlace || at + part.size > kMostArchive) {
        result.notes.push_back(std::format("{}/{}: the archive would be too large", key, file.second));
        // It is left as it was: an added one empty.
        continue;
      }
      for (const size_t place : places[name]) {
        PutBe(t.bytes, place, width, at);
        PutBe(t.bytes, place + width, width, part.size);
      }
      if (part.size > 0) added.push_back({at, part});
      end = at + part.size;
    }
    if (!t.old) PutLe32(t.bytes, 4, static_cast<u32>(end));
    const std::optional<Part> table = Make(t.bytes);
    if (!table) return false;
    pieces.push_back({0, *table});
    // What is between the table and the files, and the files.
    const u64 from = moved > 0 ? first : std::min<u64>(t.bytes.size(), whole.size);
    if (from < whole.size) pieces.push_back({from + moved, {whole.path, whole.offset + from, whole.size - from}});
    pieces.insert(pieces.end(), added.begin(), added.end());
    return true;
  }

  bool Build(const std::vector<ModFiles>& mods, const ModOutfits* outfits, std::string& error) {
    std::vector<std::pair<std::string, Part>> all;
    List(install, "", all, &folders);
    for (auto& [name, part] : all) installed[Lower(name)] = std::move(part);
    for (const ModFiles& mod : mods) Add(mod);
    struct Copied {
      const ModFiles::Course* course;
      std::string copy, swaps;
    };
    std::vector<Copied> courses;
    const auto add = [&](const ModFiles::Course& course) {
      const std::string& from = course.archive;
      if (!installed.contains(from)) {
        result.notes.push_back(std::format("{}: the game has no such course", from));
        return true;
      }
      // Its name isn't an archive's for anything that looks for those.
      const std::string copy = std::format("{}#{}", from, courses.size());
      installed[copy] = installed.at(from);
      // What mods change of the game's course is in it too, unless one has another course in its place: parts of two don't go together.
      const auto changed = members.find(from);
      const bool replaced = files.contains(from) || (changed != members.end() && std::any_of(changed->second.begin(), changed->second.end(), [&](const auto& m) {
        return m.first.substr(m.first.rfind('/') + 1) == course.code + ".pbd";
      }));
      if (replaced) {
        files[copy] = installed.at(copy);
      } else {
        if (changed != members.end()) members[copy] = std::map(changed->second);
        std::vector<std::pair<std::string, std::map<u32, Png>>> also;
        for (const auto& [texture, pngs] : pictures) {
          if (texture.first == from) also.emplace_back(texture.second, pngs);
        }
        for (auto& [name, pngs] : also) pictures[{copy, name}] = std::move(pngs);
      }
      courses.push_back({&course, copy, {}});
      return AddLevel(course, copy, courses.back().swaps);
    };
    for (const ModFiles& mod : mods) {
      for (const ModFiles::Course& level : mod.levels) {
        if (rules && !add(level)) return error = "a file can't be written", false;
      }
    }

    struct Job {
      std::string archive, name, written;
      Part from;
      std::map<u32, Mark> marks;
      bool done = false;
      Part made = {};
      std::vector<std::string> notes = {};
    };
    std::vector<Job> jobs;
    for (const auto& [texture, pngs] : pictures) {
      if (Stopped()) return error = "it was called off", false;
      const auto& [archive, name] = texture;
      const auto none = [&] { result.notes.push_back(std::format("{}{}{}: the game has no such texture file", archive, archive.empty() ? "" : "/", name)); };
      Part from;
      std::string written = name;
      if (const std::string stream = Streamed(archive, name); !stream.empty()) {
        for (const auto& [number, png] : pngs) {
          if (png.path.empty()) {  // the port marks these as they arrive, and would spoil the game's own
            result.notes.push_back(png.shown + ": on this game's courses a map needs its picture beside it");
            continue;
          }
          if (const u32 id = AddPicture(png); id != 0) numbered.push_back({number, id, stream});
        }
        continue;
      }
      if (archive.empty()) {
        const Part* const whole = Whole(name);
        if (!whole) {
          none();
          continue;
        }
        from = *whole;
      } else if (const auto it = members[archive].find(name); it != members[archive].end()) {
        from = it->second.first, written = it->second.second;
      } else {
        const Part whole = *Whole(archive);
        const Table& t = TableOf(archive);
        const auto had = std::find_if(t.entries.begin(), t.entries.end(), [&](const Table::Entry& e) { return e.name == name; });
        if (had == t.entries.end() || had->offset + had->size > whole.size) {
          none();
          continue;
        }
        from = {whole.path, whole.offset + had->offset, had->size};
      }
      jobs.push_back({archive, name, written, from, Marks(pngs)});
    }
    // Packing them again takes most of the time, and a texture pack has hundreds: on several threads.
    std::atomic<size_t> next{0};
    std::atomic<bool> unwritten{false};
    std::mutex writing;
    const auto work = [&] {
      for (size_t i; !Stopped() && !unwritten && (i = next++) < jobs.size();) {
        Job& job = jobs[i];
        bool packed = false;
        std::optional<Bytes> bytes = Marked(job.from, job.marks, packed, job.notes);
        if (!bytes) {
          job.notes.push_back(job.name + ": it isn't a texture file that can be changed");
          continue;
        }
        if (packed) bytes = RefPackCompress(*bytes, kTries);
        const std::lock_guard lock(writing);
        const std::optional<Part> part = Make(*bytes);
        if (part) job.made = *part, job.done = true;
        else unwritten = true;
      }
    };
    std::vector<std::future<void>> threads;
    for (size_t i = 1; i < std::min<size_t>(jobs.size(), std::clamp(std::thread::hardware_concurrency() / 2, 1u, 8u)); ++i) threads.push_back(std::async(std::launch::async, work));
    work();
    for (std::future<void>& t : threads) t.wait();
    if (Stopped()) return error = "it was called off", false;
    if (unwritten) return error = "a file can't be written", false;
    for (Job& job : jobs) {
      result.notes.insert(result.notes.end(), job.notes.begin(), job.notes.end());
      if (!job.done) continue;
      for (const auto& [index, mark] : job.marks) marked[mark.id - 1].own = mark.own;
      if (job.archive.empty()) files[job.name] = job.made;
      else members[job.archive][job.name] = {job.made, job.written};
    }

    std::string worn;
    for (const ModOutfits::Folder& folder : outfits ? outfits->folders : std::vector<ModOutfits::Folder>{}) {
      if (Stopped()) return error = "it was called off", false;
      if (!AddOutfits(*outfits, folder, worn)) return error = "a file can't be written", false;
    }
    for (const ModOutfits::Folder& folder : outfits && (outfits->rules.pieces || !outfits->rules.board.empty()) ? outfits->boards : std::vector<ModOutfits::Folder>{}) {
      if (Stopped()) return error = "it was called off", false;
      if (!AddBoards(outfits->rules, folder, worn)) return error = "a file can't be written", false;
    }

    for (const auto& [key, wanted] : changes) {
      Bytes bytes, original;
      const Part* const whole = Whole(key);
      if (!whole || whole->size > kMostMade || !ReadPart(*whole, bytes)) continue;
      LocFile game;  // as the disc has it: what says the same changes nothing
      if (const auto it = installed.find(key); key.ends_with(".loc") && it != installed.end() && ReadPart(it->second, original)) ReadLoc(original, game);
      for (const Change& change : wanted) {
        Bytes own;
        if (change.part.size > kMostMade || !ReadPart(change.part, own)) continue;
        const std::string_view text(reinterpret_cast<const char*>(own.data()), own.size());
        if (key.ends_with(".loc")) {
          const int useless = ApplyLocCsv(bytes, game, text);
          if (useless < 0) result.notes.push_back(change.shown + ": it isn't a table of texts (index,hash,text)");
          else if (useless > 0) result.notes.push_back(std::format("{}: {} of its lines have no text of the game's to change", change.shown, useless));
        } else {
          const std::string_view had(reinterpret_cast<const char*>(bytes.data()), bytes.size());
          const std::string both = key.ends_with("playlist.inf") ? AddToPlaylist(had, text) : AddSongs(had, text);
          bytes.assign(both.begin(), both.end());
        }
      }
      const std::optional<Part> part = Make(bytes);
      if (!part) return error = "a file can't be written", false;
      files[key] = *part;
    }

    std::string added;
    for (const auto& [course, copy, swaps] : courses) {
      const auto own = members.find(copy);
      const bool changed = files.contains(copy) || (own != members.end() && !own->second.empty());
      const auto picture = [&](const std::string& png) { return png.empty() ? 0u : AddPicture({png, platform::FileName(png)}); };
      const u32 screen = picture(course->screen), banner = picture(course->banner);
      added += std::format("course {}\t{}\t{}\t{}\t{}\t{}\t{}\n", course->archive, changed ? copy : course->archive, screen, banner, course->id, GameText(course->name, kLongestCourse), GameText(course->about, kLongestAbout));
      added += swaps;
      for (const auto& [key, value] : course->details) added += std::format("detail {}\t{}\n", key, value);
      ++result.courses;
    }

    std::string list = "ssxmods 1\n";
    const auto put = [&](const std::string& key, const std::vector<Piece>& pieces) {
      list += std::format("file {} {}\n", pieces.back().at + pieces.back().part.size, key);
      for (const Piece& p : pieces) list += std::format("piece {} {} {} {}\n", p.at, p.part.size, p.part.offset, p.part.path);
    };
    for (const auto& [archive, own] : members) {
      if (own.empty()) continue;  // looked up only
      std::vector<Piece> pieces;
      if (!BuildArchive(archive, own, pieces)) continue;
      result.files += static_cast<int>(own.size());
      files.erase(archive);
      put(archive, pieces);
    }
    for (const auto& [key, part] : files) {
      ++result.files;
      put(key, {{0, part}});
    }
    for (size_t i = 0; i < marked.size(); ++i) {
      const Picture& p = marked[i];
      list += std::format("picture {} {} {} {}\n", i + 1, p.width, p.height, p.path);
      if (!p.bump.path.empty()) list += std::format("bump {} {} {} {}\n", i + 1, p.bump.width, p.bump.height, p.bump.path);
      if (!p.gloss.path.empty()) list += std::format("gloss {} {} {} {}\n", i + 1, p.gloss.width, p.gloss.height, p.gloss.path);
      if (p.white != 255) list += std::format("dim {} {} 255 -\n", i + 1, p.white);
      if (p.path.empty()) list += std::format("own {} {} {} -\n", i + 1, Be64(p.own.data()), Be64(p.own.data() + 8));
    }
    for (const Numbered& n : numbered) list += std::format("numbered {} {} 0 {}\n", n.number, n.id, n.archive);
    list += worn + added;
    result.pictures = static_cast<int>(marked.size());
    if (Stopped()) return error = "it was called off", false;
    if (!madePath.empty() && !made.Close()) return error = "a file can't be written", false;
    if (!platform::WriteFile(platform::JoinPath(out, "files.txt"), list)) return error = "the list can't be written", false;
    return true;
  }
};

// One of the folders in a mod's outfits or boards, with what its JSON file says of it.
struct Described {
  std::string dir, folder;
  std::map<std::string, std::string> have;  // its files, by name in lower case
  JsonValue json;
  std::string id, name;  // "<mod>/<folder>"; what to list it as
};

std::vector<Described> FindDescribed(const ModOutfits::Folder& from, const char* kind, const std::string& details, std::vector<std::string>& notes) {
  std::vector<Described> found;
  std::vector<platform::DirectoryEntry> all = platform::ListDirectory(from.path);
  std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return Lower(a.name) < Lower(b.name); });
  for (const platform::DirectoryEntry& dir : all) {
    if (!dir.isDirectory) continue;
    Described d{.dir = dir.name, .folder = platform::JoinPath(from.path, dir.name), .have = {}, .json = {}, .id = from.mod + "/" + Lower(dir.name), .name = {}};
    for (const platform::DirectoryEntry& e : platform::ListDirectory(d.folder)) {
      if (!e.isDirectory) d.have.emplace(Lower(e.name), e.name);
    }
    const auto file = d.have.find(details);
    if (file == d.have.end()) {
      notes.push_back(std::format("{}/{}: there is no {} in it", kind, dir.name, details));
      continue;
    }
    Bytes text;
    std::string wrong;
    const std::string path = platform::JoinPath(d.folder, file->second);
    if (const auto stamp = platform::StampOf(path); !stamp || stamp->size > kMostDetails || !platform::ReadFile(path, text) ||
                                                    !ParseJson({reinterpret_cast<const char*>(text.data()), text.size()}, d.json, wrong)) {
      notes.push_back(std::format("{}/{}: its {} can't be read{}", kind, dir.name, details, wrong.empty() ? "" : ", " + wrong));
      continue;
    }
    const std::string* const given = d.json.Text("name");
    d.name = GameText(given && !given->empty() ? *given : dir.name, kLongestName);
    std::erase_if(d.id, [](char c) { return static_cast<u8>(c) < 0x20; });
    found.push_back(std::move(d));
  }
  return found;
}

}  // namespace

PictureSize ReadPictureSize(platform::PartReader& reader, const std::string& place) {
  if (!reader.Open(place)) return {};
  Bytes head(static_cast<size_t>(std::min<u64>(reader.Size(), kPackedHeader)));
  if (head.empty() || !reader.ReadAt(0, head.data(), head.size())) return {};
  if (PackedInfo info; ReadPackedInfo(head, reader.Size(), info) && std::max(info.width, info.height) <= kLongestSide) return {info.width, info.height};
  constexpr u8 kStart[] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 13, 'I', 'H', 'D', 'R'};
  if (head.size() < 24 || std::memcmp(head.data(), kStart, sizeof(kStart)) != 0) return {};
  const u32 width = Be(head, 16, 4), height = Be(head, 20, 4);
  if (width == 0 || height == 0 || width > kLongestSide || height > kLongestSide) return {0, 0, true};
  return {width, height, true};
}

std::vector<FoundBoard> FindBoards(const OutfitRules& rules, const ModOutfits::Folder& from, std::vector<std::string>& notes) {
  std::vector<FoundBoard> found;
  for (const Described& d : FindDescribed(from, "boards", "board.json", notes)) {
    const std::string* const type = d.json.Text("type");
    const auto of = std::find_if(rules.boardTypes.begin(), rules.boardTypes.end(), [&](const std::string& t) { return type && Lower(t) == Lower(*type); });
    const auto png = d.have.find("board.png");
    if (of == rules.boardTypes.end()) notes.push_back(std::format("boards/{}: {}", d.dir, type ? "the game has no type of board called " + *type : "its board.json doesn't say which \"type\" it is"));
    else if (png == d.have.end()) notes.push_back(std::format("boards/{}: there is no Board.png in it", d.dir));
    else {
      const auto icon = d.have.find("icon.png");
      found.push_back({static_cast<int>(of - rules.boardTypes.begin()), d.id, d.name, platform::JoinPath(d.folder, png->second), icon != d.have.end() ? platform::JoinPath(d.folder, icon->second) : std::string()});
    }
  }
  return found;
}

std::vector<FoundOutfit> FindOutfits(const OutfitRules& rules, const ModOutfits::Folder& from, std::vector<std::string>& notes) {
  std::vector<FoundOutfit> found;
  for (const Described& d : FindDescribed(from, "outfits", "outfit.json", notes)) {
    const auto note = [&](std::string_view why) { notes.push_back(std::format("outfits/{}: {}", d.dir, why)); };
    const auto& have = d.have;
    const std::string* const character = d.json.Text("character");
    const auto who = std::find_if(rules.characters.begin(), rules.characters.end(), [&](const OutfitRules::Who& w) {
      if (!character) return false;
      const std::string asked = Lower(*character), name = Lower(w.name);
      return asked == w.key || asked == name || asked == name.substr(0, name.find(' '));
    });
    if (who == rules.characters.end()) {
      note(character ? "the game has no character called " + *character : "its outfit.json doesn't say which \"character\" it is for");
      continue;
    }
    FoundOutfit outfit{who->key, d.id, d.name, {}};
    if (rules.pieces) {
      const JsonValue* const piece = d.json.Find("piece");
      if (!piece || piece->type != JsonValue::Type::Number || !(piece->number >= 0 && piece->number <= kMostPiece)) {
        note("its outfit.json doesn't say which \"piece\" it is painted over");
        continue;
      }
      outfit.piece = static_cast<int>(piece->number);
      if (const auto icon = have.find("icon.png"); icon != have.end()) outfit.icon = platform::JoinPath(d.folder, icon->second);
    }
    for (const OutfitRules::Texture& t : rules.textures) {
      auto png = have.find(Lower(t.name) + ".png");
      if (png == have.end()) png = have.find(OutfitFile(who->key, t) + ".png");
      if (png != have.end()) outfit.pictures.emplace_back(&t, platform::JoinPath(d.folder, png->second));
    }
    if (outfit.pictures.empty()) note("there is no picture in it for any texture");
    else found.push_back(std::move(outfit));
  }
  return found;
}

const char* LevelEnding(std::string_view name) {
  constexpr const char* kEndings[] = {"_sky.pbd", "_sky.ssh", "_l.ssh", ".pbd", ".ssh", ".ssf", ".ltg", ".adl", ".aip", ".sop", ".map"};  // the longer ones first
  const std::string low = Lower(std::string(name));
  const auto ending = std::find_if(std::begin(kEndings), std::end(kEndings), [&](const char* e) { return low.ends_with(e); });
  return ending == std::end(kEndings) ? nullptr : *ending;
}

std::vector<ModFiles::Course> FindLevels(const LevelRules& rules, const ModOutfits::Folder& from, std::vector<std::string>& notes) {
  std::vector<ModFiles::Course> found;
  for (const Described& d : FindDescribed(from, "levels", "level.json", notes)) {
    const auto note = [&](std::string_view why) { notes.push_back(std::format("levels/{}: {}", d.dir, why)); };
    const auto game = [&](const std::string* asked) {
      return std::find_if(rules.courses.begin(), rules.courses.end(), [&](const LevelRules::Course& c) { return asked && (Lower(*asked) == Lower(c.name) || Lower(*asked) == c.code); });
    };
    const std::string* const base = d.json.Text("base");
    const auto of = game(base);
    if (of == rules.courses.end()) {
      note(base ? "the game has no course called " + *base : "its level.json doesn't say which of the game's courses is its \"base\"");
      continue;
    }
    ModFiles::Course level{.archive = rules.folder + of->code + ".big", .id = d.id, .name = d.name};
    level.code = of->code, level.cameraOf = of->camera;
    if (const std::string* const about = d.json.Text("about")) level.about = *about;
    // A file that the details name, or the one that is there under the usual name.
    const auto file = [&](const char* key, std::initializer_list<const char*> usual) -> std::string {
      if (const std::string* const name = d.json.Text(key); name && !name->empty()) {
        if (const auto it = d.have.find(Lower(*name)); it != d.have.end()) return platform::JoinPath(d.folder, it->second);
        note(std::format("there is no {} in it, which its level.json asks for", *name));
        return {};
      }
      for (const char* const name : usual) {
        if (const auto it = d.have.find(name); it != d.have.end()) return platform::JoinPath(d.folder, it->second);
      }
      return {};
    };
    level.picture = file("picture", {"course.png", "picture.png"});
    level.loadingIcon = file("loadingIcon", {"loading.png"});
    level.bankList = file("bank", {"bank.inf"});
    level.camera = file("camera", {"camera.cml"});

    std::set<std::string> had;
    for (const auto& [low, name] : d.have) {
      const std::string path = platform::JoinPath(d.folder, name);
      if (low.ends_with(".bnk")) {
        // "BNKl", a version and the number of sounds, then how long its header and its samples are.
        Bytes head(16), bytes;
        const auto stamp = platform::StampOf(path);
        platform::FileReader reader;
        const bool read = stamp && stamp->size >= 0x14 && stamp->size <= kMostBank && reader.Open(path) && reader.ReadAt(0, head.data(), head.size());
        if (!read || std::memcmp(head.data(), "BNKl", 4) != 0 || head[4] != 5 || head[5] != 0 || u64{Le32(head, 8)} + Le32(head, 12) > stamp->size ||
            0x14 + (size_t{head[6]} | size_t{head[7]} << 8) * 4 > stamp->size)
          note(name + " isn't a sound bank of the game's kind");
        else level.banks.emplace_back(name, path);
        continue;
      }
      const char* const ending = LevelEnding(low);
      if (!ending) continue;
      const auto stamp = platform::StampOf(path);
      if (!stamp || stamp->size == 0) note(name + " is empty");
      else if (!had.insert(ending).second) note(std::format("{} is left out: there is another file that ends with {}", name, ending));
      else level.parts.emplace_back(ending, path);
    }

    const auto text = [&](const char* key, const char* as) {
      const JsonValue* const v = d.json.Find(key);
      if (!v) return;
      if (v->type == JsonValue::Type::String) level.details.emplace_back(as, GameText(v->text, kLongestDetail));
      else note(std::format("its \"{}\" has to be a text", key));
    };
    text("location", "location"), text("difficulty", "difficulty"), text("verticalDrop", "drop"), text("length", "length");
    // As many numbers as there are, within what is given.
    const auto numbers = [&](const JsonValue* v, size_t count, double least, double most, const char* key, const char* what) -> std::vector<double> {
      std::vector<double> all;
      for (const JsonValue& item : v->items) {
        if (item.type == JsonValue::Type::Number && item.number >= least && item.number <= most) all.push_back(item.number);
      }
      if (v->type == JsonValue::Type::Array && v->items.size() == count && all.size() == count) return all;
      note(std::format("its \"{}\" has to be {}", key, what));
      return {};
    };
    if (const JsonValue* const marker = d.json.Find("mapMarker")) {
      if (const std::string* const name = d.json.Text("mapMarker")) {
        if (const auto at = game(name); at != rules.courses.end()) level.details.emplace_back("marker_of", rules.folder + at->code + ".big");
        else note("the game has no course called " + *name + " for its \"mapMarker\"");
      } else if (const auto at = numbers(marker, 2, 0, 1, "mapMarker", "two numbers from 0 to 1, or the name of one of the game's courses"); !at.empty()) {
        level.details.emplace_back("marker", std::format("{:.4f} {:.4f}", at[0], at[1]));
      }
    }
    if (const JsonValue* const colour = d.json.Find("voidColour") ? d.json.Find("voidColour") : d.json.Find("voidColor")) {
      const char* const what = "a text such as \"#4080C0\", or three numbers from 0 to 255";
      if (colour->type == JsonValue::Type::String) {
        const std::string& t = colour->text;
        if (t.size() == 7 && t[0] == '#' && t.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos) {
          const unsigned long rgb = std::stoul(t.substr(1), nullptr, 16);
          level.details.emplace_back("void", std::format("{} {} {}", rgb >> 16, (rgb >> 8) & 255, rgb & 255));
        } else {
          note(std::format("its \"voidColour\" has to be {}", what));
        }
      } else if (const auto rgb = numbers(colour, 3, 0, 255, "voidColour", what); !rgb.empty()) {
        level.details.emplace_back("void", std::format("{} {} {}", static_cast<int>(rgb[0]), static_cast<int>(rgb[1]), static_cast<int>(rgb[2])));
      }
    }
    if (const JsonValue* const showoff = d.json.Find("showoff")) {
      if (const JsonValue* const time = showoff->Find("time")) {
        if (time->type == JsonValue::Type::Number && time->number >= 10 && time->number <= 3600) level.details.emplace_back("showoff_time", std::format("{}", std::lround(time->number * 100)));
        else note("its showoff's \"time\" has to be a number of seconds, from 10 to 3600");
      }
      if (const JsonValue* const medals = showoff->Find("medals")) {
        const char* const what = "the points for gold, silver and bronze, each fewer than the one before";
        const auto points = numbers(medals, 3, 1, 99999999, "medals", what);
        if (!points.empty() && (points[0] <= points[1] || points[1] <= points[2])) note(std::format("its \"medals\" has to be {}", what));
        else if (!points.empty()) level.details.emplace_back("showoff_medals", std::format("{} {} {}", static_cast<int>(points[0]), static_cast<int>(points[1]), static_cast<int>(points[2])));
      }
    }
    if (!d.json.Text("name")) level.name = of->name;
    found.push_back(std::move(level));
  }
  if (found.size() == 1) found.front().id = from.mod;  // so that a mod can go over to a folder and its best times stay
  return found;
}

bool BuildModOverlay(const std::string& installFiles, const std::vector<ModFiles>& mods, const std::string& out, ModOverlay& result, std::string& error,
                     const std::atomic<bool>* stop, const ModOutfits* outfits, const LevelRules* levels) {
  result = {};
  Builder builder{installFiles, out, result, {}, {}, {}, {}, {}, {}, {}, {}, 0, {}, stop, {}, {}, levels};
  return builder.Build(mods, outfits, error);
}

}  // namespace ssx::games::common
