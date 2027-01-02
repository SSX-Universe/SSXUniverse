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

constexpr int kGoPast = 20;  // before the one that stays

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
  const auto anyOf = [&](const PartyPick& p) { return !game && p.courseId.ends_with("/*"); };  // any map of one game
  const auto isAny = [&](const PartyPick& p) { return (game ? p.gameId : p.courseId) == kAnyPick || anyOf(p); };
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
  if (picks.size() < 2 || std::any_of(count.choices.begin(), count.choices.end(), [&](const VoteResult::Choice& c) { return isAny(c.pick); })) {
    const auto voted = [&](const auto& what) { return std::any_of(count.choices.begin(), count.choices.end(), [&](const VoteResult::Choice& c) { return what(c.pick); }); };
    if (voted(anyOf) && !voted([&](const PartyPick& p) { return isAny(p) && !anyOf(p); })) {  // then only maps of those games go by
      std::erase_if(any, [&](const PartyPick& p) { return !voted([&](const PartyPick& v) { return anyOf(v) && p.courseId.starts_with(v.courseId.substr(0, v.courseId.size() - 1)); }); });
    }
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
    const bool clear = std::all_of(count.choices.begin(), count.choices.end(), [&](const VoteResult::Choice& c) { return &c == &won || c.votes < won.votes; });
    const bool lot = count.choices.size() > 1 && (count.drawn || !clear);
    reel.why = (lot ? std::string("Drawn from all the votes") : std::format("{} vote{}", won.votes, won.votes == 1 ? "" : "s")) + (isAny(won.pick) ? lot ? ": random" : " for random" : "");
  }
  return reel;
}

}  // namespace

void VoteReveal::Show(const VoteResult& vote, const LobbyContent& content, const std::vector<PartyPick>& anyGames, const std::vector<PartyPick>& anyMaps,
                      const std::vector<std::pair<std::string, std::string>>& logos) {
  time_ = 0.0f;
  heard_ = {};
  reels_.clear();
  event_ = vote.event;
  if (vote.games.held) reels_.push_back(ReelOf(vote.games, true, vote.played, anyGames, vote.seed, content, logos));
  if (vote.maps.held) reels_.push_back(ReelOf(vote.maps, false, vote.played, anyMaps, vote.seed + 1, content, logos));
}

float VoteReveal::At(size_t reel) const {
  const float left = 1.0f - std::clamp(Since(reel) / kEach, 0.0f, 1.0f);
  return static_cast<float>(kGoPast) * (1.0f - std::pow(left, 2.2f));  // slower and slower
}

void VoteReveal::Update(float dt) {
  if (!Shown()) return;
  if (!Turning()) {
    time_ += dt;
    return;
  }
  const size_t reel = std::min(static_cast<size_t>(time_ / kEach), reels_.size() - 1);  // the one that turns
  const float before = At(reel);
  time_ += std::clamp(dt, 0.0f, 0.05f);
  if (Since(reel) >= kEach) heard_ = {Heard::What::Stops, 1.0f};
  else if (std::floor(At(reel) + 0.5f) != std::floor(before + 0.5f)) heard_ = {Heard::What::Passes, At(reel) / static_cast<float>(kGoPast)};
}

// Two wheels side by side, or one in the middle, on which the pictures go past: the one in front counts, with some of those above and below it.
void VoteReveal::Draw(const detail::ScreenFrame& f, const ui::Theme& theme) const {
  if (!Shown()) return;
  render::Canvas& c = f.canvas;
  constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
  constexpr float kGap = 64.0f, kWindowTop = 220.0f, kWindowHeight = 372.0f, kRadius = kWindowHeight * 0.5f;
  constexpr float kStep = kTurn / 10.0f;  // from one picture on a drum to the next
  const float s = f.s, wide = std::min(1180.0f, f.W - 160.0f), left = (f.W - wide) * 0.5f;
  const float windowWidth = (wide - kGap) * 0.5f, line = kWindowTop + kRadius;

  const auto text = [&](render::FontId font, float px, float middle, float baseline, float most, Color colour, const std::string& words) {
    float size = px * s;
    if (const float w = c.MeasureText(font, size, words); w > most * s) size *= most * s / w;
    c.DrawTextBaseline(font, size, Vec2(middle * s - c.MeasureText(font, size, words) * 0.5f, baseline * s), colour, words);
  };

  for (size_t r = 0; r < reels_.size(); ++r) {
    const Reel& reel = reels_[r];
    const float x = reels_.size() == 1 ? (f.W - windowWidth) * 0.5f : left + static_cast<float>(r) * (windowWidth + kGap), middle = x + windowWidth * 0.5f;
    const int count = static_cast<int>(reel.items.size());
    if (count == 0) continue;
    const bool stopped = Since(r) >= kEach, waits = Since(r) < 0.0f;
    const float lands = std::clamp((Since(r) - kEach) / 0.25f, 0.0f, 1.0f);
    // The picture with number kGoPast is the one that stays.
    const float at = At(r);
    const auto item = [&](int number) -> const Item& { return reel.items[static_cast<size_t>(((static_cast<int>(reel.won) + number - kGoPast) % count + count) % count)]; };
    text(theme.fontBold, 34, middle, kWindowTop - 28, windowWidth, theme.textDim, reel.title);
    const float turnsYet = std::clamp(Since(r) / 0.25f, 0.0f, 1.0f);  // its pictures come up as it begins, as the one that stays may be in front already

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
      const Color tint(1, 1, 1, stopped && number != kGoPast ? 1.0f - 0.6f * lands : r == 0 ? 1.0f : turnsYet);
      const float centre = (y0 + y1) * 0.5f;
      if (const render::CanvasImage* picture = i.image.empty() ? nullptr : c.LoadImageFile(i.image)) {
        const float scale = std::min(roomW / static_cast<float>(picture->width), roomH / static_cast<float>(picture->height));
        const float w = static_cast<float>(picture->width) * scale, h = static_cast<float>(picture->height) * scale * squeeze;
        c.DrawImage(*picture, f.R(middle - w * 0.5f, centre - h * 0.5f, w, h), tint);
      } else {
        if (tint.a > 0.0f) text(theme.fontBold, 38 * squeeze + 1, middle, centre + 13 * squeeze, windowWidth - 40, theme.textPrimary.WithAlpha(tint.a), i.name);
      }
    }
    c.PopClip();
    // The drum is round: dark where it turns away.
    const Color dark(0, 0, 0, 0.62f), clear(0, 0, 0, 0);
    c.FillRectGradientV(f.R(x, kWindowTop, windowWidth, kWindowHeight * 0.34f), dark, clear);
    c.FillRectGradientV(f.R(x, kWindowTop + kWindowHeight * 0.66f, windowWidth, kWindowHeight * 0.34f), clear, dark);
    c.StrokeRect(window, theme.Ink(0.18f), 2 * s);
    // The one that counts.
    const float half = kRadius * std::sin(kStep * 0.5f);
    c.StrokeRect(f.R(x, line - half, windowWidth, half * 2), stopped ? theme.accent.WithAlpha(0.4f + 0.6f * lands) : theme.Ink(0.35f), (stopped ? 5.0f : 2.0f) * s);

    if (waits) continue;  // nothing is said of it yet
    const Item& now = item(static_cast<int>(std::lround(at)));
    const float under = kWindowTop + kWindowHeight;
    text(theme.fontBold, 46, middle, under + 64, windowWidth, theme.textPrimary.WithAlpha(stopped ? 1.0f : 0.6f), now.name);
    if (!now.detail.empty()) text(theme.fontSemiBold, 26, middle, under + 100, windowWidth, theme.textDim, now.detail);
    if (stopped) text(theme.fontSemiBold, 26, middle, under + 142, windowWidth, theme.textPrimary.WithAlpha(lands), reel.why);
  }
  // Nobody votes on it, so it is there from the start.
  const float under = kWindowTop + kWindowHeight, middle = f.W * 0.5f;
  text(theme.fontBold, 34, middle, under + 214, wide, theme.textDim, "EVENT");
  text(theme.fontBold, 46, middle, under + 264, wide, theme.textPrimary, EventTypeName(event_));
}

}  // namespace ssx::launcher
