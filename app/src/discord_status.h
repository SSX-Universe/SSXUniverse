#pragma once

#include "ssx/platform/local_pipe.h"

#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace ssx::app {

// What Discord shows on the player's profile while they play. It is told to the Discord program on this machine, which it
// reaches through a pipe; nothing goes over the network from here, and without Discord nothing happens. Never tell it
// anybody else's name, nor how to get into a party but as Party::secret: everybody who sees the profile can read the rest.
// Friends can ask there to join this player's party, or join at once, and this player can join theirs.
class DiscordStatus {
public:
  struct Activity {
    // The party that others can join, if any.
    struct Party {
      std::string id;      // tells it from others; can be read, so it must not help anybody in
      std::string secret;  // what TakeJoin has on the machine of whoever is let in; Discord keeps it to itself until then
      int players = 1, most = 2;
      bool friends = false;  // they come in without asking
      bool operator==(const Party&) const = default;
    };
    std::string details, state;  // the first and the second line; empty: left out
    std::optional<Party> party = {};
    bool operator==(const Activity&) const = default;
  };
  struct Setup {
    std::string client;  // our application's id at Discord, whose name stands over the lines
    std::function<std::unique_ptr<platform::LocalPipe>(const std::string& name)> open = platform::OpenLocalPipe;
    double between = 4.0;  // seconds between two changes: Discord takes five in 20 seconds
    double again = 15.0;   // until it is looked for again
  };

  explicit DiscordStatus(Setup setup);
  ~DiscordStatus();  // Discord takes it off as the pipe closes

  // Can be called every frame. Nothing: shows nothing, and lets go of Discord. The time shown counts from when `details` changed.
  void Show(std::optional<Activity> activity);

  // The party that this player pressed Join on, or was let into, in Discord: its Party::secret, once. It comes from outside,
  // so check it.
  std::optional<std::string> TakeJoin();
  // Somebody who asks to join this player's party, each once.
  struct Asker {
    std::string id, name;
  };
  std::optional<Asker> TakeAsker();
  void Answer(const std::string& id, bool letIn);  // the asker's id

private:
  void Work();
  void Hear(std::string_view json);

  const Setup setup_;
  std::mutex mutex_;
  std::condition_variable wake_;
  std::optional<Activity> wanted_;
  std::optional<std::string> join_;
  std::deque<Asker> askers_;
  std::vector<std::pair<std::string, bool>> answers_;  // to be sent
  long long since_ = 0;  // seconds since 1970
  bool stop_ = false;
  std::thread thread_;  // from the first thing shown on
};

}  // namespace ssx::app
