#pragma once

#include "ssx/core/types.h"
#include "ssx/launcher/join_screen.h"
#include "ssx/ui/theme.h"

#include <string>
#include <utility>
#include <vector>

namespace ssx::launcher {

struct LobbyContent;

namespace detail {
struct ScreenFrame;
}

// What came of a party's vote on the next game and map, as the app tells it.
struct VoteResult {
  struct Choice {
    PartyPick pick;  // the game's id or the map's, or kAnyPick
    int votes = 0;
  };
  struct Count {
    std::vector<Choice> choices;  // those with votes; none: nobody voted on it
    int won = 0;
  };
  Count games, maps;
  PartyPick played;  // what it is going to be
  u32 seed = 1;      // the order that things go past in
  bool Empty() const { return games.choices.empty() && maps.choices.empty(); }
};

// Shows it while the race loads: two reels that turn at the same time, one for the game and one for the map, and stop on what is
// played. While they turn, a picture that took long doesn't make them jump.
class VoteReveal {
public:
  struct Item {
    PartyPick pick;
    std::string name, detail, image;
  };
  struct Reel {
    std::string title;
    std::vector<Item> items;  // those that go past, once each
    size_t won = 0;           // of them
    std::string why;          // said once it has stopped
    bool turns = false;       // without votes it only says what stays
  };

  // `anyGames`, `anyMaps`: what a vote for any of them could come to, which then go past. `logos`: pictures of games, by id.
  void Show(const VoteResult& vote, const LobbyContent& content, const std::vector<PartyPick>& anyGames, const std::vector<PartyPick>& anyMaps,
            const std::vector<std::pair<std::string, std::string>>& logos);
  void Clear() { reels_.clear(); }
  bool Shown() const { return !reels_.empty(); }
  // Not to the end yet: the race should wait for it.
  bool Turning() const { return Shown() && time_ < kTurns; }
  bool Running() const { return Shown() && time_ < kTurns + kStays; }
  void Update(float dt);
  // What is heard of the last Update, once: a picture went past, with how far on the reels are (0 to 1), or they stopped.
  struct Heard {
    enum class What { Nothing, Passes, Stops } what = What::Nothing;
    float at = 0.0f;
  };
  Heard TakeHeard() { return std::exchange(heard_, {}); }
  void Draw(const detail::ScreenFrame& f, const ui::Theme& theme) const;

  const std::vector<Reel>& Reels() const { return reels_; }

  static constexpr float kTurns = 4.0f, kStays = 3.0f;  // seconds

private:
  float At() const;  // how many have gone past
  std::vector<Reel> reels_;
  float time_ = 0.0f;
  Heard heard_;
};

}  // namespace ssx::launcher
