#include "ssx/launcher/style.h"

#include "ssx/core/image.h"
#include "ssx/core/log.h"
#include "ssx/core/xml.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <string_view>
#include <utility>

namespace ssx::launcher {
namespace {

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

// Files sit beside style.xml, never anywhere else.
bool PlainFileName(std::string_view s) { return !s.empty() && s != ".." && s.find_first_of("/\\:") == std::string_view::npos; }

// Far more than any style needs, so that a file put there by mistake isn't read whole.
constexpr u64 kMaxStyleFile = 4u << 20;

bool ReadStyle(const std::string& dir, XmlElement& root) {
  const std::string path = platform::JoinPath(dir, kStyleFile);
  std::vector<u8> bytes;
  if (dir.empty() || !platform::PathExists(path)) return false;
  platform::FileReader reader;
  if (!reader.Open(path) || reader.Size() > kMaxStyleFile) {
    log::Warn("{} can't be read", path);
    return false;
  }
  bytes.resize(static_cast<size_t>(reader.Size()));
  std::string error;
  if (!reader.ReadAt(0, bytes.data(), bytes.size())) error = "can't be read";
  else if (ParseXml(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()), root, error) && root.name != "style") error = "its first element isn't <style>";
  if (error.empty()) return true;
  log::Warn("{}: {}", path, error);
  return false;
}

// Takes an element's attributes. What is missing keeps the value it has; anything unusable makes the element so.
class Attributes {
public:
  Attributes(const std::string& dir, const XmlElement& element) : dir_(dir), element_(element) {}

  Attributes& Number(std::string_view key, float& out, float lowest = -100000.0f, float highest = 100000.0f) {
    if (const std::string* v = element_.Attribute(key)) {
      if (ParseNumber(*v, out)) out = std::clamp(out, lowest, highest);
      else Bad(key);
    }
    return *this;
  }
  Attributes& Whole(std::string_view key, int& out, int lowest, int highest) {
    float v = static_cast<float>(out);
    Number(key, v, static_cast<float>(lowest), static_cast<float>(highest));
    out = static_cast<int>(v);
    return *this;
  }
  Attributes& Colour(std::string_view key, Color& out) {
    const std::string* v = element_.Attribute(key);
    if (v && !ParseColor(*v, out)) Bad(key);
    return *this;
  }
  Attributes& Yes(std::string_view key, bool& out) {
    const std::string* v = element_.Attribute(key);
    if (v && *v != "yes" && *v != "no") Bad(key);
    if (v) out = *v == "yes";
    return *this;
  }
  // The full path of the file it names.
  Attributes& File(std::string& out) {
    const std::string* v = element_.Attribute("file");
    if (v && PlainFileName(*v)) out = platform::JoinPath(dir_, *v);
    else Bad("file");
    return *this;
  }
  // A length, or "fill": as far as the picture goes.
  Attributes& Length(std::string_view key, float& out, bool& fill) {
    const std::string* v = element_.Attribute(key);
    if (v && *v == "fill") fill = true;
    else if (v) Number(key, out, 0.0f);
    else Bad(key);
    return *this;
  }
  bool Ok() const { return ok_; }
  void Bad(std::string_view key) {
    ok_ = false;
    log::Warn("{}, line {}: <{}> has no usable '{}'", platform::JoinPath(dir_, kStyleFile), element_.line, element_.name, key);
  }

private:
  const std::string& dir_;
  const XmlElement& element_;
  bool ok_ = true;
};

void ReadBackground(const std::string& dir, const XmlElement& element, ui::Backdrop& out) {
  for (const XmlElement& e : element.children) {
    Attributes a(dir, e);
    if (e.name == "stop") {
      ui::Backdrop::Stop stop;
      if (a.Number("at", stop.at, 0.0f, 1.0f).Colour("color", stop.color).Ok()) out.gradient.push_back(stop);
    } else if (e.name == "picture" || e.name == "fill") {
      ui::Backdrop::Piece p;
      p.color = Color(1, 1, 1, 1);
      if (e.name == "picture") a.File(p.file).Number("tile", p.tile, 4.0f).Yes("flip", p.flip);
      a.Colour("color", p.color).Number("x", p.box.x).Number("y", p.box.y).Length("width", p.box.w, p.fillWidth).Length("height", p.box.h, p.fillHeight);
      p.toY = p.box.y;
      a.Number("margin", p.margin).Yes("front", p.front).Number("to-y", p.toY).Number("seconds", p.seconds, 0.1f);
      if (const std::string* from = e.Attribute("from")) {
        p.right = from->find("right") != std::string::npos;
        p.bottom = from->find("bottom") != std::string::npos;
      }
      if (a.Ok()) out.pieces.push_back(std::move(p));
    } else if (e.name == "snow") {
      ui::Backdrop::Snow snow;
      snow.count = 10, snow.size = 60.0f;
      a.File(snow.file).Whole("count", snow.count, 0, 200).Number("size", snow.size, 1.0f, 1000.0f).Number("alpha", snow.alpha, 0.0f, 1.0f);
      a.Number("cross-min", snow.crossMin, 0.1f, 60.0f).Number("cross-max", snow.crossMax, 0.1f, 60.0f);
      if (snow.crossMax > 0.0f) snow.crossMin = std::clamp(snow.crossMin, 0.1f, snow.crossMax);
      if (a.Ok()) out.snow.push_back(std::move(snow));
    } else {
      log::Warn("{}, line {}: unknown <{}>", platform::JoinPath(dir, kStyleFile), e.line, e.name);
    }
  }
  std::stable_sort(out.gradient.begin(), out.gradient.end(), [](const auto& a, const auto& b) { return a.at < b.at; });
}

}  // namespace

std::string ReadStyleName(const std::string& dir) {
  XmlElement root;
  if (!ReadStyle(dir, root)) return {};
  if (const std::string* name = root.Attribute("name"); name && !name->empty()) return *name;
  const std::string folder = dir.substr(dir.find_last_of("/\\") + 1);
  return folder.empty() ? "Unnamed style" : folder;
}

u64 StyleStamp(const std::string& dir) {
  u64 stamp = 0;
  bool there = false;
  for (const platform::DirectoryEntry& e : platform::ListDirectory(dir)) {
    if (e.isDirectory) continue;
    there = there || e.name == kStyleFile;
    // Each file by itself and then added up, as they come in no order.
    u64 h = 14695981039346656037ull;
    const auto mix = [&](u64 v) { h = (h ^ v) * 1099511628211ull; };
    for (const char c : e.name) mix(static_cast<unsigned char>(c));
    mix(e.size);
    mix(static_cast<u64>(e.modifiedUnix));
    stamp += h;
  }
  return there ? std::max<u64>(stamp, 1) : 0;
}

StyleSounds ReadStyleSounds(const std::string& dir) {
  constexpr std::pair<std::string_view, ui::Cue> kCues[] = {
      {"move", ui::Cue::Move}, {"change", ui::Cue::Change}, {"accept", ui::Cue::Accept}, {"back", ui::Cue::Back}};
  StyleSounds out;
  XmlElement root;
  if (!ReadStyle(dir, root)) return out;
  for (const XmlElement& e : root.children) {
    if (e.name != "sound" && e.name != "music") continue;
    StyleSound* target = e.name == "music" ? &out.music : nullptr;
    const std::string* cue = e.Attribute("for");
    for (const auto& [name, value] : kCues) {
      if (!target && cue && *cue == name) target = &out.cues[static_cast<int>(value)];
    }
    Attributes a(dir, e);
    StyleSound sound;
    a.File(sound.file).Number("gain", sound.gain, 0.0f, 2.0f);
    if (!target) a.Bad("for");
    if (a.Ok()) *target = std::move(sound);
  }
  return out;
}

std::optional<LoadedStyle> LoadStyle(const std::string& dir, const ui::Theme& base, render::FontAtlas& fonts, render::FontId earlier) {
  XmlElement root;
  if (!ReadStyle(dir, root)) return std::nullopt;
  LoadedStyle loaded{base, earlier};
  ui::Theme& t = loaded.theme;
  auto backdrop = std::make_shared<ui::Backdrop>();
  render::BitmapFont font;
  std::string fontFile;
  const std::pair<std::string_view, Color*> colors[] = {
      {"accent", &t.accent}, {"accent-text", &t.accentText}, {"text", &t.textPrimary}, {"text-dim", &t.textDim},
      {"main-text", &t.mainText}, {"main-text-dim", &t.mainTextDim}, {"main-accent", &t.mainAccent},
      {"ink", &t.ink}, {"bar", &t.bar}, {"bar-text", &t.barText}, {"bar-text-dim", &t.barTextDim}, {"page", &t.page}, {"panel", &t.panel},
      {"menu-bar", &t.menuBar}, {"menu-page", &t.menuPage}, {"focus-fill", &t.focusFill}, {"focus-text", &t.focusText}};
  bool mainText = false, mainTextDim = false, mainAccent = false;

  for (const XmlElement& e : root.children) {
    Attributes a(dir, e);
    if (e.name == "color") {
      const std::string* name = e.Attribute("name");
      const auto* c = std::find_if(std::begin(colors), std::end(colors), [&](const auto& entry) { return name && entry.first == *name; });
      if (c == std::end(colors)) {
        a.Bad("name");
      } else if (!e.Attribute("value")) {
        a.Bad("value");
      } else if (a.Colour("value", *c->second).Ok()) {
        mainText = mainText || c->second == &t.mainText;
        mainTextDim = mainTextDim || c->second == &t.mainTextDim;
        mainAccent = mainAccent || c->second == &t.mainAccent;
      }
    } else if (e.name == "shape") {
      a.Number("roundness", t.roundness, 0.0f, 2.0f);
    } else if (e.name == "background") {
      ReadBackground(dir, e, *backdrop);
    } else if (e.name == "font") {
      font = {};
      fontFile.clear();
      a.File(fontFile).Number("cap-height", font.capHeight, 1.0f).Number("baseline", font.baseline);
      a.Number("size", font.size, 0.1f, 4.0f).Number("width", font.widthScale, 0.1f, 4.0f);
      if (font.capHeight < 1.0f) a.Bad("cap-height");
      if (!a.Ok()) fontFile.clear();
      for (const XmlElement& g : e.children) {
        if (g.name != "glyph") continue;
        render::BitmapFont::Glyph glyph;
        int code = 0;
        constexpr int kMost = 1 << 16;
        Attributes ga(dir, g);
        ga.Whole("code", code, 0, 0x10FFFF).Whole("x", glyph.x, 0, kMost).Whole("y", glyph.y, 0, kMost).Whole("w", glyph.w, 0, kMost).Whole("h", glyph.h, 0, kMost);
        ga.Number("dx", glyph.xOffset).Number("dy", glyph.yOffset).Number("advance", glyph.advance);
        glyph.code = static_cast<char32_t>(code);
        if (ga.Ok() && code > 0) font.glyphs.push_back(glyph);
      }
    } else if (e.name != "sound" && e.name != "music") {
      log::Warn("{}, line {}: unknown <{}>", platform::JoinPath(dir, kStyleFile), e.line, e.name);
    }
  }
  // The main screen is like the others where the style doesn't say.
  if (!mainText) t.mainText = t.textPrimary;
  if (!mainTextDim) t.mainTextDim = t.textDim;
  if (!mainAccent) t.mainAccent = t.accent;
  if (!backdrop->gradient.empty() || !backdrop->pieces.empty() || !backdrop->snow.empty()) t.backdrop = std::move(backdrop);

  std::vector<u8> bytes;
  Image sheet;
  if (!fontFile.empty() && platform::ReadFile(fontFile, bytes) && DecodeTga(bytes, sheet)) {
    font.width = static_cast<int>(sheet.width);
    font.height = static_cast<int>(sheet.height);
    font.coverage.resize(static_cast<size_t>(sheet.width) * sheet.height);
    for (size_t i = 0; i < font.coverage.size(); ++i) font.coverage[i] = sheet.rgba[i * 4 + 3];
    // One weight for all three: game fonts have no others.
    font.fallback = base.fontSemiBold;
    if (earlier == render::kInvalidFont || !fonts.ReplaceBitmapFont(earlier, font)) loaded.font = fonts.AddBitmapFont("style font", std::move(font));
    if (loaded.font != render::kInvalidFont) t.fontRegular = t.fontSemiBold = t.fontBold = loaded.font;
  }
  return loaded;
}

}  // namespace ssx::launcher
