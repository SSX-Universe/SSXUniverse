#include "ssx/games/common/vector_font.h"

#include "ssx/core/log.h"
#include "ssx/games/common/ea_font.h"
#include "ssx/games/common/letter_trace.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <thread>

namespace ssx::games::common {
namespace {

constexpr int kUnits = 64;          // of the font, for one pixel of the sheet
constexpr u32 kLargestLetter = 40;  // pixels; what is larger is a picture

// How much of each pixel is ink, as far as the sheet's 16 steps tell.
struct Ink {
  std::vector<float> least, most;
};

Ink InkOf(const Image& sheet, const EaGlyph& g, bool curved) {
  // SSX 3's fonts are stored with their steps along a screen's curve, which leaves their faintest ones out.
  const auto ink = [&](float level) {
    const float v = std::clamp(level / 15.0f, 0.0f, 1.0f);
    return curved ? std::pow(v, 2.2f) : v;
  };
  Ink out;
  for (u32 y = 0; y < g.h; ++y) {
    for (u32 x = 0; x < g.w; ++x) {
      const int level = sheet.rgba[(static_cast<size_t>(g.y + y) * sheet.width + g.x + x) * 4 + 3] / 17;
      out.least.push_back(level == 0 ? 0.0f : ink(static_cast<float>(level) - 0.5f));
      out.most.push_back(level == 15 ? 1.0f : level == 0 && curved ? ink(6.5f) : ink(static_cast<float>(level) + 0.5f));
    }
  }
  return out;
}

std::map<u32, int> ReadWays(std::string_view text) {
  std::map<u32, int> ways;
  while (text.size() >= 3) {
    const u32 code = static_cast<u8>(text[0]);
    size_t at = 2;  // past the colon
    int way = 0;
    for (; at < text.size() && text[at] != ' '; ++at) way = way * 10 + (text[at] - '0');
    ways[code] = way;
    text.remove_prefix(std::min(at + 1, text.size()));
  }
  return ways;
}

struct Letter {
  EaGlyph glyph;
  std::vector<Outline> outlines;
};

std::vector<Letter> TraceFont(std::span<const u8> sfn, std::string_view waysText, u32 last) {
  Image sheet;
  std::vector<EaGlyph> glyphs;
  if (!ReadEaFont(sfn, sheet, glyphs)) return {};
  bool curved = true;
  for (size_t i = 3; i < sheet.rgba.size(); i += 4) curved = curved && (sheet.rgba[i] == 0 || sheet.rgba[i] >= 6 * 17);
  const auto trace = [&](const EaGlyph& g, const FontHabits& habits, int way) {
    const Ink ink = InkOf(sheet, g, curved);
    return TraceLetter(ink.least, ink.most, static_cast<int>(g.w), static_cast<int>(g.h), habits, way);
  };

  // What the letters with straight lines and square corners have in common: first their lean, then with it the corners.
  constexpr std::string_view kStraight = "BDEFHIKLMNPRTUZ1457";
  FontHabits habits;
  for (int pass = 0; pass < 2; ++pass) {
    std::vector<std::vector<Outline>> some;
    for (const EaGlyph& g : glyphs) {
      if (g.code < 128 && kStraight.find(static_cast<char>(g.code)) != std::string_view::npos) some.push_back(trace(g, habits, -1));
    }
    const FontHabits found = FindHabits(some, habits);
    if (pass == 0) habits.lean = found.lean;
    else habits = found;
  }

  std::erase_if(glyphs, [&](const EaGlyph& g) { return g.w > kLargestLetter || g.h > kLargestLetter || g.code == 0 || g.code > last; });
  std::stable_sort(glyphs.begin(), glyphs.end(), [](const EaGlyph& a, const EaGlyph& b) { return a.code < b.code; });
  glyphs.erase(std::unique(glyphs.begin(), glyphs.end(), [](const EaGlyph& a, const EaGlyph& b) { return a.code == b.code; }), glyphs.end());
  const std::map<u32, int> ways = ReadWays(waysText);
  std::vector<Letter> letters(glyphs.size());
  std::atomic<size_t> next{0};
  std::vector<std::thread> helpers;  // a letter takes some hundredths of a second
  const auto work = [&] {
    for (size_t i; (i = next++) < glyphs.size();) {
      const auto way = ways.find(glyphs[i].code);
      letters[i] = {glyphs[i], trace(glyphs[i], habits, way == ways.end() ? -1 : way->second)};
    }
  };
  for (unsigned i = 1; i < std::clamp(std::thread::hardware_concurrency() / 2, 1u, 6u); ++i) helpers.emplace_back(work);
  work();
  for (std::thread& t : helpers) t.join();
  // What has ink but came out empty is left to be enlarged, and so is what is faint all over: an outline would be solid.
  std::erase_if(letters, [&](const Letter& l) {
    const Ink ink = InkOf(sheet, l.glyph, curved);
    const float darkest = ink.least.empty() ? 0.0f : *std::ranges::max_element(ink.least);
    return darkest > 0.0f && (l.outlines.empty() || darkest < 0.5f);
  });
  return letters;
}

// TrueType is big endian.
struct Table {
  std::vector<u8> bytes;
  Table& U8(int v) { return bytes.push_back(static_cast<u8>(v)), *this; }
  Table& U16(int v) { return U8(v >> 8).U8(v); }
  Table& U32(u32 v) { return U16(static_cast<int>(v >> 16)).U16(static_cast<int>(v & 0xFFFF)); }
  Table& Zeros(int n) { return bytes.insert(bytes.end(), static_cast<size_t>(n), u8{0}), *this; }
  void Pad() { while (bytes.size() % 4) bytes.push_back(0); }
};

struct Box {
  int x0 = 32767, y0 = 32767, x1 = -32768, y1 = -32768;
  bool Empty() const { return x1 < x0; }
  void Add(int x, int y) { x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y); }
  void Add(const Box& b) { if (!b.Empty()) Add(b.x0, b.y0), Add(b.x1, b.y1); }
};

struct Point {
  int x, y;
  bool on;
};

// A letter's description ("glyf"). `baseline` is where the letters stand, from the top of the line in pixels.
int AddGlyph(const Letter& l, int baseline, Table& out, Box& box) {
  std::vector<std::vector<Point>> contours;
  int points = 0;
  for (const Outline& o : l.outlines) {
    std::vector<Point> c;
    const auto add = [&](float x, float y, bool on) {
      const Point p{static_cast<int>(std::lround((static_cast<float>(l.glyph.xOffset) + x) * kUnits)),
                    static_cast<int>(std::lround((static_cast<float>(baseline - l.glyph.yOffset) - y) * kUnits)), on};
      if (!c.empty() && c.back().on && on && c.back().x == p.x && c.back().y == p.y) return;
      c.push_back(p);
    };
    for (size_t i = 0; i < o.size(); ++i) {
      const CornerCurve k = CurveAt(o, i);
      add(k.ax, k.ay, true);
      if (k.ax == k.bx && k.ay == k.by) continue;
      add(k.c1x, k.c1y, false), add(k.c2x, k.c2y, false);  // the point halfway between two such is understood
      add(k.bx, k.by, true);
    }
    while (c.size() > 1 && c.back().on && c.front().on && c.back().x == c.front().x && c.back().y == c.front().y) c.pop_back();
    if (c.size() < 3) continue;
    std::reverse(c.begin(), c.end());  // ink to the right of the lines
    for (const Point& p : c) box.Add(p.x, p.y);
    points += static_cast<int>(c.size());
    contours.push_back(std::move(c));
  }
  if (contours.empty()) return 0;
  out.U16(static_cast<int>(contours.size())).U16(box.x0).U16(box.y0).U16(box.x1).U16(box.y1);
  int last = -1;
  for (const auto& c : contours) out.U16(last += static_cast<int>(c.size()));
  out.U16(0);  // no instructions
  for (const auto& c : contours) {
    for (const Point& p : c) out.U8(p.on ? 1 : 0);
  }
  for (const bool vertical : {false, true}) {
    int from = 0;
    for (const auto& c : contours) {
      for (const Point& p : c) {
        const int at = vertical ? p.y : p.x;
        out.U16(at - from);
        from = at;
      }
    }
  }
  out.Pad();
  return points;
}

Table CodeTable(const std::vector<Letter>& letters) {  // "cmap", format 4; letter i is glyph i + 1
  struct Run {
    int first, last, glyph;
  };
  std::vector<Run> runs;
  for (size_t i = 0; i < letters.size(); ++i) {
    const int code = static_cast<int>(letters[i].glyph.code);
    if (!runs.empty() && runs.back().last + 1 == code) runs.back().last = code;
    else runs.push_back({code, code, static_cast<int>(i) + 1});
  }
  runs.push_back({0xFFFF, 0xFFFF, 0});
  const int n = static_cast<int>(runs.size());
  int power = 1, log = 0;
  while (power * 2 <= n) power *= 2, ++log;
  Table t;
  t.U16(0).U16(1).U16(3).U16(1).U32(12);  // one table, for Unicode on Windows
  t.U16(4).U16(16 + n * 8).U16(0).U16(n * 2).U16(power * 2).U16(log).U16((n - power) * 2);
  for (const Run& r : runs) t.U16(r.last);
  t.U16(0);
  for (const Run& r : runs) t.U16(r.first);
  for (const Run& r : runs) t.U16(r.first == 0xFFFF ? 1 : r.glyph - r.first);
  for (int i = 0; i < n; ++i) t.U16(0);
  return t;
}

Table NameTable(std::string_view name) {
  const std::pair<int, std::string> entries[] = {{1, std::string(name)}, {2, "Regular"}, {4, std::string(name)}, {6, std::string(name)}};
  Table t;
  t.U16(0).U16(static_cast<int>(std::size(entries))).U16(6 + 12 * static_cast<int>(std::size(entries)));
  int at = 0;
  for (const auto& [id, text] : entries) {
    t.U16(3).U16(1).U16(0x409).U16(id).U16(static_cast<int>(text.size()) * 2).U16(at);
    at += static_cast<int>(text.size()) * 2;
  }
  for (const auto& entry : entries) {
    for (const char c : entry.second) t.U16(static_cast<u8>(c));
  }
  return t;
}

u32 Sum(std::span<const u8> bytes) {
  u32 sum = 0;
  for (size_t i = 0; i < bytes.size(); ++i) sum += static_cast<u32>(bytes[i]) << (24 - i % 4 * 8);
  return sum;
}

}  // namespace

std::vector<u8> MakeVectorFont(std::span<const u8> sfn, std::string_view name, std::string_view ways, u32 last) {
  const std::vector<Letter> letters = TraceFont(sfn, ways, std::min(last, 0xFFFEu));
  if (letters.empty()) return {};
  int height = 1, baseline = 0;
  for (const Letter& l : letters) {
    const int bottom = l.glyph.yOffset + static_cast<int>(l.glyph.h);
    height = std::max(height, bottom);
    if (l.glyph.code == 'H') baseline = bottom;
  }
  if (baseline <= 0) baseline = height;

  Table glyf, loca, hmtx;
  Box all;
  int mostPoints = 0, mostContours = 0, widest = 0;
  loca.U32(0).U32(0);  // the first glyph stands for letters that aren't there, and is empty
  hmtx.U16(height * kUnits / 2).U16(0);
  for (const Letter& l : letters) {
    Box box;
    mostPoints = std::max(mostPoints, AddGlyph(l, baseline, glyf, box));
    mostContours = std::max(mostContours, static_cast<int>(l.outlines.size()));
    all.Add(box);
    loca.U32(static_cast<u32>(glyf.bytes.size()));
    const int advance = std::max(l.glyph.advance, 0) * kUnits;
    widest = std::max(widest, advance);
    hmtx.U16(advance).U16(box.Empty() ? 0 : box.x0);
  }
  if (all.Empty()) return {};
  const int count = static_cast<int>(letters.size()) + 1, em = std::clamp(height * kUnits, 16, 16384);
  const int ascent = baseline * kUnits, descent = (baseline - height) * kUnits;
  Table head, hhea, maxp, os2, post;
  head.U32(0x10000).U32(0x10000).U32(0).U32(0x5F0F3CF5).U16(3).U16(em).Zeros(16);
  head.U16(all.x0).U16(all.y0).U16(all.x1).U16(all.y1).U16(0).U16(8).U16(2).U16(1).U16(0);
  hhea.U32(0x10000).U16(ascent).U16(descent).U16(0).U16(widest).U16(0).U16(0).U16(all.x1).U16(1).U16(0).Zeros(12).U16(count);
  maxp.U32(0x10000).U16(count).U16(mostPoints).U16(mostContours).U16(0).U16(0).U16(1).Zeros(16);
  os2.U16(4).U16(widest / 2).U16(400).U16(5).U16(0).Zeros(20).U16(0).Zeros(10).U32(3).Zeros(12).U32(0x53535855);
  os2.U16(0x40).U16(static_cast<int>(letters.front().glyph.code)).U16(static_cast<int>(letters.back().glyph.code));
  os2.U16(ascent).U16(descent).U16(0).U16(std::max(all.y1, 0)).U16(std::max(-all.y0, 0)).U32(1).U32(0);
  os2.U16(ascent / 2).U16(ascent).U16(0).U16(32).U16(1);
  post.U32(0x30000).Zeros(28);

  std::pair<const char*, Table> tables[] = {{"OS/2", os2}, {"cmap", CodeTable(letters)}, {"glyf", glyf}, {"head", head}, {"hhea", hhea},
                                            {"hmtx", hmtx}, {"loca", loca}, {"maxp", maxp}, {"name", NameTable(name)}, {"post", post}};
  constexpr int kTables = static_cast<int>(std::size(tables));
  Table out;
  out.U32(0x10000).U16(kTables).U16(128).U16(3).U16(kTables * 16 - 128);
  u32 at = 12 + kTables * 16;
  size_t headAt = 0;
  for (auto& [tag, table] : tables) {
    for (int i = 0; i < 4; ++i) out.U8(tag[i]);
    const u32 size = static_cast<u32>(table.bytes.size());
    table.Pad();
    if (std::string_view(tag) == "head") headAt = at;
    out.U32(Sum(table.bytes)).U32(at).U32(size);
    at += static_cast<u32>(table.bytes.size());
  }
  for (const auto& entry : tables) out.bytes.insert(out.bytes.end(), entry.second.bytes.begin(), entry.second.bytes.end());
  const u32 whole = 0xB1B0AFBAu - Sum(out.bytes);
  for (size_t i = 0; i < 4; ++i) out.bytes[headAt + 8 + i] = static_cast<u8>(whole >> (24 - i * 8));
  return std::move(out.bytes);
}

std::string VectorFontPath(std::string_view sfnPath) {
  std::string path(sfnPath);
  if (path.size() > 4 && path[path.size() - 4] == '.') path.resize(path.size() - 4);
  return path + ".TTF";
}

void WriteVectorFonts(const std::string& dir, std::span<const FontToTrace> fonts) {
  for (const FontToTrace& f : fonts) {
    const std::string path = platform::JoinPath(dir, f.file);
    const std::string_view name = std::string_view(f.file).substr(std::string_view(f.file).rfind('/') + 1);
    std::vector<u8> sfn;
    const std::vector<u8> ttf = platform::ReadFile(path + ".SFN", sfn) ? MakeVectorFont(sfn, name, f.ways, f.last) : std::vector<u8>();
    if (ttf.empty() || !platform::WriteFile(path + ".TTF", std::string_view(reinterpret_cast<const char*>(ttf.data()), ttf.size()))) {
      log::Warn("No outlines could be made of {}.SFN; its letters are enlarged as they are", f.file);
    }
  }
}

}  // namespace ssx::games::common
