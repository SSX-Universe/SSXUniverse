#include "own_room.h"

#include "account_link.h"
#include "running.h"

#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/net/room_list.h"
#include "ssx/platform/http.h"
#include "ssx/platform/process.h"
#include "ssx/platform/time.h"

#include <algorithm>
#include <cstdio>
#include <format>
#include <memory>
#include <mutex>
#include <optional>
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
  std::optional<std::vector<net::DoorGuest>> guests;  // whom to let in, once the server has said something new
  std::vector<u64> left;                              // of them, who is gone
  bool reachable = false;                             // from the internet, as the server has tried
  bool over = false, gone = false;                    // gone: the server doesn't have it any more
  bool offline = false;                               // as online play was switched off there
};

void FetchOrders(const std::shared_ptr<Post>& post) {
  u64 seen = 0;
  for (u64 done = 0;;) {
    std::string left;
    {
      const std::lock_guard lock(post->mutex);
      for (const u64 c : post->left) left += std::format("{}\"{:016x}\"", left.empty() ? "" : ",", c);
    }
    const Answer a = Ask(post->own, "POST", "/v1/parties/" + post->party + "/orders", std::format("{{\"done\":{},\"seen\":{},\"left\":[{}]}}", done, seen, left), post->token);
    const JsonValue* list = a.status == 200 ? a.said.Find("orders") : nullptr;
    {
      const std::lock_guard lock(post->mutex);
      if (post->over) return;
      if (a.Text("error") == "offline") return void(post->gone = post->offline = true);
      if (a.Text("error") == "not_host" || a.Text("error") == "no_party") return void(post->gone = true);
      if (const JsonValue* players = a.status == 200 ? a.said.Find("players") : nullptr) {
        std::vector<net::DoorGuest> guests;
        for (const JsonValue& p : players->items) {
          const std::optional<net::RelayTicket> t = ReadRelayTicket(&p, false);
          if (t && guests.size() < 256) guests.push_back({t->slot, t->connection, t->sendKey, t->receiveKey});
        }
        post->guests = std::move(guests);
      }
      if (const JsonValue* version = a.said.Find("version"); version && version->type == JsonValue::Type::Number && version->number >= 0.0 && version->number < 1e15) seen = static_cast<u64>(version->number);
      if (const JsonValue* reachable = a.said.Find("reachable")) post->reachable = reachable->type == JsonValue::Type::Bool && reachable->boolean;
      for (const JsonValue& o : list ? list->items : std::vector<JsonValue>{}) {
        const JsonValue* n = o.Find("n");
        const std::string* line = o.Text("line");
        if (!n || n->type != JsonValue::Type::Number || !(n->number > static_cast<double>(done) && n->number < 1e9) || !line || line->size() > 400) continue;
        done = static_cast<u64>(n->number);
        if (post->orders.size() < 100) post->orders.push_back(*line);
      }
    }
    // The server holds its answer back until there is something, so it can be asked again at once.
    std::this_thread::sleep_for(std::chrono::duration<double>(list ? 0.05 : 5.0));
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
    return Fail(wrong + "\n  --room [--game ssx|tricky|ssx3] [--most 2 to 6] [--next vote|random|pick, or --next-game and --next-map apart] [--event race|slopestyle|mirror-race|mirror-slopestyle|freeride] [--port 27020] [--private]");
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

  // First its port, which the server tries, and which the owner has to have opened to the internet.
  std::string why;
  const std::unique_ptr<room::Room> room = room::Room::OpenHere(setup.port, own.thisMachine, setup, why);
  if (!room) return Fail(why + ".");
  std::string local;  // where those at home reach it
  if (const auto at = platform::LocalNetworkAddress(setup.port); at && !own.thisMachine && at->ip >> 24 != 127 && net::OnThisNetwork(at->ip)) {
    local = std::format(",\"local\":\"{}.{}.{}.{}\"", at->ip >> 24, at->ip >> 16 & 255, at->ip >> 8 & 255, at->ip & 255);
  }
  const Answer made = Ask(own, "POST", "/v1/parties", std::format("{{\"compatibility\":{},\"most\":{},\"room\":true,\"port\":{}{}}}", online::kPartyVersion, setup.most, setup.port, local), session);
  if (made.status != 200) return Fail(made.status == 0 ? "the server can't be reached. Try again later." : ExplainServer(made.Text("error")));
  const auto post = std::make_shared<Post>();
  post->own = own, post->party = made.Text("party"), post->token = made.Text("hostToken");
  const std::string code = launcher::SanitizeCode(made.Text("code"));
  if (!Plain(post->party) || !Plain(post->token)) return Fail("the server's answer makes no sense.");
  std::thread(FetchOrders, post).detach();
  std::thread(TellAbout, post).detach();
  Say(std::format("{} is open at UDP port {}, code {}. Ctrl+C closes it.", setup.name, setup.port, code));
  Say("Players come straight to this PC, and see its address on the internet.");
  const double opened = room::Now();
  bool warned = false, wasReachable = false;
  std::string shown;
  bool good = true, offline = false;
  while (!platform::StopAsked() && (good = room->Update())) {
    std::vector<std::string> orders;
    std::istringstream words(room->About());
    std::string course, event, race, game;
    words >> course >> event >> race >> game;
    const auto quoted = [](const std::string& w) { return JsonQuoted(w == "-" ? std::string() : w); };
    {
      const std::lock_guard lock(post->mutex);
      orders.swap(post->orders);
      if (post->gone) {
        good = false, offline = post->offline;
        break;
      }
      if (post->guests) room->SetGuests(*std::exchange(post->guests, std::nullopt));
      post->left = room->Left();
      if (post->reachable && !wasReachable) wasReachable = true, Say(listed ? "It can be reached from the internet, and is on the list." : "It can be reached from the internet.");
      else if (!post->reachable && !warned && room::Now() - opened > 12.0) warned = true, Say(std::format("The server can't reach it yet: UDP port {} has to be forwarded to this PC in the router, and let through its firewall. Until then only those on this network can join, by the code.", setup.port));
      if (room->Ready()) {
        const room::Keeper::Listing how = room->HowListed();
        post->about = std::format("{{\"listed\":{},\"open\":{},\"game\":{},\"course\":{},\"event\":{},\"most\":{},\"race\":{},\"computers\":0,\"modifiers\":false}}", how.listed == online::Listed::Unknown ? listed : how.listed == online::Listed::Yes, how.open, quoted(game),
                                  quoted(course), quoted(event), how.most, race == "1");
      }
    }
    for (const std::string& line : orders) room->Order(line);
    if (std::string now = std::format("{} in it, {} {}{}", room->Players(), course, event, race == "1" ? ", racing" : ""); now != shown) Say(now), shown = std::move(now);
  }
  {
    const std::lock_guard lock(post->mutex);
    post->over = true;
  }
  if (!good) return Fail(offline ? "the official server went offline. Start it again later." : room->Why().empty() ? "the server has ended it." : "it is over, " + room->Why() + ".");
  Say("Closed.");
  return 0;
}

namespace {

constexpr const char* kNobody = "Nobody is signed in here. Start SSX Universe, sign in under SSX Online, and try again.";

// What came of one line for the server's admins.
struct AdminSaid {
  std::vector<std::string> lines;
  std::string confirm, token;  // it asks whether it is meant; with the token it is done
  bool done = false;
};
AdminSaid AskAdmin(const OwnRoom& own, const std::string& session, const std::string& line, const std::string& token) {
  AdminSaid out;
  // Names in what the server says are players', so nothing in it may move the cursor or the like.
  const auto say = [&](const std::string& text) {
    std::string clean;
    for (const char c : text) clean += static_cast<unsigned char>(c) < 0x20 || c == 0x7F ? ' ' : c;
    out.lines.push_back(std::move(clean));
  };
  const Answer a = Ask(own, "POST", "/v1/admin", std::format("{{\"line\":{}{}}}", JsonQuoted(line), token.empty() ? std::string() : ",\"confirmed\":" + JsonQuoted(token)), session);
  if (a.status == 0) return say("The server can't be reached. Try again later."), out;
  if (a.status != 200) return say(a.Text("message").empty() ? ExplainServer(a.Text("error")) : a.Text("message")), out;
  const JsonValue* const lines = a.said.Find("lines");
  for (const JsonValue& l : lines ? lines->items : std::vector<JsonValue>{}) {
    if (l.type == JsonValue::Type::String) say(l.text);
  }
  if (token.empty()) out.token = a.Text("token");
  if (!out.token.empty()) say(a.Text("confirm")), out.confirm = std::move(out.lines.back()), out.lines.pop_back();
  const JsonValue* const failed = a.said.Find("failed");
  out.done = out.token.empty() && !(failed && failed->type == JsonValue::Type::Bool && failed->boolean);
  return out;
}

}  // namespace

int RunAdmin(const OwnRoom& own, const std::string& only, bool yes) {
  if (only.empty()) platform::OpenConsoleToAsk();
  if (own.server.empty()) return Say("This version of SSX Universe has no server."), 1;
  const std::string session = KeptSession(own.session, own.server);
  // One line there and what comes back. False if nothing was done.
  const auto send = [&](const std::string& line) {
    AdminSaid said = AskAdmin(own, session, line, {});
    for (const std::string& l : said.lines) Say(l);
    if (said.token.empty()) return said.done;
    Say(said.confirm);
    if (!yes) {
      if (!only.empty()) return Say("Nothing was done. Add --yes to do it."), false;
      std::fputs("y/N: ", stdout), std::fflush(stdout);
      std::string answer;
      if (!platform::ReadConsoleLine(answer) || (answer != "y" && answer != "Y" && answer != "yes")) return Say("Nothing was done."), false;
    }
    said = AskAdmin(own, session, line, said.token);
    for (const std::string& l : said.lines) Say(l);
    return said.done;
  };
  if (!only.empty()) return session.empty() ? (Say(kNobody), 1) : send(only) ? 0 : 1;
  Say(session.empty() ? kNobody : "Commands for the server's admins. \"help\" lists them, \"quit\" ends.");
  for (std::string line;;) {
    std::fputs("> ", stdout), std::fflush(stdout);
    if (!platform::ReadConsoleLine(line) || line == "quit" || line == "exit") return 0;
    if (!line.empty() && !session.empty()) send(line);
  }
}

struct AdminConsole::Shared {
  OwnRoom own;
  Say say;
  std::mutex mutex;  // of what follows, and held while something is said
  bool over = false, busy = false;
  std::string asked, token;  // the line that waits for a yes
  double until = 0.0;
};

AdminConsole::AdminConsole(OwnRoom own, Say say) : shared_(std::make_shared<Shared>()) { shared_->own = std::move(own), shared_->say = std::move(say); }
AdminConsole::~AdminConsole() {
  const std::lock_guard lock(shared_->mutex);
  shared_->over = true;
}

void AdminConsole::Run(const std::string& typed) {
  constexpr double kToSayYes = 30.0;  // seconds
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  if (s.own.server.empty()) return s.say("This version of SSX Universe has no server.", true);
  if (s.busy) return s.say("Wait for the server's answer to the last one.", true);
  std::string line = typed, token;
  const std::string asked = std::exchange(s.asked, {}), given = std::exchange(s.token, {});
  if (line == "yes") {
    if (asked.empty() || platform::NowSeconds() > s.until) return s.say("There is nothing to say yes to. Nothing was done.", true);
    line = asked, token = given;
  }
  if (line.empty()) line = "help";
  s.busy = true;
  std::thread([shared = shared_, line = std::move(line), token = std::move(token)] {
    const std::string session = KeptSession(shared->own.session, shared->own.server);
    AdminSaid said;
    if (session.empty()) said.lines.push_back(ExplainServer("sign_in"));
    else said = AskAdmin(shared->own, session, line, token);
    const std::lock_guard held(shared->mutex);
    shared->busy = false;
    if (shared->over) return;
    for (const std::string& l : said.lines) shared->say(l, !said.done && said.token.empty());
    if (said.token.empty()) return;
    shared->say(said.confirm, false);
    shared->say("\"admin yes\" does it, within 30 seconds.", false);
    shared->asked = line, shared->token = said.token, shared->until = platform::NowSeconds() + kToSayYes;
  }).detach();
}

}  // namespace ssx::app
