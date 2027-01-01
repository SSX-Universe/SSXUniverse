#include "ssx/install/console_disc.h"

#include "ssx/platform/file.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <span>
#include <vector>

namespace ssx::install {
namespace {

constexpr u64 kSector = 2048;

u32 Little(std::span<const u8> b, size_t at) { return b[at] | b[at + 1] << 8 | b[at + 2] << 16 | static_cast<u32>(b[at + 3]) << 24; }
u32 Big(std::span<const u8> b, size_t at) { return static_cast<u32>(b[at]) << 24 | b[at + 1] << 16 | b[at + 2] << 8 | b[at + 3]; }

// A name of letters `step` bytes wide, up to the first zero.
std::string Name(std::span<const u8> b, size_t step) {
  std::string out;
  for (size_t at = 0; at + step <= b.size(); at += step) {
    const u32 c = step == 2 ? b[at] | b[at + 1] << 8 : b[at];
    if (c == 0) break;
    out += c >= 0x20 && c < 0x7F ? static_cast<char>(c) : '?';
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

// The disc's header: the codes, the number of the disc and its version, a fixed word at 0x1C, and the name from 0x20 on.
std::optional<ConsoleDisc> ReadGameCube(platform::FileReader& image) {
  std::array<u8, 0x60> head;
  if (!image.ReadAt(0, head.data(), head.size()) || Big(head, 0x1C) != 0xC2339F3Du) return std::nullopt;
  return ConsoleDisc{Console::GameCube, std::format("{} v{}", Name(std::span(head).first(6), 1), head[7]), Name(std::span(head).subspan(0x20), 1)};
}

// The sector and size of default.xbe, by the folder at the top: a tree of entries, each with where the ones before and after it are.
std::optional<std::pair<u32, u32>> FindProgram(const std::vector<u8>& folder) {
  constexpr std::string_view kProgram = "default.xbe";
  constexpr size_t kHead = 14, kMost = 4096;
  std::vector<size_t> next{0};
  for (size_t seen = 0; !next.empty() && seen < kMost; ++seen) {
    const size_t at = next.back();
    next.pop_back();
    if (at + kHead > folder.size()) continue;
    const size_t length = folder[at + 13];
    if (at + kHead + length > folder.size()) continue;
    const auto same = [](u8 a, char b) { return std::tolower(a) == b; };
    if (length == kProgram.size() && std::equal(kProgram.begin(), kProgram.end(), folder.begin() + static_cast<std::ptrdiff_t>(at + kHead), [&](char b, u8 a) { return same(a, b); })) {
      return std::pair(Little(folder, at + 4), Little(folder, at + 8));
    }
    for (const size_t side : {at, at + 2}) {
      const size_t words = folder[side] | folder[side + 1] << 8;
      if (words != 0 && words != 0xFFFF) next.push_back(words * 4);
    }
  }
  return std::nullopt;
}

// The game's part of the disc starts at its beginning in an image of that alone, else after the part that a DVD player shows.
std::optional<ConsoleDisc> ReadXbox(platform::FileReader& image) {
  constexpr std::string_view kMagic = "MICROSOFT*XBOX*MEDIA";
  constexpr u32 kLargestFolder = 1u << 20;
  for (const u64 start : {u64{0}, u64{0x18300000}}) {
    std::array<u8, 0x1C> head;
    if (!image.ReadAt(start + 32 * kSector, head.data(), head.size()) || !std::equal(kMagic.begin(), kMagic.end(), head.begin())) continue;
    ConsoleDisc disc{Console::Xbox, {}, {}};
    // What it is called is in its program's certificate. Without that it is an Xbox disc all the same.
    const u32 size = Little(head, 0x18);
    if (size == 0 || size > kLargestFolder) return disc;
    std::vector<u8> folder(size);
    if (!image.ReadAt(start + Little(head, 0x14) * kSector, folder.data(), folder.size())) return disc;
    const auto program = FindProgram(folder);
    std::array<u8, 0x180> xbe;
    std::array<u8, 0x5C> certificate;
    if (!program || program->second < xbe.size()) return disc;
    const u64 at = start + program->first * kSector;
    if (!image.ReadAt(at, xbe.data(), xbe.size()) || Name(std::span(xbe).first(4), 1) != "XBEH") return disc;
    const u32 base = Little(xbe, 0x104), where = Little(xbe, 0x118);
    if (where < base || where - base > program->second || program->second - (where - base) < certificate.size() || !image.ReadAt(at + (where - base), certificate.data(), certificate.size())) return disc;
    disc.id = std::format("{}-{:03}", Name(std::array{certificate[11], certificate[10]}, 1), certificate[8] | certificate[9] << 8);
    disc.title = Name(std::span(certificate).subspan(0x0C), 2);
    return disc;
  }
  return std::nullopt;
}

}  // namespace

const char* ConsoleName(Console console) { return console == Console::Xbox ? "Xbox" : "GameCube"; }

std::optional<ConsoleDisc> ReadConsoleDisc(platform::FileReader& image) {
  if (auto disc = ReadGameCube(image)) return disc;
  return ReadXbox(image);
}

std::optional<ConsoleDisc> ReadConsoleDisc(const std::string& path) {
  platform::FileReader image;
  return image.Open(path) ? ReadConsoleDisc(image) : std::nullopt;
}

}  // namespace ssx::install
