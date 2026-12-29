#include "room_row.h"

#include "ssx/ui/widgets.h"

#include <algorithm>
#include <format>

namespace ssx::launcher::detail {

const LobbyMap* FindMap(const LobbyContent& content, const std::string& courseId, EventType type) {
  for (const LobbyGame& g : content.games) {
    for (size_t i = 0; i < g.maps.size(); ++i) {
      if (!courseId.empty() && g.maps[i].contentId == courseId) return &g.maps[static_cast<size_t>(MapFor(g.maps, static_cast<int>(i), type))];
    }
  }
  return nullptr;
}

const LobbyGame* FindGame(const LobbyContent& content, const std::string& id) {
  for (const LobbyGame& g : content.games) {
    if (g.id == id && !g.listedOnly) return &g;
  }
  return nullptr;
}

bool RoomRow(const ScreenFrame& f, const ui::Theme& theme, ui::WidgetId id, const Rect& rect, bool inView, const ListedRoom& p, const LobbyContent& content) {
  constexpr const char* kDot = "  \xC2\xB7  ";
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s, x = rect.x / s, y = rect.y / s, width = rect.w / s, rowH = rect.h / s, middle = y + rowH * 0.5f;
  const auto say = [&](render::FontId font, float px, float at, float line, float room, Color colour, const std::string& text, bool toLeft = false) {
    px *= s;
    float w = c.MeasureText(font, px, text);
    if (w > room * s && w > 0.0f) px *= std::max(0.0f, room * s) / w, w = room * s;
    c.DrawTextBaseline(font, px, Vec2(at * s - (toLeft ? w : 0.0f), f.CapBaseline(font, px, line * s)), colour, text);
  };
  const LobbyMap* map = FindMap(content, p.courseId, p.type);
  const LobbyGame* game = FindGame(content, p.gameId);
  const bool full = p.players >= p.most, open = map && game && !full && !p.otherVersion;
  const ui::Interaction ia = ui.Interact(id, rect, inView ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
  const float hot = ui.Animate(id ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
  c.FillRect(rect, theme.RowFill(theme.Ink(0.05f + 0.07f * hot), hot), theme.Round(10 * s));
  if (ia.focused && ui.UsingNav()) c.StrokeRect(rect, theme.accent, 2 * s, theme.Round(10 * s));
  const Color strong = theme.OnRow(open ? theme.textPrimary : theme.textDim, hot), dim = theme.OnRow(theme.textDim, hot);

  // The map's picture, whole, whatever shape its game's pictures have.
  const float boxH = rowH - 16, boxW = boxH * 1.5f;
  if (const render::CanvasImage* picture = !map || map->image.empty() ? nullptr : c.LoadImageFile(map->image); picture && picture->height > 0 && picture->width > 0) {
    const float shape = static_cast<float>(picture->width) / static_cast<float>(picture->height);
    const float w = std::min(boxW, boxH * shape), h = w / shape;
    c.DrawImage(*picture, f.R(x + 12 + (boxW - w) * 0.5f, middle - h * 0.5f, w, h));
  }
  const bool wide = width > 900.0f;
  const std::string state = p.otherVersion ? "Another version" : full ? "Full" : p.raceOn ? "In an event" : "In the lobby";
  const float right = x + width - 22, playersX = wide ? right - 120 : right, stateX = playersX - 100;
  const float textX = x + boxW + 34, room = (wide ? stateX - 170 : playersX - 80) - textX;
  // What it is called, or whose it is, over what is ridden there.
  const std::string title = !p.name.empty() ? p.name : p.host + "'s party";
  std::string whose = p.name.empty() ? std::string() : p.host;
  if (!p.tag.empty()) whose += (whose.empty() ? "" : kDot) + p.tag;
  const std::string what = (map ? map->name : std::string("A map you don't have")) + kDot + (game ? game->name : std::string("A game you don't have")) + kDot + EventTypeName(p.type);
  say(theme.fontBold, 32, textX, y + rowH * 0.33f, room, strong, title);
  say(theme.fontSemiBold, 24, textX, y + rowH * 0.70f, room, dim, what + (whose.empty() ? std::string() : kDot + whose) + (wide || (open && !p.raceOn) ? std::string() : kDot + state));
  if (wide) say(theme.fontSemiBold, 24, stateX, middle, 160, dim, state, true);
  say(theme.fontBold, 32, playersX, middle, 90, strong, std::format("{}/{}", p.players, p.most), true);
  if (wide && p.direct) say(theme.fontSemiBold, 24, right, middle, 110, dim, "Direct", true);
  if (wide && p.ping >= 0) say(theme.fontSemiBold, 24, right, middle, 110, dim, std::format("{} ms", p.ping), true);
  return ia.clicked && open;
}

}  // namespace ssx::launcher::detail
