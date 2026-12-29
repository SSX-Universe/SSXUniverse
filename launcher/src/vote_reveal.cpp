#include "ssx/launcher/vote_reveal.h"

#include "screen_common.h"
#include "ssx/launcher/event_lobby_screen.h"

#include <algorithm>
#include <cmath>
#include <format>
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
  const auto isAny = [&](const PartyPick& p) { return (game ? p.gameId : p.courseId) == kAnyPick; };
  VoteReveal::Reel reel{.title = game ? "GAME" : "MAP", .turns = !count.choices.empty()};
  // A race can be held on a map that is listed for a slopestyle: it is known by what it is listed for.
  for (const PartyPick& p : any) if (p.courseId == played.courseId) played.event = p.event;
  for (const VoteResult::Choice& c : count.choices) if (c.pick.courseId == played.courseId) played.event = c.pick.event;
  std::vector<PartyPick> picks;
  const auto add = [&](const PartyPick& p) {
    if (!isAny(p) && std::find(picks.begin(), picks.end(), only(p)) == picks.end()) picks.push_back(only(p));
  };
  add(played);
  if (reel.turns) {
    for (const VoteResult::Choice& c : count.choices) add(c.pick);
    // With one alone there would be nothing to turn.
    std::mt19937 rng(seed);
    if (picks.size() < 2 || std::any_of(count.choices.begin(), count.choices.end(), [&](const VoteResult::Choice& c) { return isAny(c.pick); })) {
      std::shuffle(any.begin(), any.end(), rng);
      for (size_t i = 0; i < any.size() && picks.size() < static_cast<size_t>(kGoPast); ++i) add(any[i]);
    }
    std::shuffle(picks.begin(), picks.end(), rng);
  }
  for (const PartyPick& p : picks) reel.items.push_back(ItemOf(p, game, content, logos));
  reel.won = static_cast<size_t>(std::find(picks.begin(), picks.end(), only(played)) - picks.begin());

  if (!reel.turns) {
    reel.why = "Nobody voted";
  } else {
    const VoteResult::Choice& won = count.choices[static_cast<size_t>(std::clamp(count.won, 0, static_cast<int>(count.choices.size()) - 1))];
    const bool clear = std::all_of(count.choices.begin(), count.choices.end(), [&](const VoteResult::Choice& c) { return &c == &won || c.votes < won.votes; });
    const std::string votes = std::format("{} vote{}", won.votes, won.votes == 1 ? "" : "s");
    reel.why = clear ? (isAny(won.pick) ? votes + " for random" : votes) : isAny(won.pick) ? "Drawn from all the votes: random" : "Drawn from all the votes";
  }
  return reel;
}

}  // namespace

void VoteReveal::Show(const VoteResult& vote, const LobbyContent& content, const std::vector<PartyPick>& anyGames, const std::vector<PartyPick>& anyMaps,
                      const std::vector<std::pair<std::string, std::string>>& logos) {
  time_ = 0.0f;
  heard_ = {};
  reels_.clear();
  if (vote.Empty()) return;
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
  if (std::none_of(reels_.begin(), reels_.end(), [](const Reel& r) { return r.turns; })) return;
  if (turned && !Turning()) heard_ = {Heard::What::Stops, 1.0f};
  else if (std::floor(At() + 0.5f) != std::floor(before + 0.5f)) heard_ = {Heard::What::Passes, At() / static_cast<float>(kGoPast)};
}

void VoteReveal::Draw(const detail::ScreenFrame& f, const ui::Theme& theme) const {
  render::Canvas& c = f.canvas;
  const float s = f.s, gap = 64.0f, side = 80.0f;
  const float w = std::min(720.0f, (f.W - side * 2 - gap) * 0.5f), h = w * 0.625f, top = 220.0f;
  const float left = (f.W - w * 2 - gap) * 0.5f;
  const bool stopped = time_ >= kTurns;
  const float lands = std::clamp((time_ - kTurns) / 0.25f, 0.0f, 1.0f);

  const auto text = [&](render::FontId font, float px, float middle, float baseline, Color colour, const std::string& words) {
    float size = px * s;
    if (const float wide = c.MeasureText(font, size, words); wide > w * s) size *= w * s / wide;
    c.DrawTextBaseline(font, size, Vec2(middle * s - c.MeasureText(font, size, words) * 0.5f, baseline * s), colour, words);
  };
  for (size_t r = 0; r < reels_.size(); ++r) {
    const Reel& reel = reels_[r];
    const float x = left + static_cast<float>(r) * (w + gap), middle = x + w * 0.5f;
    const Rect box = f.R(x, top, w, h);
    const int count = static_cast<int>(reel.items.size());
    if (count == 0) continue;
    // The picture with number kGoPast is the one that stays.
    const float at = reel.turns ? At() : static_cast<float>(kGoPast);
    const auto item = [&](int number) -> const Item& { return reel.items[static_cast<size_t>(((static_cast<int>(reel.won) + number - kGoPast) % count + count) % count)]; };

    text(theme.fontBold, 34, middle, top - 28, theme.textDim, reel.title);
    c.FillRect(box, theme.panel, theme.Round(14 * s));
    c.PushClip(box);
    const int first = static_cast<int>(std::floor(at));
    for (int number = first; number <= first + 1; ++number) {
      const float off = (static_cast<float>(number) - at) * h;
      if (std::abs(off) >= h) continue;
      const Item& i = item(number);
      detail::DrawPicture(c, theme, s, f.R(x + 12, top + off + 12, w - 24, h - 24), i.name, i.image, 200 * s);
    }
    c.PopClip();
    const bool stays = stopped || !reel.turns;
    c.StrokeRect(box, stays && reel.turns ? theme.accent.WithAlpha(0.4f + 0.6f * lands) : theme.Ink(0.18f), (stays && reel.turns ? 5.0f : 2.0f) * s, theme.Round(14 * s));

    const Item& now = item(static_cast<int>(std::lround(at)));
    text(theme.fontBold, 52, middle, top + h + 66, theme.textPrimary.WithAlpha(stays ? 1.0f : 0.6f), now.name);
    if (!now.detail.empty()) text(theme.fontSemiBold, 28, middle, top + h + 106, theme.textDim, now.detail);
    if (stopped) text(theme.fontSemiBold, 28, middle, top + h + (reels_.back().items[reels_.back().won].detail.empty() ? 106.0f : 148.0f), theme.textPrimary.WithAlpha(lands), reel.why);
  }
}

}  // namespace ssx::launcher
