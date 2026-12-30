#include "hudworld.h"

namespace ssx::online::tricky::hud {

thread_local cHUDAppMan* cHUDAppMan::TheAppMan = nullptr;

namespace {

Color ColourOf(const tARGB& c) { return Color(c.R, c.G, c.B, std::clamp(c.A, 0.0f, 1.0f)); }

std::u16string_view View(const unsigned short* text) {
  static_assert(sizeof(unsigned short) == sizeof(char16_t));
  return {reinterpret_cast<const char16_t*>(text), static_cast<size_t>(textLength(text))};
}

}  // namespace

const unsigned short* appText(int id) {
  static const unsigned short kNone[1] = {};
  const auto& texts = cAppMan::TheAppMan->Texts;
  return id >= 0 && static_cast<size_t>(id) < texts.size() && !texts[static_cast<size_t>(id)].empty() ? texts[static_cast<size_t>(id)].data() : kNone;
}

int getShowoffMedal(int points, const int* goals) {
  for (int i = 0; i < 3; ++i) {
    if (points >= goals[i]) return i;
  }
  return kMedalNone;
}

void c2DRender::drawTexturedRect(float x, float y, float w, float h, float top, float left, float right, float bottom) {
  cGraphicsMan& graphics = cAppMan::TheAppMan->Graphics;
  if (graphics.Texture < 0 || Colour.A <= 0.0f || w == 0.0f || h == 0.0f) return;
  const float shift = cAppMan::TheAppMan->Margin;  // what comes out has the picture's left edge at 0
  const auto put = [&](float at, float wide, float from, float to) {
    graphics.Quads.push_back({.picture = graphics.Texture, .at = Vec2(at + shift, y), .size = Vec2(wide, h), .from = Vec2(from, top), .to = Vec2(to, bottom), .colour = ColourOf(Colour), .layer = graphics.Layer, .button = graphics.Button});
  };
  // What touches the edge of a 4:3 screen goes on to the picture's with its outermost column (portDrawRect).
  if (StretchEdges && shift > 0.0f && x <= 0.5f) put(-shift, shift + x, left, left);
  if (StretchEdges && shift > 0.0f && x + w >= 639.5f) put(x + w, 640.0f + shift - x - w, right, right);
  put(x, w, left, right);
}

void c2DRender::drawRect(float x, float y, float w, float h) {
  cGraphicsMan& graphics = cAppMan::TheAppMan->Graphics;
  if (Colour.A <= 0.0f || w == 0.0f || h == 0.0f) return;
  const float shift = cAppMan::TheAppMan->Margin;
  if (StretchEdges && x <= 0.0f && x + w >= 640.0f) x -= shift, w += 2.0f * shift;  // portReachSides
  if (w < 0.0f) x += w, w = -w;
  graphics.Quads.push_back({.at = Vec2(x + shift, y), .size = Vec2(w, h), .colour = ColourOf(Colour), .layer = graphics.Layer});
}

void cFont::text(float x, float y, const unsigned short* str, float scale) {
  cAppMan& app = *cAppMan::TheAppMan;
  if (app.Shapes.Colour.A <= 0.0f) return;
  Glyphs->Line(View(str), Vec2(x + ShiftX + app.Margin, y), scale, ColourOf(app.Shapes.Colour), app.Graphics.Quads, app.Graphics.Layer);
}

void cFont::textShadowed(float scale, float x, float y, const unsigned short* str) {
  cGraphicsMan& graphics = cAppMan::TheAppMan->Graphics;
  const int layer = std::max(graphics.GetDrawLayer() - 1, 0);
  const tARGB colour = gShapeRenderer.Colour;
  gShapeRenderer.Colour = tARGB(colour.A, 0.0f, 0.0f, 0.0f);
  graphics.SetDrawLayer(layer);
  text(x + 2.0f, y + 2.0f, str, scale);
  gShapeRenderer.Colour = colour;
  graphics.SetDrawLayer(layer + 1);
  text(x, y, str, scale);
}

namespace {

struct Widened {
  explicit Widened(const char* str) {
    for (; *str && length < 2 * kTextSize; ++str) text[length++] = static_cast<unsigned char>(*str);
  }
  int length = 0;
  unsigned short text[2 * kTextSize + 1] = {};
};

}  // namespace

void cFont::textShadowed(float scale, float x, float y, const char* str) { textShadowed(scale, x, y, Widened(str).text); }
void cFont::textCentred(float scale, float x, float y, const char* str) { textCentred(scale, x, y, Widened(str).text); }
void cFont::textCentred(float scale, float x, float y, const unsigned short* str) { textShadowed(scale, x - static_cast<float>(textExtent(str, nullptr, scale)) * 0.5f, y, str); }
void cFont::textRight(float scale, float x, float y, const char* str) { textRight(scale, x, y, Widened(str).text); }
void cFont::textRight(float scale, float x, float y, const unsigned short* str) { textShadowed(scale, x - static_cast<float>(textExtent(str, nullptr, scale)), y, str); }
int cFont::textExtent(const char* str, tRect* rect, float scale) const { return textExtent(Widened(str).text, rect, scale); }
int cFont::textExtent(const unsigned short* str, tRect* rect, float scale) const {
  const Letters::Extent size = Glyphs->Measure(View(str), scale);
  if (rect) *rect = {0, 0, size.width, size.height};
  return size.width;
}

void USTR_vsprintf(unsigned short* dest, const unsigned short* format, va_list args) {
  // One less than there is room for, as some texts are written behind a sign.
  unsigned short* const end = dest + kTextSize - 2;
  const auto put = [&](unsigned short c) {
    if (dest < end) *dest++ = c;
  };
  for (; *format; ++format) {
    if (*format != '%') {
      put(*format);
      continue;
    }
    ++format;
    int width = 0;
    const bool zeros = *format == '0';
    for (; *format >= '0' && *format <= '9'; ++format) width = std::min(width * 10 + (*format - '0'), 9);
    if (*format == 0) break;
    if (*format == 'd') {
      char number[24];
      std::snprintf(number, sizeof(number), zeros ? "%0*d" : "%*d", width, va_arg(args, int));
      for (const char* c = number; *c; ++c) put(static_cast<unsigned char>(*c));
    } else if (*format == 's') {
      for (const unsigned short* c = va_arg(args, const unsigned short*); *c; ++c) put(*c);
    } else if (*format == 'c') {
      put(static_cast<unsigned short>(va_arg(args, int)));
    } else {
      put(*format);
    }
  }
  *dest = 0;
}

}  // namespace ssx::online::tricky::hud
