#include "ssx/launcher/vote_reveal.h"

#include "screen_common.h"
#include "ssx/launcher/event_lobby_screen.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <random>

namespace ssx::launcher {

namespace {

constexpr int kGoPast = 32;  // before the one that stays

VoteReveal::Item ItemOf(const PartyPick& pick, bool game, const LobbyContent& content, const std::vector<std::pair<std::string, std::string>>& logos) {
  VoteReveal::Item item{.pick = pick, .name = game ? pick.gameId : "?"};
  for (const LobbyGame& g : content.games) {
    if (game && g.id == pick.gameId) {
      const auto logo = std::find_if(logos.begin(), logos.end(), [&](const auto& l) { return l.first == g.id; });
      item.name = g.name, item.image = logo != logos.end() ? logo->second : std::string();
    }
    const LobbyMap* map = nullptr;
    for (const LobbyMap& m : g.maps) {
      if (!game && m.contentId == pick.courseId && (!map || m.event == pick.event)) map = &m;
    }
    if (map) item.name = map->name, item.detail = g.name, item.image = map->image;
  }
  return item;
}

VoteReveal::Reel ReelOf(const VoteResult::Count& count, bool game, PartyPick played, std::vector<PartyPick> any, u32 seed, const LobbyContent& content,
                        const std::vector<std::pair<std::string, std::string>>& logos) {
  // Of a pick only its game, or only its map.
  const auto only = [&](const PartyPick& p) { return game ? PartyPick{.gameId = p.gameId} : PartyPick{{}, p.courseId, p.event}; };
  const auto isAny = [&](const PartyPick& p) { return (game ? p.gameId : p.courseId) == kAnyPick || (game ? p.gameId : p.courseId) == kVotedPick; };
  VoteReveal::Reel reel{.title = game ? "GAME" : "MAP"};
  // A race can be held on a map that is listed for a slopestyle: it is known by what it is listed for.
  for (const PartyPick& p : any) if (p.courseId == played.courseId) played.event = p.event;
  for (const VoteResult::Choice& c : count.choices) if (c.pick.courseId == played.courseId) played.event = c.pick.event;
  std::vector<PartyPick> picks;
  const auto add = [&](const PartyPick& p) {
    if (!isAny(p) && std::find(picks.begin(), picks.end(), only(p)) == picks.end()) picks.push_back(only(p));
  };
  add(played);
  for (const VoteResult::Choice& c : count.choices) add(c.pick);
  // With one alone there would be nothing to turn.
  std::mt19937 rng(seed);
  if (picks.size() < 2 || std::any_of(count.choices.begin(), count.choices.end(), [&](const VoteResult::Choice& c) { return (game ? c.pick.gameId : c.pick.courseId) == kAnyPick; })) {
    std::shuffle(any.begin(), any.end(), rng);
    for (size_t i = 0; i < any.size() && picks.size() < static_cast<size_t>(kGoPast); ++i) add(any[i]);
  }
  std::shuffle(picks.begin(), picks.end(), rng);
  for (const PartyPick& p : picks) reel.items.push_back(ItemOf(p, game, content, logos));
  reel.won = static_cast<size_t>(std::find(picks.begin(), picks.end(), only(played)) - picks.begin());

  if (count.choices.empty()) {
    reel.why = "Nobody voted";
  } else {
    const VoteResult::Choice& won = count.choices[static_cast<size_t>(std::clamp(count.won, 0, static_cast<int>(count.choices.size()) - 1))];
    const VoteResult::Choice& top = *std::max_element(count.choices.begin(), count.choices.end(), [](const VoteResult::Choice& a, const VoteResult::Choice& b) { return a.votes < b.votes; });
    const bool clear = std::all_of(count.choices.begin(), count.choices.end(), [&](const VoteResult::Choice& c) { return &c == &top || c.votes < top.votes; });
    const std::string votes = std::format("{} vote{}", top.votes, top.votes == 1 ? "" : "s");
    if (!clear) reel.why = isAny(won.pick) ? "Drawn from all the votes: random" : "Drawn from all the votes";
    else if (!isAny(top.pick)) reel.why = votes;
    else if (&top != &won) reel.why = game ? "Drawn from the games voted for" : "Drawn from the maps voted for";
    else reel.why = votes + " for random";
  }
  return reel;
}

}  // namespace

void VoteReveal::Show(const VoteResult& vote, const LobbyContent& content, const std::vector<PartyPick>& anyGames, const std::vector<PartyPick>& anyMaps,
                      const std::vector<std::pair<std::string, std::string>>& logos) {
  time_ = 0.0f;
  heard_ = {};
  reels_.clear();
  if (!vote.held) return;
  reels_.push_back(ReelOf(vote.games, true, vote.played, anyGames, vote.seed, content, logos));
  reels_.push_back(ReelOf(vote.maps, false, vote.played, anyMaps, vote.seed + 1, content, logos));
}

float VoteReveal::At() const {
  const float left = 1.0f - std::min(time_ / kTurns, 1.0f);
  return static_cast<float>(kGoPast) * (1.0f - std::pow(left, 2.2f));  // slower and slower
}

void VoteReveal::Update(float dt) {
  if (!Shown()) return;
  const float before = At();
  const bool turned = Turning();
  time_ += turned ? std::clamp(dt, 0.0f, 0.05f) : dt;
  if (turned && !Turning()) heard_ = {Heard::What::Stops, 1.0f};
  else if (std::floor(At() + 0.5f) != std::floor(before + 0.5f)) heard_ = {Heard::What::Passes, At() / static_cast<float>(kGoPast)};
}

// A slot machine: a cabinet with lamps round it and a lever, and two drums behind its windows, on which the pictures go past.
void VoteReveal::Draw(const detail::ScreenFrame& f, const ui::Theme& theme) const {
  if (!Shown()) return;
  render::Canvas& c = f.canvas;
  constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
  constexpr float kTop = 90.0f, kHeight = 760.0f, kPad = 56.0f, kLever = 110.0f;
  constexpr float kWindowTop = kTop + 166.0f, kWindowHeight = 372.0f, kRadius = kWindowHeight * 0.5f;
  constexpr float kStep = kTurn / 10.0f;  // from one picture on a drum to the next
  const float s = f.s, wide = std::min(1180.0f, f.W - 120.0f - kLever), left = (f.W - wide - kLever) * 0.5f;
  const float windowWidth = (wide - kPad * 3) * 0.5f, line = kWindowTop + kRadius;
  const bool stopped = !Turning();
  const float lands = std::clamp((time_ - kTurns) / 0.25f, 0.0f, 1.0f);
  const bool flash = stopped && std::fmod(time_ - kTurns, 0.4f) < 0.2f;
  const Color lit = Color::Lerp(theme.accent, Color(1, 1, 1, 1), 0.55f);

  const auto text = [&](render::FontId font, float px, float middle, float baseline, float most, Color colour, const std::string& words) {
    float size = px * s;
    if (const float w = c.MeasureText(font, size, words); w > most * s) size *= most * s / w;
    c.DrawTextBaseline(font, size, Vec2(middle * s - c.MeasureText(font, size, words) * 0.5f, baseline * s), colour, words);
  };

  // The lever is pulled as the drums set off, and comes back up.
  const float pulled = time_ < 0.25f ? time_ / 0.25f : std::clamp(1.0f - (time_ - 0.35f) / 0.6f, 0.0f, 1.0f);
  const float angle = -1.15f + 1.9f * pulled * pulled * (3.0f - 2.0f * pulled);
  const Vec2 pivot(left + wide + 14.0f, line), knob = pivot + Vec2(std::cos(angle) * 74.0f, std::sin(angle) * 190.0f);
  c.FillRect(f.R(left + wide - 10, line - 54, 38, 108), theme.panel, theme.Round(10 * s));
  c.StrokeRect(f.R(left + wide - 10, line - 54, 38, 108), theme.Ink(0.35f), 3 * s, theme.Round(10 * s));
  c.DrawLine(pivot * s, knob * s, 16 * s, theme.Ink(0.65f));
  c.FillCircle(knob * s, 30 * s, theme.accent);
  c.FillCircle((knob - Vec2(9, 9)) * s, 8 * s, lit);

  // The cabinet, with lamps on its frame that run round while it turns and flash together at the end.
  const Rect cabinet = f.R(left, kTop, wide, kHeight);
  c.FillRect(Rect(cabinet.x - 4 * s, cabinet.y + 8 * s, cabinet.w + 8 * s, cabinet.h + 8 * s), Color(0, 0, 0, 0.35f), 40 * s);
  c.FillRect(cabinet, theme.panel.WithAlpha(1.0f), 34 * s);
  c.StrokeRect(cabinet, theme.accent, 6 * s, 34 * s);
  c.StrokeRect(f.R(left + 32, kTop + 32, wide - 64, kHeight - 64), theme.Ink(0.22f), 2 * s, 16 * s);
  const int across = static_cast<int>(wide / 62.0f), down = static_cast<int>(kHeight / 62.0f), lamps = 2 * (across + down);
  for (int i = 0; i < lamps; ++i) {
    const float inset = 18.0f, w = wide - inset * 2, h = kHeight - inset * 2;
    const int side = i < across ? 0 : i < across + down ? 1 : i < across * 2 + down ? 2 : 3;
    const float along = side == 0   ? static_cast<float>(i) / static_cast<float>(across)
                        : side == 1 ? static_cast<float>(i - across) / static_cast<float>(down)
                        : side == 2 ? static_cast<float>(i - across - down) / static_cast<float>(across)
                                    : static_cast<float>(i - across * 2 - down) / static_cast<float>(down);
    Vec2 at = side == 0 ? Vec2(along * w, 0) : side == 1 ? Vec2(w, along * h) : side == 2 ? Vec2(w - along * w, h) : Vec2(0, h - along * h);
    if ((i == 0) || along == 0.0f) at = at + Vec2(at.x > w * 0.5f ? -6.0f : 6.0f, at.y > h * 0.5f ? -6.0f : 6.0f);  // into the round corner
    const bool on = stopped ? flash : (i - static_cast<int>(time_ * 12.0f) % 3 + 3) % 3 == 0;
    const Vec2 place = (Vec2(left + inset, kTop + inset) + at) * s;
    if (on) c.FillCircle(place, 11 * s, theme.accent.WithAlpha(0.35f));
    c.FillCircle(place, 6.5f * s, on ? lit : theme.Ink(0.22f));
  }
  text(theme.fontBold, 52, left + wide * 0.5f, kTop + 92, wide - 120, theme.accent, "NEXT EVENT");

  for (size_t r = 0; r < reels_.size(); ++r) {
    const Reel& reel = reels_[r];
    const float x = left + kPad + static_cast<float>(r) * (windowWidth + kPad), middle = x + windowWidth * 0.5f;
    const int count = static_cast<int>(reel.items.size());
    if (count == 0) continue;
    // The picture with number kGoPast is the one that stays.
    const float at = At();
    const auto item = [&](int number) -> const Item& { return reel.items[static_cast<size_t>(((static_cast<int>(reel.won) + number - kGoPast) % count + count) % count)]; };
    text(theme.fontBold, 28, middle, kWindowTop - 18, windowWidth, theme.textDim, reel.title);

    const Rect window = f.R(x, kWindowTop, windowWidth, kWindowHeight);
    c.FillRect(window, Color::Lerp(theme.panel, theme.ink, 0.10f).WithAlpha(1.0f));
    c.PushClip(window);
    for (int number = static_cast<int>(std::floor(at)) - 2; number <= static_cast<int>(std::floor(at)) + 3; ++number) {
      const float turned = (at - static_cast<float>(number)) * kStep;  // from the front of the drum
      const float low = turned - kStep * 0.5f, high = turned + kStep * 0.5f;
      if (low >= kTurn / 4 || high <= -kTurn / 4) continue;
      const float y0 = line + kRadius * std::sin(std::max(low, -kTurn / 4)), y1 = line + kRadius * std::sin(std::min(high, kTurn / 4));
      c.FillRect(f.R(x, y1 - 1.5f, windowWidth, 3), theme.Ink(0.16f));
      // Seen from the side, a picture gets lower.
      const Item& i = item(number);
      const float roomW = std::min(windowWidth * 0.62f, 300.0f), roomH = kRadius * 2.0f * std::sin(kStep * 0.5f) * 0.86f, squeeze = std::max(0.0f, (y1 - y0) / (kRadius * 2.0f * std::sin(kStep * 0.5f)));
      const Color tint(1, 1, 1, stopped && number != kGoPast ? 1.0f - 0.6f * lands : 1.0f);
      const float centre = (y0 + y1) * 0.5f;
      if (const render::CanvasImage* picture = i.image.empty() ? nullptr : c.LoadImageFile(i.image)) {
        const float scale = std::min(roomW / static_cast<float>(picture->width), roomH / static_cast<float>(picture->height));
        const float w = static_cast<float>(picture->width) * scale, h = static_cast<float>(picture->height) * scale * squeeze;
        c.DrawImage(*picture, f.R(middle - w * 0.5f, centre - h * 0.5f, w, h), tint);
      } else {
        text(theme.fontBold, 38 * squeeze + 1, middle, centre + 13 * squeeze, windowWidth - 40, theme.textPrimary.WithAlpha(tint.a), i.name);
      }
    }
    c.PopClip();
    // The drum is round: dark where it turns away.
    const Color dark(0, 0, 0, 0.62f), clear(0, 0, 0, 0);
    c.FillRectGradientV(f.R(x, kWindowTop, windowWidth, kWindowHeight * 0.34f), dark, clear);
    c.FillRectGradientV(f.R(x, kWindowTop + kWindowHeight * 0.66f, windowWidth, kWindowHeight * 0.34f), clear, dark);
    c.StrokeRect(window, theme.Ink(0.45f), 4 * s, 6 * s);
    // The line that counts, with a mark at each end.
    const float half = kRadius * std::sin(kStep * 0.5f);
    const Color mark = stopped ? (flash ? lit : theme.accent) : theme.accent.WithAlpha(0.55f);
    c.StrokeRect(f.R(x + 4, line - half, windowWidth - 8, half * 2), mark, (stopped ? 5.0f : 2.5f) * s, 6 * s);
    for (const float way : {1.0f, -1.0f}) {
      const float edge = way > 0 ? x - 6 : x + windowWidth + 6;
      const Vec2 corners[3] = {Vec2(edge, line - 18) * s, Vec2(edge + way * 28, line) * s, Vec2(edge, line + 18) * s};
      const Color colours[3] = {mark.WithAlpha(1), mark.WithAlpha(1), mark.WithAlpha(1)};
      c.FillTriangle(corners, colours);
    }

    const Item& now = item(static_cast<int>(std::lround(at)));
    const float under = kWindowTop + kWindowHeight;
    text(theme.fontBold, 46, middle, under + 64, windowWidth, theme.textPrimary.WithAlpha(stopped ? 1.0f : 0.6f), now.name);
    if (!now.detail.empty()) text(theme.fontSemiBold, 26, middle, under + 100, windowWidth, theme.textDim, now.detail);
    if (stopped) text(theme.fontSemiBold, 26, middle, under + 142, windowWidth, theme.accent.WithAlpha(lands), reel.why);
  }
}

}  // namespace ssx::launcher
