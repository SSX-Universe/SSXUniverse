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
    bool held = false;   // there was a vote on it, whether anybody voted or not
    bool drawn = false;  // one of all the votes, not what most wanted
  };
  Count games, maps;
  PartyPick played;  // what it is going to be
  EventType event = EventType::Race;  // and as what it is held there
  u32 seed = 1;      // the order that things go past in
};

// Shows it while the race loads: a reel for the game and then, once that has stopped, one for the map, which stop on what is
// played. What isn't voted on has none. While they turn, a picture that took long doesn't make them jump.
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
  };

  // `anyGames`, `anyMaps`: what a vote for any of them could come to, which then go past. `logos`: pictures of games, by id.
  void Show(const VoteResult& vote, const LobbyContent& content, const std::vector<PartyPick>& anyGames, const std::vector<PartyPick>& anyMaps,
            const std::vector<std::pair<std::string, std::string>>& logos);
  void Clear() { reels_.clear(); }
  bool Shown() const { return !reels_.empty(); }
  // Not to the end yet: the race should wait for it.
  bool Turning() const { return Shown() && time_ < Turns(); }
  bool Running() const { return Shown() && time_ < Turns() + kStays; }
  void Update(float dt);
  // What is heard of the last Update, once: a picture went past, with how far on its reel is (0 to 1), or one stopped.
  struct Heard {
    enum class What { Nothing, Passes, Stops } what = What::Nothing;
    float at = 0.0f;
  };
  Heard TakeHeard() { return std::exchange(heard_, {}); }
  void Draw(const detail::ScreenFrame& f, const ui::Theme& theme) const;

  const std::vector<Reel>& Reels() const { return reels_; }

  // Seconds: how long each turns, and how long what came of it stays.
  static constexpr float kEach = 2.5f, kStays = 3.0f;

private:
  float Turns() const { return static_cast<float>(reels_.size()) * kEach; }  // all of them
  float Since(size_t reel) const { return time_ - static_cast<float>(reel) * kEach; }  // it began to turn
  float At(size_t reel) const;  // how many have gone past
  std::vector<Reel> reels_;
  EventType event_ = EventType::Race;
  float time_ = 0.0f;
  Heard heard_;
};

}  // namespace ssx::launcher
