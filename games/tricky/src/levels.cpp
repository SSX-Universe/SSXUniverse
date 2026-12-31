#include "ssx/games/tricky/levels.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <map>
#include <set>
#include <utility>

namespace ssx::games::tricky {
namespace {

// The file's layout is that of the decomp's camera/camfile.h, and the records' that of camera.h, camregion.h and camdirector.h.
constexpr size_t kHeader = 32, kRecord = 32, kNode = 0x34, kName = 16;
enum Kind : size_t { kCamera, kAnimation, kDirector, kPath, kRegion, kScene, kKinds };
constexpr size_t kSizes[kKinds] = {0x174, 0, 0x374, 0x134, 0x194, 0x180};  // the least that a record's data has; animations are only in the game's shared files
constexpr int kTargets = 26;  // NUM_CAMERA_TARGETS
constexpr int kMostDeep = 64;

struct CameraFile {
  std::span<const u8> d;
  std::string wrong;
  std::map<std::string, size_t> of[kKinds];  // each record's data, by name
  std::set<size_t> records, nodes;

  bool Fail(std::string why) { return wrong = std::move(why), false; }
  i32 At(size_t at) const {
    i32 v = 0;
    std::memcpy(&v, d.data() + at, sizeof(v));
    return v;
  }
  bool Fits(i32 at, size_t size) const { return at >= 0 && at % 4 == 0 && static_cast<size_t>(at) <= d.size() && size <= d.size() - static_cast<size_t>(at); }
  // A name with its end within `size` letters.
  bool Name(size_t at, size_t size, std::string& out) const {
    const void* const end = std::memchr(d.data() + at, 0, size);
    if (!end) return false;
    out.assign(reinterpret_cast<const char*>(d.data()) + at, static_cast<const char*>(end));
    return true;
  }

  bool Node(i32 at, int deep) {
    std::string name;
    if (!Fits(at, kNode) || deep > kMostDeep || !nodes.insert(static_cast<size_t>(at)).second || !Name(static_cast<size_t>(at) + 0x24, kName, name)) return Fail("its tree of names is damaged");
    const size_t n = static_cast<size_t>(at);
    std::set<i32> seen;
    for (i32 r = At(n + 8); r != -1; r = At(static_cast<size_t>(r) + 4)) {
      if (r < 0 || !records.contains(static_cast<size_t>(r)) || !seen.insert(r).second) return Fail("its tree of names is damaged");
    }
    return (At(n) == -1 || Node(At(n), deep + 1)) && (At(n + 4) == -1 || Node(At(n + 4), deep + 1));
  }

  bool Read() {
    if (d.size() < kHeader) return Fail("it is too short");
    for (size_t kind = 0; kind < kKinds; ++kind) {
      for (i32 at = At(4 + kind * 4); at != -1;) {
        const size_t r = static_cast<size_t>(at);
        std::string name;
        // The game finds the next record from the data, so that has to come right after its record.
        if (!Fits(at, kRecord + kSizes[kind]) || !records.insert(r).second || At(r + 8) != at + static_cast<i32>(kRecord) || !Name(r + 16, kName, name)) return Fail("one of its records is damaged");
        of[kind].emplace(name, r + kRecord);
        at = At(r);
      }
    }
    return At(28) == -1 || Node(At(28), 0);
  }
};

}  // namespace

std::string CheckCameraFile(std::span<const u8> file) {
  CameraFile f{file, {}, {}, {}, {}};
  if (!f.Read()) return f.wrong;
  if (!f.of[kAnimation].empty()) return "it has animations, which a course's has none of";
  // Whom it is about, if it is about anybody: the game's own files leave that unset otherwise.
  const auto target = [&](size_t at) { return f.At(at) >= 0 && f.At(at) < kTargets; };
  const auto stands = [&](size_t at) { return (f.At(at) == 0 && f.At(at + 0xE0) == 0) || target(at + 4); };
  std::string name;
  for (const auto& [own, at] : f.of[kCamera]) {
    if (!stands(at) || (f.At(at + 0x120) != 0 && !target(at + 0x124))) return std::format("the camera {} follows nobody there is", own);
  }
  for (const auto& [own, at] : f.of[kRegion]) {
    if (!stands(at) || !target(at + 0x154)) return std::format("the region {} is for nobody there is", own);
    // The scripts for coming in, for leaving and for being inside, each with where it says whether it has one.
    for (const auto& [script, has] : {std::pair<size_t, size_t>{0x120, 0x15C}, {0x12F, 0x158}, {0x13E, 0x160}}) {
      if (f.At(at + has) != 0 && !f.Name(at + script, 15, name)) return std::format("the region {} is damaged", own);
    }
  }
  for (const auto& [own, at] : f.of[kPath]) {
    const i32 count = f.At(at + 0x12C);
    for (size_t i = 0; i < 20; ++i) {
      if (count < 1 || count > 20 || (i < static_cast<size_t>(count) && !f.Name(at + i * 15, 15, name))) return std::format("the path {} is damaged", own);
    }
  }
  for (const auto& [own, at] : f.of[kScene]) {
    for (size_t i = 0; i < 8; ++i) {
      if (f.At(at + i * 0x30 + 0x10) != 0 && !f.Name(at + i * 0x30, kName, name)) return std::format("the scene {} is damaged", own);
    }
  }
  for (const auto& [own, at] : f.of[kDirector]) {
    const i32 count = f.At(at + 0x370);
    if (count < 0 || count > 20) return std::format("the script {} is damaged", own);
    for (size_t i = 0; i < static_cast<size_t>(count); ++i) {
      const size_t cue = at + i * 0x2C;
      const i32 type = f.At(cue + 0x10);  // tCamCueType: those that go by a name are for a camera, a path, a script or a scene
      const bool named = type <= 4 || type == 0xA || type == 0xB || type == 0xE || type == 0x1C;
      if (named && !f.Name(cue, kName, name)) return std::format("the script {} is damaged", own);
    }
  }
  return {};
}

std::string MergeBankList(std::string_view game, std::string_view own, const std::string& code, std::vector<std::string>& notes) {
  constexpr const char* kOne[] = {"MAIN", "BOARD", "BANK", "CROWD", "AUX", "TRICKY"};
  constexpr size_t kMostSwaps = 200, kLongest = 51;  // MAX_AMBIENCE_BANKS; BANK_NAME_SIZE without the path before it and the end
  const auto upper = [](std::string_view s) {
    std::string out(s);
    for (char& c : out) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c;
    return out;
  };
  const std::string track = upper(code);
  struct Banks {
    std::map<std::string, std::string> one;
    std::vector<std::string> swaps;
  } had, wanted;
  std::string rest;
  // Takes a line into `to`. `strange`: say so if the game has no use for it.
  const auto read = [&](std::string_view line, Banks& to, bool strange) {
    const size_t from = line.find_first_not_of(" \t\r");
    if (from == std::string_view::npos || line[from] == '#' || line[from] == ';' || line[from] == '[') return;
    line.remove_prefix(from);
    const size_t equals = line.find('='), first = line.find('"'), last = first == std::string_view::npos ? first : line.find('"', first + 1);
    std::string key = upper(line.substr(0, std::min(equals, line.size())));
    while (key.ends_with(' ') || key.ends_with('\t')) key.pop_back();
    const std::string value(equals != std::string_view::npos && equals < first && last != std::string_view::npos ? line.substr(first + 1, last - first - 1) : "");
    if (key == "BASEPATH") return;
    const bool known = key == "SWAP" || std::find(std::begin(kOne), std::end(kOne), key) != std::end(kOne);
    if (!known || value.empty() || value.size() > kLongest || std::any_of(value.begin(), value.end(), [](char c) { return static_cast<u8>(c) < 0x20; })) {
      if (strange) notes.push_back(std::format("its list of banks has a line that says nothing to the game: {}", line.substr(0, 60)));
    } else if (key != "SWAP") {
      to.one[key] = value;
    } else if (to.swaps.size() < kMostSwaps) {
      to.swaps.push_back(value);
    } else if (strange) {
      notes.push_back(std::format("its list of banks has more than {} SWAPs: {} is left out", kMostSwaps, value));
    }
  };
  const auto each = [](std::string_view text, auto&& line) {
    for (size_t at = 0; at < text.size();) {
      const size_t end = std::min(text.find('\n', at), text.size());
      line(text.substr(at, end - at));
      at = end + 1;
    }
  };
  bool course = false;
  each(game, [&](std::string_view line) {
    const size_t from = line.find_first_not_of(" \t\r");
    if (from != std::string_view::npos && line[from] == '[') course = upper(line).find(track) != std::string::npos;  // as the game looks for it
    if (course) read(line, had, false);
    else rest += std::string(line) + "\n";
  });
  each(own, [&](std::string_view line) { read(line, wanted, true); });
  rest += "[" + track + "]\r\n";
  for (const char* const key : kOne) {
    const std::map<std::string, std::string>& from = wanted.one.contains(key) ? wanted.one : had.one;
    if (const auto it = from.find(key); it != from.end()) rest += std::format("    {} = \"{}\"\r\n", key, it->second);
  }
  for (const std::string& swap : wanted.swaps.empty() ? had.swaps : wanted.swaps) rest += std::format("    SWAP = \"{}\"\r\n", swap);
  return rest;
}

}  // namespace ssx::games::tricky
