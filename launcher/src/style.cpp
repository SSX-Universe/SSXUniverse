#include "ssx/launcher/style.h"

#include "ssx/core/image.h"
#include "ssx/core/log.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <string_view>
#include <utility>

namespace ssx::launcher {
namespace {

using Words = std::vector<std::string_view>;

std::string_view Trim(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) s.remove_prefix(1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
  return s;
}

Words Split(std::string_view s) {
  Words words;
  while (!(s = Trim(s)).empty()) {
    const size_t end = std::min(s.find(' '), s.size());
    words.push_back(s.substr(0, end));
    s.remove_prefix(end);
  }
  return words;
}

bool ParseColor(std::string_view s, Color& out) {
  u32 v = 0;
  const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), v, 16);
  if (error != std::errc{} || end != s.data() + s.size() || (s.size() != 6 && s.size() != 8)) return false;
  out = s.size() == 6 ? Color::Hex(v) : Color::Hex(v >> 8, static_cast<float>(v & 0xFF) / 255.0f);
  return true;
}

bool ParseNumber(std::string_view s, float& out) {
  float v = 0.0f;
#if defined(__cpp_lib_to_chars)
  const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), v);
  if (error != std::errc{} || end != s.data() + s.size()) return false;
#else
  // A library whose from_chars has no floats (Android's). Nothing sets a locale, so strtof reads a point too.
  if (s.empty() || s.find_first_not_of("0123456789+-.eE") != std::string_view::npos || s[0] == '+') return false;
  const std::string text(s);
  char* end = nullptr;
  v = std::strtof(text.c_str(), &end);
  if (end != text.c_str() + text.size()) return false;
#endif
  if (!std::isfinite(v) || std::abs(v) > 100000.0f) return false;
  out = v;
  return true;
}

bool ParseNumbers(const Words& w, size_t first, float* out, size_t count) {
  if (w.size() < first + count) return false;
  for (size_t i = 0; i < count; ++i) {
    if (!ParseNumber(w[first + i], out[i])) return false;
  }
  return true;
}

// Files sit beside style.cfg, never anywhere else.
bool PlainFileName(std::string_view s) { return !s.empty() && s.find_first_of("/\\:") == std::string_view::npos; }

template <typename Fn>
bool ForEachLine(const std::string& dir, Fn&& fn) {
  const std::string path = platform::JoinPath(dir, "style.cfg");
  std::vector<u8> bytes;
  if (dir.empty() || !platform::PathExists(path) || !platform::ReadFile(path, bytes)) return false;
  std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
  while (!text.empty()) {
    const size_t end = std::min(text.find('\n'), text.size());
    const std::string_view line = Trim(text.substr(0, end));
    text.remove_prefix(std::min(end + 1, text.size()));
    const size_t eq = line.find('=');
    if (line.empty() || line.front() == '#' || eq == std::string_view::npos) continue;
    fn(Trim(line.substr(0, eq)), Trim(line.substr(eq + 1)));
  }
  return true;
}

bool ParsePiece(const std::string& dir, const Words& w, bool picture, ui::Backdrop::Piece& out) {
  size_t i = 0;
  if (picture) {
    if (w.empty() || !PlainFileName(w[0])) return false;
    out.file = platform::JoinPath(dir, std::string(w[0]));
    i = 1;
  }
  float box[4];
  if (w.size() <= i || !ParseColor(w[i], out.color) || !ParseNumbers(w, i + 1, box, 4)) return false;
  out.box = Rect(box[0], box[1], box[2], box[3]);
  for (size_t k = i + 5; k < w.size(); ++k) {
    if (w[k] == "right") out.right = true;
    else if (w[k] == "bottom") out.bottom = true;
    else if (w[k] == "front") out.front = true;
  }
  return true;
}

}  // namespace

std::string ReadStyleName(const std::string& dir) {
  std::string name;
  ForEachLine(dir, [&](std::string_view key, std::string_view value) {
    if (key == "name") name = value;
  });
  return name;
}

StyleSounds ReadStyleSounds(const std::string& dir) {
  constexpr std::pair<std::string_view, ui::Cue> kCues[] = {
      {"move", ui::Cue::Move}, {"change", ui::Cue::Change}, {"accept", ui::Cue::Accept}, {"back", ui::Cue::Back}};
  StyleSounds out;
  ForEachLine(dir, [&](std::string_view key, std::string_view value) {
    if (key != "sound" && key != "music") return;
    Words w = Split(value);
    StyleSound* target = key == "music" ? &out.music : nullptr;
    if (!target && !w.empty()) {
      for (const auto& [name, cue] : kCues) {
        if (w[0] == name) target = &out.cues[static_cast<int>(cue)];
      }
      w.erase(w.begin());
    }
    float gain = 0.0f;
    if (!target || w.size() != 2 || !PlainFileName(w[0]) || !ParseNumber(w[1], gain)) {
      log::Warn("{}: unusable '{}'", dir, key);
      return;
    }
    *target = {platform::JoinPath(dir, std::string(w[0])), std::clamp(gain, 0.0f, 2.0f)};
  });
  return out;
}

ui::Theme LoadStyle(const std::string& dir, const ui::Theme& base, render::FontAtlas& fonts) {
  ui::Theme t = base;
  auto backdrop = std::make_shared<ui::Backdrop>();
  render::BitmapFont font;
  std::string fontFile;
  const std::pair<std::string_view, Color*> colors[] = {
      {"accent", &t.accent}, {"accent_text", &t.accentText}, {"text", &t.textPrimary}, {"text_dim", &t.textDim},
      {"ink", &t.ink}, {"bar", &t.bar}, {"bar_text", &t.barText}, {"bar_text_dim", &t.barTextDim}, {"page", &t.page}, {"panel", &t.panel},
      {"menu_bar", &t.menuBar}, {"menu_page", &t.menuPage}, {"focus_fill", &t.focusFill}, {"focus_text", &t.focusText}};

  const bool read = ForEachLine(dir, [&](std::string_view key, std::string_view value) {
    const Words w = Split(value);
    bool ok = !w.empty();
    float n[8];
    if (const auto* c = std::find_if(std::begin(colors), std::end(colors), [&](const auto& e) { return e.first == key; });
        c != std::end(colors)) {
      ok = ParseColor(value, *c->second);
    } else if (key == "roundness") {
      ok = ParseNumbers(w, 0, n, 1);
      if (ok) t.roundness = std::clamp(n[0], 0.0f, 2.0f);
    } else if (key == "gradient") {
      ui::Backdrop::Stop stop;
      ok = w.size() == 2 && ParseNumber(w[0], stop.at) && ParseColor(w[1], stop.color);
      if (ok) backdrop->gradient.push_back(stop);
    } else if (key == "picture" || key == "fill") {
      ui::Backdrop::Piece piece;
      ok = ParsePiece(dir, w, key == "picture", piece);
      if (ok) backdrop->pieces.push_back(std::move(piece));
    } else if (key == "snow") {
      ok = (w.size() == 4 || w.size() == 6) && PlainFileName(w[0]) && ParseNumbers(w, 1, n, w.size() - 1);
      if (ok) {
        ui::Backdrop::Snow snow{platform::JoinPath(dir, std::string(w[0])), static_cast<int>(std::clamp(n[0], 0.0f, 200.0f)),
                                std::clamp(n[1], 1.0f, 1000.0f), std::clamp(n[2], 0.0f, 1.0f)};
        if (w.size() == 6) {
          snow.crossMin = std::clamp(n[3], 0.1f, 60.0f);
          snow.crossMax = std::clamp(n[4], snow.crossMin, 60.0f);
        }
        backdrop->snow.push_back(std::move(snow));
      }
    } else if (key == "font") {
      ok = w.size() == 5 && PlainFileName(w[0]) && ParseNumbers(w, 1, n, 4) && n[0] >= 1.0f && n[2] > 0.1f && n[2] < 4.0f &&
           n[3] > 0.1f && n[3] < 4.0f;
      if (ok) {
        fontFile = platform::JoinPath(dir, std::string(w[0]));
        font.capHeight = n[0];
        font.baseline = n[1];
        font.size = n[2];
        font.widthScale = n[3];
      }
    } else if (key == "glyph") {
      ok = w.size() == 8 && ParseNumbers(w, 0, n, 8) && n[0] > 0.0f;
      if (ok) {
        font.glyphs.push_back({static_cast<char32_t>(n[0]), static_cast<int>(n[1]), static_cast<int>(n[2]), static_cast<int>(n[3]),
                               static_cast<int>(n[4]), n[5], n[6], n[7]});
      }
    }
    if (!ok) log::Warn("{}: unusable '{}'", dir, key);
  });
  if (!read) return base;

  std::sort(backdrop->gradient.begin(), backdrop->gradient.end(), [](const auto& a, const auto& b) { return a.at < b.at; });
  if (!backdrop->gradient.empty()) t.backdrop = std::move(backdrop);

  std::vector<u8> bytes;
  Image sheet;
  if (!fontFile.empty() && platform::ReadFile(fontFile, bytes) && DecodeTga(bytes, sheet)) {
    font.width = static_cast<int>(sheet.width);
    font.height = static_cast<int>(sheet.height);
    font.coverage.resize(static_cast<size_t>(sheet.width) * sheet.height);
    for (size_t i = 0; i < font.coverage.size(); ++i) font.coverage[i] = sheet.rgba[i * 4 + 3];
    // One weight for all three: game fonts have no others.
    font.fallback = base.fontSemiBold;
    const render::FontId id = fonts.AddBitmapFont("style font", std::move(font));
    if (id != render::kInvalidFont) t.fontRegular = t.fontSemiBold = t.fontBold = id;
  }
  return t;
}

}  // namespace ssx::launcher
