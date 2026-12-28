#include "ssx/games/common/song_list.h"

#include <algorithm>
#include <vector>

namespace ssx::games::common {
namespace {

std::string_view Trimmed(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
  return s;
}

std::string Lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  return out;
}

std::vector<std::string_view> Lines(std::string_view s) {
  std::vector<std::string_view> lines;
  while (!s.empty()) {
    const size_t end = std::min(s.find('\n'), s.size());
    std::string_view line = s.substr(0, end);
    if (line.ends_with('\r')) line.remove_suffix(1);
    lines.push_back(line);
    s.remove_prefix(std::min(end + 1, s.size()));
  }
  return lines;
}

struct Song {
  std::string name;  // "[deep]", in small letters; empty for what comes before the first
  std::vector<std::string_view> lines;
};
std::vector<Song> Songs(std::string_view s) {
  std::vector<Song> songs(1);
  for (const std::string_view line : Lines(s)) {
    const std::string_view t = Trimmed(line);
    if (t.starts_with('[') && t.ends_with(']')) songs.push_back({"[" + Lower(Trimmed(t.substr(1, t.size() - 2))) + "]", {}});
    songs.back().lines.push_back(line);
  }
  return songs;
}

std::string Written(const std::vector<std::string_view>& lines) {
  std::string out;
  for (const std::string_view line : lines) out.append(line).append("\r\n");
  return out;
}

}  // namespace

std::string AddSongs(std::string_view songs, std::string_view more) {
  std::vector<Song> all = Songs(songs);
  for (Song& song : Songs(more)) {
    if (song.name.empty()) continue;
    // The comment above the next song isn't part of this one.
    while (!song.lines.empty() && (Trimmed(song.lines.back()).empty() || Trimmed(song.lines.back()).starts_with('#'))) song.lines.pop_back();
    song.lines.push_back("");
    const auto named = [&](const std::string& name) { return std::find_if(all.begin(), all.end(), [&](const Song& s) { return s.name == name; }); };
    if (const auto had = named(song.name); had != all.end()) *had = std::move(song);
    else all.insert(named("[charsel]"), std::move(song));
  }
  std::string out;
  for (const Song& s : all) out += Written(s.lines);
  return out;
}

std::string AddToPlaylist(std::string_view list, std::string_view more) {
  std::vector<std::string_view> all;
  const auto same = [](std::string_view a, std::string_view b) {
    const auto bare = [](std::string_view s) {
      std::string t = Lower(s);
      std::erase_if(t, [](char c) { return c == ' ' || c == '\t'; });
      return t;
    };
    return bare(a) == bare(b);
  };
  for (const std::string_view line : Lines(list)) {
    if (!Trimmed(line).empty()) all.push_back(line);
  }
  for (const std::string_view line : Lines(more)) {
    const std::string_view t = Trimmed(line);
    if (t.empty() || t.starts_with('#') || t.starts_with('[')) continue;
    if (std::none_of(all.begin(), all.end(), [&](std::string_view had) { return same(had, t); })) all.push_back(t);
  }
  return Written(all);
}

}  // namespace ssx::games::common
