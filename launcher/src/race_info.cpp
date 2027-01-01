#include "ssx/launcher/race_info.h"

#include "screen_common.h"

#include <algorithm>

namespace ssx::launcher {

std::vector<size_t> RaceRows(size_t riders, size_t mine, size_t room) {
  std::vector<size_t> rows;
  room = std::clamp<size_t>(room, 1, std::max<size_t>(riders, 1));
  size_t from = std::min(mine > room / 2 ? mine - room / 2 : 0, riders - std::min(room, riders));
  if (from > 0 && room > 1) rows.push_back(0), ++from;  // the first place of the window is the leader's
  while (rows.size() < room && from < riders) rows.push_back(from++);
  return rows;
}

float DrawRaceInfo(render::Canvas& canvas, const ui::Theme& theme, const RaceInfo& race, const Rect& area, float s) {
  const float left = area.x, right = area.x + area.w;
  const auto text = [&](render::FontId font, float px, float x, float y, float align, const std::string& what, Color color, float width) {
    if (what.empty() || width <= 0.0f) return;
    const std::string fits = detail::FitText(canvas, font, px, what, width);
    canvas.DrawTextBaseline(font, px, Vec2(x - canvas.MeasureText(font, px, fits) * align, y), color, fits);
  };
  // What is being played: the map, and under it the event and the game.
  float y = area.y + 46.0f * s;
  text(theme.fontBold, 52.0f * s, left, y, 0.0f, race.map, theme.textPrimary, area.w);
  y += 42.0f * s;
  std::string what = race.event;
  if (!race.game.empty()) what += (what.empty() ? "" : "  \xC2\xB7  ") + race.game;
  text(theme.fontSemiBold, 28.0f * s, left, y, 0.0f, what, theme.accent, area.w);
  std::string more;
  for (const std::string& m : race.more) more += (more.empty() ? "" : "  \xC2\xB7  ") + m;
  if (!more.empty()) {
    y += 34.0f * s;
    text(theme.fontRegular, 24.0f * s, left, y, 0.0f, more, theme.textDim, area.w);
  }
  if (race.riders.empty()) return y + 12.0f * s;

  // Everybody: place, name, whom they ride as, points, and their time or how far they have to go.
  y += 50.0f * s;
  const float headPx = 22.0f * s;
  const float inset = 18.0f * s, placeW = race.ranked ? 58.0f * s : 0.0f;
  const float resultX = right - inset, resultW = area.w * 0.2f, pointsX = race.ranked ? resultX - resultW : resultX, pointsW = area.w * 0.17f;
  const float nameX = left + inset + placeW, room = pointsX - pointsW - nameX, nameW = room * 0.58f, characterX = nameX + nameW + 16.0f * s, characterW = room - nameW - 28.0f * s;
  text(theme.fontRegular, headPx, nameX, y, 0.0f, "Rider", theme.textDim, nameW);
  text(theme.fontRegular, headPx, characterX, y, 0.0f, "Character", theme.textDim, characterW);
  const bool two = !race.pointsName2.empty();  // what it goes by is two numbers, a column for each
  const float eachW = two ? pointsW * 0.5f : pointsW;
  text(theme.fontRegular, headPx, pointsX - (pointsW - eachW), y, 1.0f, race.pointsName, theme.textDim, eachW);
  if (two) text(theme.fontRegular, headPx, pointsX, y, 1.0f, race.pointsName2, theme.textDim, eachW);
  if (race.ranked) text(theme.fontRegular, headPx, resultX, y, 1.0f, "Time", theme.textDim, resultW);
  y += 14.0f * s;
  // Everybody in a party fits. More than that ride only against computer riders.
  constexpr size_t kAlwaysAll = 16;
  size_t shown = race.riders.size(), mine = 0;
  if (shown > kAlwaysAll) shown = std::min(shown, std::max(kAlwaysAll, static_cast<size_t>(std::max(area.y + area.h - y, 0.0f) / (38.0f * s))));
  while (mine < race.riders.size() && !race.riders[mine].mine) ++mine;
  if (mine == race.riders.size()) mine = 0;
  const float rowH = std::clamp((area.y + area.h - y) / static_cast<float>(shown), 24.0f * s, 60.0f * s);
  const float px = std::min(rowH * 0.5f, 29.0f * s);
  for (const size_t i : RaceRows(race.riders.size(), mine, shown)) {
    const RaceInfo::Rider& r = race.riders[i];
    canvas.FillRect(Rect(left, y, area.w, rowH - 6.0f * s), r.mine ? theme.accent.WithAlpha(0.22f) : theme.Ink(0.07f), theme.Round(8.0f * s));
    const float base = y + (rowH - 6.0f * s) * 0.5f + canvas.Fonts().CapHeight(theme.fontSemiBold, px) * 0.5f;
    const Color color = r.gone ? theme.textDim : theme.textPrimary;
    if (race.ranked) text(theme.fontBold, px, left + inset, base, 0.0f, std::to_string(i + 1), r.mine ? theme.accent : theme.textDim, placeW);
    const detail::Connection connection = r.online ? detail::ConnectionOf(canvas, theme, r.signal, r.ping, px) : detail::Connection{};
    const std::string name = detail::FitText(canvas, theme.fontSemiBold, px, r.name, std::max(nameW - connection.width, 1.0f));
    text(theme.fontSemiBold, px, nameX, base, 0.0f, name, color, nameW);
    if (r.online) detail::DrawConnection(canvas, theme, connection, Vec2(nameX + canvas.MeasureText(theme.fontSemiBold, px, name), base), px);
    if (r.character != r.name) text(theme.fontRegular, px, characterX, base, 0.0f, r.character, theme.textDim, characterW);
    text(theme.fontSemiBold, px, pointsX - (pointsW - eachW), base, 1.0f, r.points, color, eachW);
    if (two) text(theme.fontSemiBold, px, pointsX, base, 1.0f, r.points2, color, eachW);
    if (race.ranked) text(theme.fontSemiBold, px, resultX, base, 1.0f, r.result, color, resultW);
    y += rowH;
  }
  return y;
}

}  // namespace ssx::launcher
