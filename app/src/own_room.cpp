#include "own_room.h"

#include "account_link.h"
#include "running.h"

#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/platform/http.h"
#include "ssx/platform/process.h"

#include <algorithm>
#include <cstdio>
#include <format>
#include <memory>
#include <mutex>
#include <sstream>
#include <thread>
#include <utility>
#include <vector>

namespace ssx::app {
namespace {

constexpr double kRetry = 10.0;  // seconds, when the server has no time

// Somebody started it in a console, so it speaks there and not in a window.
void Say(const std::string& line) {
  std::fputs((line + "\n").c_str(), stdout);
  std::fflush(stdout);
}
int Fail(const std::string& why) {
  Say("No room: " + why);
  return 1;
}

struct Answer {
  int status = 0;  // 0: no answer that makes sense
  JsonValue said;
  std::string Text(std::string_view name) const {
    const std::string* text = said.Text(name);
    return text ? *text : std::string();
  }
};

Answer Ask(const OwnRoom& own, const char* method, const std::string& path, std::string json, std::string whose) {
  Answer out;
  platform::HttpAnswer got;
  std::string error;
  if (!platform::HttpTalk({.method = method, .url = own.server + path, .json = std::move(json), .session = std::move(whose), .build = own.build},
                          {.most = 256 * 1024, .thisMachine = own.thisMachine}, got, error)) {
    log::Debug("The official server can't be reached: {}", error);
    return out;
  }
  if (ParseJson(got.body, out.said, error) && out.said.type == JsonValue::Type::Object) out.status = got.status;
  return out;
}

bool Plain(const std::string& text) {  // it becomes part of an address, or is said again
  return !text.empty() && text.size() <= 200 && std::all_of(text.begin(), text.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '_'; });
}

// What goes to and comes from the server while the room is open. Asking takes a while, so threads of their own do it, and nobody
// waits for them at the end.
struct Post {
  OwnRoom own;
  std::string party, token;
  std::mutex mutex;  // of what follows
  std::vector<std::string> orders;
  std::string about, told;
  bool over = false;
};

void FetchOrders(const std::shared_ptr<Post>& post) {
  for (u64 done = 0;;) {
    const Answer a = Ask(post->own, "POST", "/v1/parties/" + post->party + "/orders", std::format("{{\"done\":{}}}", done), post->token);
    const JsonValue* list = a.status == 200 ? a.said.Find("orders") : nullptr;
    {
      const std::lock_guard lock(post->mutex);
      if (post->over) return;
      for (const JsonValue& o : list ? list->items : std::vector<JsonValue>{}) {
        const JsonValue* n = o.Find("n");
        const std::string* line = o.Text("line");
        if (!n || n->type != JsonValue::Type::Number || !(n->number > static_cast<double>(done) && n->number < 1e9) || !line || line->size() > 400) continue;
        done = static_cast<u64>(n->number);
        if (post->orders.size() < 100) post->orders.push_back(*line);
      }
    }
    // The server holds its answer back until there is something, so it can be asked again at once.
    std::this_thread::sleep_for(std::chrono::duration<double>(list ? 0.2 : kRetry));
  }
}

void TellAbout(const std::shared_ptr<Post>& post) {
  for (;;) {
    std::string about;
    {
      const std::lock_guard lock(post->mutex);
      if (post->over) return;
      if (post->about != post->told) about = post->about;
    }
    bool good = true;
    if (!about.empty()) {
      good = Ask(post->own, "POST", "/v1/parties/" + post->party + "/about", about, post->token).status == 200;
      const std::lock_guard lock(post->mutex);
      if (good) post->told = std::move(about);
    }
    std::this_thread::sleep_for(std::chrono::duration<double>(good ? 1.0 : kRetry));
  }
}

}  // namespace

std::string OwnRoomName(const std::string& name) { return name + "'s room"; }

int RunOwnRoom(const OwnRoom& own, std::span<const std::string> args) {
  platform::WatchForStop();
  room::Setup setup;
  std::vector<std::string> rest(args.begin(), args.end());
  const bool listed = std::erase(rest, "--private") == 0;
  if (const std::string wrong = room::ReadSetup(rest, setup); !wrong.empty()) {
    return Fail(wrong + "\n  --room [--game ssx|tricky|ssx3] [--most 2 to 6] [--next vote|random|pick] [--private]");
  }
  if (setup.most > 6) return Fail("at most 6 can ride in a party on the server.");
  if (own.server.empty()) return Fail("this version of SSX Universe has no server.");
  const std::string session = KeptSession(own.session, own.server);
  if (session.empty()) return Fail("nobody is signed in here. Start SSX Universe, sign in under SSX Online, and try again.");
  const Answer me = Ask(own, "GET", "/v1/me", {}, session);
  if (me.status == 0) return Fail("the server can't be reached. Try again later.");
  if (me.status != 200) return Fail(ExplainServer(me.Text("error")));
  const std::string name = me.Text("name");
  if (name.empty()) return Fail(ExplainServer("no_name"));
  setup.name = OwnRoomName(name);

  const Answer made = Ask(own, "POST", "/v1/parties", std::format("{{\"compatibility\":{},\"most\":{},\"room\":true}}", online::kPartyVersion, setup.most), session);
  if (made.status != 200) return Fail(made.status == 0 ? "the server can't be reached. Try again later." : ExplainServer(made.Text("error")));
  const auto ticket = ReadRelayTicket(made.said.Find("relay"));
  const auto post = std::make_shared<Post>();
  post->own = own, post->party = made.Text("party"), post->token = made.Text("hostToken");
  const std::string code = launcher::SanitizeCode(made.Text("code"));
  if (!ticket || !Plain(post->party) || !Plain(post->token)) return Fail("the server's answer makes no sense.");
  std::string why;
  const std::unique_ptr<room::Room> room = room::Room::Open(*ticket, setup, why);
  if (!room) return Fail(why + ".");

  std::thread(FetchOrders, post).detach();
  std::thread(TellAbout, post).detach();
  Say(std::format("{} is open{}, code {}. Ctrl+C closes it.", setup.name, listed ? ", and on the list" : "", code));
  std::string shown;
  bool good = true;
  int ping = -1;  // ms
  while (!platform::StopAsked() && (good = room->Update())) {
    std::vector<std::string> orders;
    std::istringstream words(room->About());
    std::string course, event, race, game;
    words >> course >> event >> race >> game;
    const auto quoted = [](const std::string& w) { return JsonQuoted(w == "-" ? std::string() : w); };
    {
      const std::lock_guard lock(post->mutex);
      orders.swap(post->orders);
      if (const auto way = room->RoundTrip()) {
        if (const int now = static_cast<int>(*way * 100.0 + 0.5) * 10; ping < 0 || std::abs(now - ping) > 20) ping = now;  // not each time that it changes a little
      }
      if (room->Ready()) {
        post->about = std::format("{{\"listed\":{},\"open\":true,\"game\":{},\"course\":{},\"event\":{},\"most\":{},\"race\":{},\"computers\":0,\"modifiers\":false{}}}", listed, quoted(game),
                                  quoted(course), quoted(event), setup.most, race == "1", ping < 0 ? std::string() : std::format(",\"ping\":{}", ping));
      }
    }
    for (const std::string& line : orders) room->Order(line);
    if (std::string now = std::format("{} in it, {} {}{}", room->Players(), course, event, race == "1" ? ", racing" : ""); now != shown) Say(now), shown = std::move(now);
  }
  {
    const std::lock_guard lock(post->mutex);
    post->over = true;
  }
  if (!good) return Fail("it is over, " + room->Why() + ".");
  Say("Closed.");
  return 0;
}

}  // namespace ssx::app
