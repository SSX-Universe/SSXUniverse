#pragma once

#include "ssx/platform/local_pipe.h"

#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace ssx::app {

// What Discord shows on the player's profile while they play. It is told to the Discord program on this machine, which it
// reaches through a pipe; nothing goes over the network from here, and without Discord nothing happens. Never tell it
// anybody else's name, or how to get into a party: everybody who sees the profile can read it.
class DiscordStatus {
public:
  struct Activity {
    std::string details, state;  // the first and the second line; empty: left out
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

private:
  void Work();

  const Setup setup_;
  std::mutex mutex_;
  std::condition_variable wake_;
  std::optional<Activity> wanted_;
  long long since_ = 0;  // seconds since 1970
  bool stop_ = false;
  std::thread thread_;  // from the first thing shown on
};

}  // namespace ssx::app
