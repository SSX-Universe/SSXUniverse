#include "ssx/games/common/ps2_save.h"

#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace ssx::games::common {
namespace {

u16 U16(const std::vector<u8>& b, size_t at) { return static_cast<u16>(b[at] | (b[at + 1] << 8)); }
u32 U32(const std::vector<u8>& b, size_t at) {
  return static_cast<u32>(b[at]) | (static_cast<u32>(b[at + 1]) << 8) | (static_cast<u32>(b[at + 2]) << 16) |
         (static_cast<u32>(b[at + 3]) << 24);
}
float F32(const std::vector<u8>& b, size_t at) { return std::bit_cast<float>(U32(b, at)); }
i16 I16(const std::vector<u8>& b, size_t at) { return static_cast<i16>(U16(b, at)); }

// Full-width signs (Shift-JIS 0x81xx) that have an ASCII look-alike.
char FullWidthSign(u8 lo) {
  switch (lo) {
    case 0x40: return ' ';
    case 0x43: return ',';
    case 0x44: return '.';
    case 0x46: return ':';
    case 0x47: return ';';
    case 0x48: return '?';
    case 0x49: return '!';
    case 0x5B: return '-';
    case 0x5E: return '/';
    case 0x5F: return '\\';
    case 0x60: return '~';
    case 0x62: return '|';
    case 0x65: case 0x66: return '\'';
    case 0x67: case 0x68: return '"';
    case 0x69: return '(';
    case 0x6A: return ')';
    case 0x6D: return '[';
    case 0x6E: return ']';
    case 0x6F: return '{';
    case 0x70: return '}';
    case 0x7B: return '+';
    case 0x7C: return '-';
    case 0x81: return '=';
    case 0x83: return '<';
    case 0x84: return '>';
    case 0x90: return '$';
    case 0x93: return '%';
    case 0x94: return '#';
    case 0x95: return '&';
    case 0x96: return '*';
    case 0x97: return '@';
    default: return 0;
  }
}

}  // namespace

std::string Ps2TitleToUtf8(const u8* text, size_t size, size_t lineBreak) {
  std::string out;
  for (size_t i = 0; i < size && text[i] != 0;) {
    if (lineBreak > 0 && i == lineBreak && !out.empty()) out += '\n';
    const u8 c = text[i];
    if (c < 0x80) {
      out += static_cast<char>(c);
      ++i;
      continue;
    }
    if (i + 1 >= size) break;
    const u8 lo = text[i + 1];
    char ch = '?';
    if (c == 0x81) {
      if (const char sign = FullWidthSign(lo)) ch = sign;
    } else if (c == 0x82) {
      if (lo >= 0x4F && lo <= 0x58) ch = static_cast<char>('0' + (lo - 0x4F));
      else if (lo >= 0x60 && lo <= 0x79) ch = static_cast<char>('A' + (lo - 0x60));
      else if (lo >= 0x81 && lo <= 0x9A) ch = static_cast<char>('a' + (lo - 0x81));
    }
    out += ch;
    i += 2;
  }
  // The line break may fall on trailing spaces; neither line keeps them.
  while (!out.empty() && (out.back() == ' ' || out.back() == '\n')) out.pop_back();
  if (const size_t nl = out.find('\n'); nl != std::string::npos) {
    size_t a = nl;
    while (a > 0 && out[a - 1] == ' ') --a;
    size_t b = nl + 1;
    while (b < out.size() && out[b] == ' ') ++b;
    out = out.substr(0, a) + "\n" + out.substr(b);
  }
  return out;
}

bool ParsePs2IconSys(const std::vector<u8>& file, Ps2Save& save, std::string& iconFile) {
  if (file.size() < 964 || std::memcmp(file.data(), "PS2D", 4) != 0) return false;
  const size_t lineBreak = U16(file, 6);
  save.title = Ps2TitleToUtf8(file.data() + 0xC0, 68, lineBreak);
  // How strongly the browser laid them over its own picture, 0 to 128.
  const u32 alpha = std::min<u32>(U32(file, 0x0C) * 2, 255u);
  for (int k = 0; k < 4; ++k) {
    // Background colours are 0 to 128 a channel (128 = full), as words.
    const auto channel = [&](int c) { return std::min<u32>(U32(file, 0x10 + k * 16 + c * 4) * 2, 255u); };
    save.background[static_cast<size_t>(k)] = channel(0) | (channel(1) << 8) | (channel(2) << 16) | (alpha << 24);
  }
  const char* name = reinterpret_cast<const char*>(file.data() + 0x104);
  iconFile.assign(name, strnlen(name, 64));
  return true;
}

std::optional<Ps2Icon> ParsePs2Icon(const std::vector<u8>& file) {
  if (file.size() < 20 || U32(file, 0) != 0x10000u) return std::nullopt;
  const u32 shapes = U32(file, 4), texType = U32(file, 8), count = U32(file, 16);
  if (shapes == 0 || shapes > 16 || count == 0 || count % 3 != 0 || count > 30000) return std::nullopt;
  const size_t stride = static_cast<size_t>(shapes) * 8 + 8 + 4 + 4;
  size_t at = 20;
  if (file.size() < at + stride * count) return std::nullopt;
  Ps2Icon icon;
  icon.triangles.reserve(count);
  if (shapes > 1) icon.shapes.resize(shapes);
  for (u32 i = 0; i < count; ++i, at += stride) {
    Ps2IconVertex v;
    for (u32 k = 0; shapes > 1 && k < shapes; ++k) {
      const size_t from = at + static_cast<size_t>(k) * 8;
      icon.shapes[k].push_back({I16(file, from) / 4096.0f, I16(file, from + 2) / 4096.0f, I16(file, from + 4) / 4096.0f});
    }
    v.x = I16(file, at) / 4096.0f;
    v.y = I16(file, at + 2) / 4096.0f;
    v.z = I16(file, at + 4) / 4096.0f;
    const size_t uv = at + static_cast<size_t>(shapes) * 8 + 8;
    v.u = I16(file, uv) / 4096.0f;
    v.v = I16(file, uv + 2) / 4096.0f;
    const u32 rgba = U32(file, uv + 4);
    // Colours are 0 to 128 a channel as well.
    const auto ch = [&](int s) { return std::min<u32>(((rgba >> s) & 0xFFu) * 2, 255u) << s; };
    v.rgba = ch(0) | ch(8) | ch(16) | 0xFF000000u;
    icon.triangles.push_back(v);
  }
  // The animation: a header (its length in frames of the browser, 60 a second, and its speed), then for each shape
  // the keys that say how much of it there is. A damaged one leaves the icon still.
  if (file.size() < at + 20 || U32(file, at) != 1u) return std::nullopt;
  const u32 frames = U32(file, at + 16);
  const u32 length = U32(file, at + 4);
  float speed = F32(file, at + 8);
  if (!std::isfinite(speed) || speed < 0.01f || speed > 100.0f) speed = 1.0f;
  const float frame = 1.0f / (60.0f * speed);
  bool moves = shapes > 1 && length > 1 && length < 100000;
  at += 20;
  for (u32 f = 0; f < frames; ++f) {
    if (frames > 64 || file.size() < at + 16) return std::nullopt;
    const u32 keys = U32(file, at + 4);
    if (keys > 4096) return std::nullopt;
    // The count includes the key held in the frame's own header (its last two words).
    const size_t next = at + 16 + static_cast<size_t>(keys > 0 ? keys - 1 : 0) * 8;
    if (file.size() < next) return std::nullopt;
    Ps2IconMove move{U32(file, at), {}};
    if (move.shape >= shapes) moves = false;
    for (u32 k = 0; moves && k < keys; ++k) {
      const float time = F32(file, at + 8 + static_cast<size_t>(k) * 8), weight = F32(file, at + 12 + static_cast<size_t>(k) * 8);
      if (!std::isfinite(time) || !(std::abs(weight) <= 16.0f) || (k > 0 && time * frame < move.keys.back()[0])) moves = false;
      else move.keys.push_back({time * frame, weight});
    }
    if (!move.keys.empty()) icon.moves.push_back(std::move(move));
    at = next;
  }
  if (!moves || icon.moves.empty()) icon.shapes.clear(), icon.moves.clear();
  else icon.seconds = static_cast<float>(length) * frame;
  // The texture: 128 x 128 of 16 bits (5 bits a colour, red lowest), plain or run-length packed.
  constexpr u32 kSide = 128;
  std::vector<u16> pixels;
  pixels.reserve(kSide * kSide);
  if ((texType & 0x8u) == 0) {
    if (file.size() < at + kSide * kSide * 2) return std::nullopt;
    for (u32 i = 0; i < kSide * kSide; ++i) pixels.push_back(U16(file, at + i * 2));
  } else {
    if (file.size() < at + 4) return std::nullopt;
    const size_t end = std::min(file.size(), at + 4 + U32(file, at));
    at += 4;
    while (at + 2 <= end && pixels.size() < kSide * kSide) {
      const u16 code = U16(file, at);
      at += 2;
      if (code & 0x8000u) {  // that many words as they are
        for (u32 n = 0x10000u - code; n > 0 && at + 2 <= end && pixels.size() < kSide * kSide; --n, at += 2)
          pixels.push_back(U16(file, at));
      } else {  // one word, that many times
        if (at + 2 > end) break;
        const u16 word = U16(file, at);
        at += 2;
        for (u32 n = code; n > 0 && pixels.size() < kSide * kSide; --n) pixels.push_back(word);
      }
    }
    if (pixels.size() < kSide * kSide) return std::nullopt;
  }
  icon.texture.width = icon.texture.height = kSide;
  icon.texture.rgba.resize(kSide * kSide * 4);
  for (u32 i = 0; i < kSide * kSide; ++i) {
    const u16 p = pixels[i];
    const auto five = [](u32 c) { return static_cast<u8>((c << 3) | (c >> 2)); };
    icon.texture.rgba[i * 4 + 0] = five(p & 31u);
    icon.texture.rgba[i * 4 + 1] = five((p >> 5) & 31u);
    icon.texture.rgba[i * 4 + 2] = five((p >> 10) & 31u);
    icon.texture.rgba[i * 4 + 3] = 255;
  }
  return icon;
}

std::optional<Ps2Save> ReadPs2Save(const std::string& folderPath) {
  std::vector<u8> sys;
  if (!platform::ReadFile(platform::JoinPath(folderPath, "icon.sys"), sys)) return std::nullopt;
  Ps2Save save;
  std::string iconFile;
  if (!ParsePs2IconSys(sys, save, iconFile)) return std::nullopt;
  save.folder = platform::FileName(folderPath);
  for (const platform::DirectoryEntry& e : platform::ListDirectory(folderPath)) {
    if (e.isDirectory) continue;
    save.bytes += e.size;
    save.modifiedUnix = std::max(save.modifiedUnix, e.modifiedUnix);
  }
  // Only a plain name in the same folder.
  const auto read = [&](const std::string& name) -> std::optional<Ps2Icon> {
    std::vector<u8> ico;
    if (name.empty() || name.find_first_of("/\\:") != std::string::npos || name == "." || name == "..") return std::nullopt;
    if (!platform::ReadFile(platform::JoinPath(folderPath, name), ico)) return std::nullopt;
    return ParsePs2Icon(ico);
  };
  // After the usual icon's name come those of the icons for copying and for deleting; most games name the same one.
  const auto named = [&](size_t at) {
    const char* name = reinterpret_cast<const char*>(sys.data() + at);
    return std::string(name, strnlen(name, 64));
  };
  save.icon = read(iconFile);
  if (const std::string name = named(0x144); name != iconFile) save.copyIcon = read(name);
  if (const std::string name = named(0x184); name != iconFile) save.deleteIcon = read(name);
  return save;
}

}  // namespace ssx::games::common
