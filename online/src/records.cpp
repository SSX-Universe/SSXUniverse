#include "ssx/online/records.h"

#include "ssx/online/content.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>

namespace ssx::online {
namespace {

constexpr size_t kLongestId = 200;
constexpr double kLongestTime = 24.0 * 60.0 * 60.0;

// "<course> <event> <character> <milliseconds> <points> <game> <when> <riding> <course's riding>", the last two not in older
// files, nor the two before in still older ones
std::vector<std::string_view> Words(std::string_view line) {
  std::vector<std::string_view> words;
  while (!line.empty()) {
    const size_t start = line.find_first_not_of(" \t\r");
    if (start == std::string_view::npos) break;
    line.remove_prefix(start);
    const size_t end = std::min(line.find_first_of(" \t\r"), line.size());
    words.push_back(line.substr(0, end));
    line.remove_prefix(end);
  }
  return words;
}

template <class T>
bool Number(std::string_view text, T& out) {
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
  return error == std::errc{} && end == text.data() + text.size();
}

// An event as the file has it.
std::string EventWord(EventKind kind, bool mirrored) {
  std::string word = std::string(mirrored ? "Mirror" : "") + EventKindName(kind);
  std::erase(word, ' ');
  return word;
}

bool ValidId(std::string_view id) {
  return !id.empty() && id.size() <= kLongestId && std::none_of(id.begin(), id.end(), [](char c) { return static_cast<unsigned char>(c) <= ' '; });
}

}  // namespace

std::string GhostFileName(const BestRun& run) {
  const auto plain = [](std::string_view id) {  // the file of records may have been written by hand
    std::string s(id.substr(0, 60));
    for (char& c : s) {
      if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9')) c = '-';
    }
    return s;
  };
  return std::format("{}_{}_{}_{}_{}.ghost", plain(run.courseId), EventWord(run.kind, run.mirrored), plain(run.gameId), run.when, std::lround(run.time * 1000.0));
}

bool Records::Better(const BestRun& a, const BestRun& b) {
  if (a.kind == EventKind::Slopestyle) return a.points != b.points ? a.points > b.points : a.time < b.time;
  return a.time < b.time;
}

bool Records::Load(const std::string& path) {
  path_ = path;
  runs_.clear();
  std::vector<u8> bytes;
  if (!platform::ReadFile(path, bytes)) return false;
  Read({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
  return true;
}

bool Records::Save() const {
  if (path_.empty()) return false;
  const size_t slash = path_.find_last_of("/\\");
  if (slash != std::string::npos) platform::CreateDirectories(path_.substr(0, slash));
  return platform::WriteFile(path_, Write());
}

void Records::Read(std::string_view text) {
  while (!text.empty()) {
    const size_t end = std::min(text.find('\n'), text.size());
    const std::string_view line = text.substr(0, end);
    text.remove_prefix(std::min(end + 1, text.size()));
    const std::vector<std::string_view> w = Words(line);
    if ((w.size() != 5 && w.size() != 7 && w.size() != 9) || w[0].starts_with('#')) continue;
    BestRun run{std::string(w[0]), std::string(w[2])};
    u32 ms = 0;
    bool known = false;
    for (const EventKind kind : {EventKind::Race, EventKind::Slopestyle, EventKind::TimeChallenge}) {
      for (const bool mirrored : {false, true}) {
        if (w[1] == EventWord(kind, mirrored)) run.kind = kind, run.mirrored = mirrored, known = true;
      }
    }
    if (!known) continue;
    if (!ValidId(run.courseId) || !ValidId(run.characterId) || !Number(w[3], ms) || !Number(w[4], run.points)) continue;
    run.time = ms / 1000.0;
    if (w.size() >= 7) {
      run.gameId = w[5];
      if (!ValidId(run.gameId) || !Number(w[6], run.when)) continue;
      if (w.size() == 9 && (!Number(w[7], run.riding.game) || !Number(w[8], run.riding.course))) continue;
    } else {
      const std::string_view course = ContentGame(run.courseId);
      run.gameId = course == ContentGame(run.characterId) || before_.empty() ? std::string(course) : before_;
    }
    if (run.time <= 0.0 || run.time > kLongestTime) continue;
    Add(run);
  }
}

std::string Records::Write() const {
  std::string out = "# SSX Online: your best runs. <course> <event> <character> <milliseconds> <points> <game> <when> <riding> <course's riding>\n";
  for (const BestRun& r : runs_) {
    out += std::format("{} {} {} {} {} {} {} {} {}\n", r.courseId, EventWord(r.kind, r.mirrored), r.characterId, static_cast<u32>(std::lround(r.time * 1000.0)), r.points, r.gameId, r.when, r.riding.game, r.riding.course);
  }
  return out;
}

std::optional<size_t> Records::Add(const BestRun& run) {
  if (!ValidId(run.courseId) || !ValidId(run.characterId) || !ValidId(run.gameId) || !(run.time > 0.0 && run.time <= kLongestTime) || !KeepsRuns(run.kind)) return std::nullopt;
  const auto same = [&](const BestRun& r) { return r.courseId == run.courseId && r.kind == run.kind && r.mirrored == run.mirrored && r.gameId == run.gameId; };
  size_t place = 0, count = 0;
  for (const BestRun& r : runs_) {
    if (!same(r)) continue;
    ++count;
    if (!Better(run, r)) ++place;
  }
  if (place >= kKept) return std::nullopt;
  // In with those of its board, in order, so that all of it reads best first.
  const auto beside = [&](const BestRun& r) { return r.courseId == run.courseId && BoardOf(r.kind) == BoardOf(run.kind) && r.mirrored == run.mirrored && r.gameId == run.gameId; };
  auto at = std::find_if(runs_.begin(), runs_.end(), [&](const BestRun& r) { return beside(r) && Better(run, r); });
  if (at == runs_.end()) {
    const auto last = std::find_if(runs_.rbegin(), runs_.rend(), beside);
    at = last == runs_.rend() ? runs_.end() : last.base();
  }
  runs_.insert(at, run);
  ++changes_;
  if (count + 1 > kKept) {
    const auto last = std::find_if(runs_.rbegin(), runs_.rend(), same);
    runs_.erase(std::next(last).base());
  }
  return static_cast<size_t>(std::count_if(runs_.begin(), runs_.end(), [&](const BestRun& r) { return beside(r) && !Better(run, r); })) - 1;  // the run itself aside
}

bool Records::Remove(std::string_view ghostName) {
  const auto at = std::find_if(runs_.begin(), runs_.end(), [&](const BestRun& r) { return GhostFileName(r) == ghostName; });
  if (at == runs_.end()) return false;
  runs_.erase(at);
  ++changes_;
  return true;
}

std::vector<BestRun> Records::Best(std::string_view courseId, EventKind kind, std::string_view gameId, bool mirrored) const {
  std::vector<BestRun> best;
  for (const BestRun& r : runs_) {
    if (r.courseId == courseId && BoardOf(r.kind) == BoardOf(kind) && r.mirrored == mirrored && r.gameId == gameId) best.push_back(r);
  }
  return best;
}

}  // namespace ssx::online
