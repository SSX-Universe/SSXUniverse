#include "ssx/install/console_disc.h"

#include "ssx/install/xbox_image.h"
#include "ssx/platform/file.h"

#include <array>
#include <format>
#include <span>

namespace ssx::install {
namespace {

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

// What an Xbox disc is called is in its program's certificate. Without that it is an Xbox disc all the same.
std::optional<ConsoleDisc> ReadXbox(platform::FileReader& image) {
  XboxImage files;
  if (!files.Open(image)) return std::nullopt;
  ConsoleDisc disc{Console::Xbox, {}, {}};
  const XboxImage::File* const program = files.Find("default.xbe");
  std::array<u8, 0x180> xbe;
  std::array<u8, 0x5C> certificate;
  if (!program || program->size < xbe.size() || !image.ReadAt(program->offset, xbe.data(), xbe.size()) || Name(std::span(xbe).first(4), 1) != "XBEH") return disc;
  const u32 base = Little(xbe, 0x104), where = Little(xbe, 0x118);
  if (where < base || where - base > program->size || program->size - (where - base) < certificate.size() || !image.ReadAt(program->offset + (where - base), certificate.data(), certificate.size())) return disc;
  disc.id = std::format("{}-{:03}", Name(std::array{certificate[11], certificate[10]}, 1), certificate[8] | certificate[9] << 8);
  disc.title = Name(std::span(certificate).subspan(0x0C), 2);
  return disc;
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
