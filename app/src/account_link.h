#pragma once

#include "ssx/launcher/server_screen.h"
#include "ssx/platform/http.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::app {

// The player's account on SSX Online's official server (docs/adr/0012-sign-in-and-profiles.md): signing in through Discord's own
// page in the browser, their name and their profile. It works on a thread of its own and is asked for what to show every frame.
// The server is contacted only once the player presses Sign in, or looks at Online Play after having signed in earlier.
class AccountLink {
public:
  struct Setup {
    std::string server;         // its address, without a '/' at its end
    bool thisMachine = false;   // it may be on this machine, without https, and so may the page to sign in on (testing)
    std::string keepIn;         // the file that the session is kept in, protected; empty: only until the program ends
    std::string dataFolder;     // where the file with the player's data goes
    double patience = 300.0;    // seconds to sign in within
    std::function<bool(const platform::HttpAsk&, const platform::HttpRules&, platform::HttpAnswer&, std::string&)> talk = platform::HttpTalk;
  };
  // Something to tell the player.
  struct Said {
    std::string title;
    std::vector<std::string> lines;
    std::string folder;  // to show them; empty: none
  };

  explicit AccountLink(Setup setup);
  ~AccountLink();
  AccountLink(const AccountLink&) = delete;
  AccountLink& operator=(const AccountLink&) = delete;

  void Look();  // the player opened Online Play
  void Do(const launcher::ServerResult& what);
  launcher::ServerView View() const;
  std::optional<Said> TakeSaid();
  std::string TakeLink();  // a page to open in the browser now; empty: none

private:
  struct Shared;
  std::shared_ptr<Shared> shared_;  // the thread has it too: it may outlive this while the server keeps it waiting
};

// The page to sign in on, for a server that says where that is. Empty unless it is Discord's own, or, with `thisMachine`,
// one on this machine.
std::string SignInLink(std::string_view authorize, std::string_view client, std::string_view state, std::string_view verifier, int port, bool thisMachine);

// What the browser brought back, from what stands behind the '?'. Nothing if it isn't an answer to `state`.
struct SignInAnswer {
  std::string code;  // empty: the player, or Discord, said no
};
std::optional<SignInAnswer> ReadSignInAnswer(std::string_view query, std::string_view state);

}  // namespace ssx::app
