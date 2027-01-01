// Signing in to SSX Online's official server (docs/adr/0012-sign-in-and-profiles.md), with a made-up server and browser.
#include "test_framework.h"

#include "../app/src/account_link.h"
#include "../app/src/chat_reports.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/secret.h"

#include <chrono>
#include <filesystem>
#include <format>
#include <map>
#include <mutex>
#include <thread>

using namespace ssx;
using namespace ssx::app;
using launcher::ServerAccount;
using launcher::ServerAction;
using launcher::ServerView;

namespace {

constexpr const char* kAuthorize = "http://127.0.0.1:9/authorize";

struct MadeUpServer {
  std::mutex mutex;
  std::map<std::string, std::pair<int, std::string>> says;  // "GET /v1/me": status and body
  std::vector<platform::HttpAsk> asked;
  bool down = false;

  MadeUpServer() {
    says["GET /v1/signin"] = {200, std::format("{{\"client\":\"42\",\"authorize\":\"{}\"}}", kAuthorize)};
    says["POST /v1/signin"] = {200, R"({"session":"secret-session","account":"a1","name":"","suggested":"Mac"})"};
    says["GET /v1/me"] = {200, R"({"account":"a1","name":"","rider":"","board":"","since":"2026-12","places":[]})"};
    says["POST /v1/me"] = {200, R"({"account":"a1","name":"Mac","rider":"ssx3/rider/mac","hidden":true,"since":"2026-12","nameChange":"2999-01-28T10:00:00Z","places":[{"course":"c","event":"race","game":"g","place":3,"of":9,"time":61.5},{"event":"odd"}]})"};
    says["POST /v1/me/signout"] = says["DELETE /v1/me"] = {200, "{}"};
    says["GET /v1/me/data"] = {200, R"({"discord":"1"})"};
  }
  void Say(const std::string& to, int status, const std::string& body) {
    const std::lock_guard lock(mutex);
    says[to] = {status, body};
  }
  int Count(const std::string& what) {
    const std::lock_guard lock(mutex);
    return static_cast<int>(std::count_if(asked.begin(), asked.end(), [&](const auto& a) { return a.method + " " + a.url.substr(a.url.find("/v1")) == what; }));
  }
  bool Talk(const platform::HttpAsk& ask, platform::HttpAnswer& answer, std::string& error) {
    const std::lock_guard lock(mutex);
    asked.push_back(ask);
    if (down) return error = "down", false;
    const auto& [status, body] = says.at(ask.method + " " + ask.url.substr(ask.url.find("/v1")));
    answer = {status, body};
    return true;
  }
};

struct Scene {
  std::string folder = (std::filesystem::temp_directory_path() / std::format("ssx_account_{}", std::chrono::steady_clock::now().time_since_epoch().count())).string();
  MadeUpServer server;
  std::unique_ptr<AccountLink> link;

  Scene() { platform::CreateDirectories(folder), Start(); }
  ~Scene() { link.reset(), platform::RemovePath(folder); }
  std::string Kept() const { return platform::JoinPath(platform::JoinPath(folder, "new"), "account.dat"); }
  void Start(double patience = 20.0) {
    link.reset();
    link = std::make_unique<AccountLink>(AccountLink::Setup{.server = "http://127.0.0.1:1", .thisMachine = true, .keepIn = Kept(), .dataFolder = platform::JoinPath(folder, "Account"), .build = "abc123", .patience = patience,
                                                            .talk = [this](const auto& ask, const auto&, auto& answer, auto& error) { return server.Talk(ask, answer, error); }});
  }
  template <class Is>
  bool Until(Is is) {
    for (int i = 0; i < 1000; ++i) {
      if (is(link->View())) return true;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
  }
  bool Reaches(ServerAccount::State state) {
    return Until([&](const ServerView& v) { return v.account.state == state && !v.account.busy; });
  }
  // The address the browser is sent back to, up to its '?', and the state.
  std::pair<std::string, std::string> Press() {
    link->Do({.action = ServerAction::SignIn});
    std::string page;
    Until([&](const ServerView&) { return !(page = link->TakeLink()).empty(); });
    const auto part = [&](const std::string& name) { const size_t at = page.find(name + "=") + name.size() + 1; return page.substr(at, page.find('&', at) - at); };
    const std::string back = part("redirect_uri");  // http%3A%2F%2F127.0.0.1%3A<port>%2F
    const size_t port = back.rfind("%3A") + 3;
    return {"http://127.0.0.1:" + back.substr(port, back.find("%2F", port) - port) + "/", part("state")};
  }
  static bool Browse(const std::string& url) {
    std::string error, page;
    return platform::HttpGet(url, {.most = 4096, .thisMachine = true}, [&](const void* d, size_t n) { return page.append(static_cast<const char*>(d), n), true; }, error) && page.find("SSX Universe") != std::string::npos;
  }
  void SignIn() {
    const auto [back, state] = Press();
    Browse(back + "?code=abc&state=" + state);
  }
};

}  // namespace

SSX_TEST(OnlyDiscordsOwnPageIsOpenedToSignIn) {
  // The verifier and its challenge are the example of RFC 7636.
  const std::string link = SignInLink("https://discord.com/oauth2/authorize", "42", "s", "dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk", 5000, false);
  CHECK(link.starts_with("https://discord.com/oauth2/authorize?client_id=42&"));
  CHECK(link.find("code_challenge=E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM&") != std::string::npos);
  CHECK(link.find("redirect_uri=http%3A%2F%2F127.0.0.1%3A5000%2F&") != std::string::npos);
  for (const char* other : {"http://discord.com/oauth2/authorize", "https://discord.com.example.com/oauth2/authorize", "https://discord.com/oauth2/authorize?x=1", "file:///C:/x.exe", "http://127.0.0.1:80/a", ""})
    CHECK(SignInLink(other, "42", "s", "v", 5000, false).empty());
  CHECK(!SignInLink(kAuthorize, "42", "s", "v", 5000, true).empty());
  CHECK(SignInLink("http://127.0.0.1:80@example.com/", "42", "s", "v", 5000, true).empty());
}

SSX_TEST(OnlyTheRightAnswerSignsIn) {
  CHECK(!ReadSignInAnswer("code=abc", "s"));
  CHECK(!ReadSignInAnswer("code=abc&state=other", "s"));
  CHECK(!ReadSignInAnswer("state=s", "s"));
  CHECK(!ReadSignInAnswer("code=a%22b&state=s", "s"));
  CHECK(!ReadSignInAnswer("code=abc&state=", ""));
  CHECK(!ReadSignInAnswer("code=" + std::string(500, 'a') + "&state=s", "s"));
  CHECK_EQ(ReadSignInAnswer("state=s&code=abc", "s")->code, std::string("abc"));
  CHECK(ReadSignInAnswer("error=access_denied&state=s", "s")->code.empty());
}

SSX_TEST(SigningInTakesANameAndLasts) {
  if (!platform::Protect(std::vector<u8>{1})) return;  // not on this system yet
  Scene s;
  s.link->Look();
  CHECK(s.link->View().state == ServerView::State::Ready);
  CHECK(s.server.asked.empty());  // nobody is contacted before the player wants it

  const auto [back, state] = s.Press();
  CHECK(!Scene::Browse(back + "favicon.ico"));
  CHECK(!Scene::Browse(back + "?code=abc&state=wrong"));
  CHECK(s.link->View().account.state == ServerAccount::State::SigningIn);
  CHECK(Scene::Browse(back + "?code=abc&state=" + state));
  CHECK(s.Reaches(ServerAccount::State::NeedsName));
  CHECK_EQ(s.link->View().account.suggested, std::string("Mac"));

  s.server.Say("POST /v1/me", 409, R"({"error":"name_taken"})");
  s.link->Do({.action = ServerAction::SetName, .name = "Mac"});
  CHECK(s.Until([](const ServerView& v) { return !v.account.problem.empty(); }));
  CHECK(s.link->View().account.state == ServerAccount::State::NeedsName);
  s.server.says["POST /v1/me"] = MadeUpServer().says["POST /v1/me"];
  s.link->Do({.action = ServerAction::SetName, .name = "Mac"});
  CHECK(s.Reaches(ServerAccount::State::SignedIn));
  const ServerAccount me = s.link->View().account;
  CHECK_EQ(me.name, std::string("Mac"));
  CHECK_EQ(me.since, std::string("December 2026"));
  CHECK_EQ(me.nameFrom, std::string("28 January 2999"));
  CHECK(!me.shown);
  CHECK_EQ(me.runs.size(), size_t{1});

  // The session is on the disk, but not to be read there.
  std::vector<u8> kept;
  CHECK(platform::ReadFile(s.Kept(), kept));
  CHECK(std::string(kept.begin(), kept.end()).find("secret-session") == std::string::npos);
  s.server.Say("GET /v1/me", 200, R"({"name":"Mac"})");
  s.Start();
  s.link->Look();
  CHECK(s.Reaches(ServerAccount::State::SignedIn));
  CHECK_EQ(s.server.asked.back().session, std::string("secret-session"));

  s.link->Do({.action = ServerAction::SignOut});
  CHECK(s.link->View().account.state == ServerAccount::State::Guest);
  CHECK(!platform::PathExists(s.Kept()));
  s.link.reset();
  CHECK_EQ(s.server.Count("POST /v1/me/signout"), 1);  // the server hears of it though the program ended
}

SSX_TEST(SigningInCanGoWrong) {
  Scene s;
  const auto problem = [&] { return s.Until([](const ServerView& v) { return v.account.state == ServerAccount::State::Guest && !v.account.problem.empty(); }); };
  s.server.down = true;
  s.link->Do({.action = ServerAction::SignIn});
  CHECK(problem());
  s.server.down = false;
  s.server.Say("GET /v1/signin", 200, "<html>Welcome to our hotel</html>");
  s.link->Do({.action = ServerAction::SignIn});
  CHECK(problem());
  s.server.Say("GET /v1/signin", 200, R"({"client":"42","authorize":"https://example.com/"})");
  s.link->Do({.action = ServerAction::SignIn});
  CHECK(problem());
  CHECK(s.link->TakeLink().empty());
  s.server.says = MadeUpServer().says;

  auto [back, state] = s.Press();
  CHECK(Scene::Browse(back + "?error=access_denied&state=" + state));
  CHECK(problem());
  s.Press();
  s.link->Do({.action = ServerAction::CancelSignIn});
  CHECK(s.link->View().account.state == ServerAccount::State::Guest);
  s.server.Say("POST /v1/signin", 403, R"({"error":"banned","reason":"Cheating","until":"2027-02-01T00:00:00Z"})");
  s.SignIn();
  CHECK(s.Reaches(ServerAccount::State::Banned));
  CHECK_EQ(s.link->View().account.banUntil, std::string("1 February 2027"));
  s.Start(0.2);
  s.link->Do({.action = ServerAction::SignIn});
  CHECK(problem());  // nobody came back in time
}

SSX_TEST(AnEndedSessionIsForgotten) {
  if (!platform::Protect(std::vector<u8>{1})) return;
  Scene s;
  s.server.Say("GET /v1/me", 200, R"({"name":"Mac"})");
  s.SignIn();
  CHECK(s.Reaches(ServerAccount::State::SignedIn));
  s.server.down = true;  // which is no reason to sign anybody out
  s.link->Do({.action = ServerAction::Refresh});
  CHECK(s.Until([](const ServerView& v) { return v.state == ServerView::State::Unreachable; }));
  CHECK(platform::PathExists(s.Kept()));
  s.server.down = false;
  s.server.Say("GET /v1/me", 401, R"({"error":"sign_in"})");
  s.link->Do({.action = ServerAction::Refresh});
  CHECK(s.Reaches(ServerAccount::State::Guest));
  CHECK(!platform::PathExists(s.Kept()));

  // A file from another computer can't be read, and stays.
  CHECK(platform::WriteFile(s.Kept(), "not for this one"));
  s.Start();
  CHECK(!s.link->View().account.problem.empty());
  CHECK(platform::PathExists(s.Kept()));

  s.server.Say("GET /v1/me", 200, R"({"name":"Mac"})");
  s.SignIn();
  CHECK(s.Reaches(ServerAccount::State::SignedIn));
  s.link->Do({.action = ServerAction::GetData});
  std::optional<AccountLink::Said> said;
  CHECK(s.Until([&](const ServerView&) { return (said = s.link->TakeSaid()).has_value(); }));
  CHECK(platform::PathExists(platform::JoinPath(said->folder, "SSX Online account.json")));
  s.link->Do({.action = ServerAction::DeleteAccount});
  CHECK(s.Reaches(ServerAccount::State::Guest));
  CHECK_EQ(s.server.Count("DELETE /v1/me"), 1);
}

// A server for testers: who isn't invited is told what to hand on, and nobody comes in by a code without signing in.
SSX_TEST(OnlyTheInvitedGetIntoATestersServer) {
  Scene s;
  s.server.Say("POST /v1/signin", 403, R"({"error":"not_invited","message":"...","discord":"80351110224678912"})");
  s.SignIn();
  std::optional<AccountLink::Said> said;
  CHECK(s.Until([&](const ServerView&) { return (said = s.link->TakeSaid()).has_value(); }));
  CHECK(said->copy == "80351110224678912" && s.Reaches(ServerAccount::State::Guest));
  s.server.Say("POST /v1/signin", 403, R"({"error":"not_invited","discord":"<b>1"})");
  s.SignIn();
  CHECK(s.Until([&](const ServerView&) { return (said = s.link->TakeSaid()).has_value(); }) && said->copy.empty());
  s.server.Say("POST /v1/join", 401, R"({"error":"sign_in"})");
  s.link->Do({.action = ServerAction::JoinCode, .code = "ABC234"});
  CHECK(s.Until([&](const ServerView&) { return (said = s.link->TakeSaid()).has_value(); }) && !said->lines.empty());
}

// A testers' server takes only the newest build. An older one is told so, and stays signed in.
SSX_TEST(AnOldBuildIsToldWhichIsNeeded) {
  Scene s;
  s.SignIn();
  CHECK(s.Reaches(ServerAccount::State::NeedsName));
  {
    const std::lock_guard lock(s.server.mutex);
    CHECK(std::all_of(s.server.asked.begin(), s.server.asked.end(), [](const auto& a) { return a.build == "abc123"; }));
  }
  const auto name = [&](const char* wants) {
    s.server.Say("POST /v1/me", 403, std::format(R"({{"error":"wrong_version","wants":"{}"}})", wants));
    s.link->Do({.action = ServerAction::SetName, .name = "Mac"});
  };
  for (const char* odd : {"0.0", "0..1", "1.2.3.4", "<b>", "0.0.3 now", ""}) {
    name("0.0.302");
    CHECK(s.Until([](const ServerView& v) { return v.wrongVersion && v.wants == "0.0.302" && !v.account.busy && v.account.problem.find("0.0.302") != std::string::npos; }));
    name(odd);
    CHECK(s.Until([](const ServerView& v) { return v.wrongVersion && v.wants.empty() && !v.account.busy; }));
  }
  CHECK(s.link->View().account.kept && s.link->View().account.state == ServerAccount::State::NeedsName);

  // The list of parties says so as well, although the server tells this version how it is doing.
  s.server.Say("POST /v1/me", 200, R"({"name":"Mac"})");
  s.link->Do({.action = ServerAction::SetName, .name = "Mac"});
  CHECK(s.Reaches(ServerAccount::State::SignedIn));
  s.server.Say("GET /v1/status", 200, R"({"players":7})");
  s.server.Say("GET /v1/parties?compatibility=0", 403, R"({"error":"wrong_version","wants":"0.0.7"})");
  const auto told = [](const ServerView& v) { return v.wrongVersion && v.wants == "0.0.7" && v.state == ServerView::State::Unreachable; };
  CHECK(s.Until([&](const ServerView& v) { return s.link->ListParties(), told(v); }));
  CHECK(s.Until([&](const ServerView&) { return s.server.Count("GET /v1/status") > 0; }) && told(s.link->View()));
}

SSX_TEST(OnlinePlayCanBeSwitchedOff) {
  constexpr const char* kOff = R"({"error":"offline","message":"off"})";
  const auto off = [](const ServerView& v) { return v.offline && v.state != ServerView::State::Connecting; };
  const auto on = [](const ServerView& v) { return !v.offline && (v.state == ServerView::State::Online || v.state == ServerView::State::Ready); };
  Scene s;
  // Who isn't signed in learns it by opening Online Play, and from trying to sign in.
  s.server.Say("GET /v1/signin", 503, kOff);
  s.link->Look();
  CHECK(s.Until(off));
  s.link->Do({.action = ServerAction::SignIn});
  CHECK(s.Until([&](const ServerView& v) { return off(v) && v.account.problem.find("offline") != std::string::npos; }));
  s.server.Say("GET /v1/signin", 200, std::format("{{\"client\":\"42\",\"authorize\":\"{}\"}}", kAuthorize));
  s.link->Do({.action = ServerAction::Refresh});
  CHECK(s.Until(on));
  // Somebody signed in stays so, and what goes on meanwhile doesn't make it look on again.
  s.SignIn();
  CHECK(s.Reaches(ServerAccount::State::NeedsName));
  s.server.Say("GET /v1/me", 503, kOff);
  s.link->Do({.action = ServerAction::Refresh});
  CHECK(s.Until(off) && s.link->View().account.kept);
  s.link->Do({.action = ServerAction::SetName, .name = "Mac"});
  CHECK(s.Until([&](const ServerView& v) { return v.account.name == "Mac" && !v.account.busy; }));
  CHECK(s.link->View().offline);
}

SSX_TEST(LeaderboardsComeFromTheServerWhileItAnswers) {
  Scene s;
  const launcher::BoardAsk ask{"ssx3/course/ARA1", "ssx3", launcher::EventType::Race, {}};
  using State = launcher::OnlineBoards::State;
  CHECK(s.link->LookAt(ask).state == State::SignIn && s.server.asked.empty());  // nothing is sent before signing in
  CHECK(!s.link->CanSend());

  const std::string about = "game=ssx3&event=race", runs = "GET /v1/boards/runs?course=ssx3%2Fcourse%2FARA1&" + about, bests = "GET /v1/boards?" + about;
  s.server.Say(runs, 200, R"({"of":240,"runs":[{"run":"r-1","place":1,"name":"Ann\n","rider":"ssx3/rider/zoe","time":61.5,"timeChallenge":true,"received":"2026-12-29"},{"run":"../me","place":212,"name":"Mac","rider":"ssx3/rider/mac","time":99,"me":true,"old":true},7]})");
  s.server.Say(bests, 200, R"({"boards":[{"course":"ssx3/course/BSA1","of":3,"best":{"place":1,"name":"Ann","rider":"ssx3/rider/zoe","time":70}},{"course":"x"}]})");
  s.server.Say("POST /v1/runs", 200, R"({"id":"1"})");
  s.server.Say("GET /v1/me", 200, R"({"account":"a1","name":"Mac","since":"2026-12"})");
  const auto [back, state] = s.Press();
  s.Browse(back + "?code=fine&state=" + state);
  CHECK(s.Reaches(ServerAccount::State::SignedIn));
  launcher::OnlineBoards got;
  CHECK(s.Until([&](const ServerView&) { return (got = s.link->LookAt(ask)).loaded && !got.bests.empty(); }));
  CHECK(got.state == State::Ready && got.of == 240 && got.runs.size() >= 2 && got.bests.size() == 1 && got.bests[0].courseId == "ssx3/course/BSA1");
  CHECK(got.runs[0].shared && got.runs[0].when > 1700000000 && got.runs[0].player.find('\n') == std::string::npos);
  CHECK(got.runs[0].type == launcher::EventType::TimeChallenge && got.runs[1].type == launcher::EventType::Race);  // both on the races' board
  CHECK(!got.runs[1].shared && got.runs[1].place == 212 && !got.runs[1].version.empty());

  // Somebody's ghost comes as a file, whatever is in it; or there is a reason. Nothing but an id gets into an address.
  CHECK(got.runs[0].onServer == "r-1" && got.runs[1].onServer.empty());
  s.server.Say("GET /v1/runs/r-1/ghost", 200, std::string("\0{\xFF", 3));
  s.link->Fetch("r-1");
  std::optional<AccountLink::Fetched> ghost;
  CHECK(s.Until([&](const ServerView&) { return (ghost = s.link->TakeFetched()).has_value(); }));
  CHECK(ghost->run == "r-1" && ghost->ghost == std::vector<u8>({0, '{', 0xFF}) && ghost->problem.empty());
  s.server.Say("GET /v1/runs/r-1/ghost", 404, R"({"error":"no_run"})");
  s.link->Fetch("r-1");
  CHECK(s.Until([&](const ServerView&) { return (ghost = s.link->TakeFetched()).has_value(); }));
  CHECK(ghost->ghost.empty() && !ghost->problem.empty());

  // The player's own can be deleted there: by its id, or found among theirs, where nobody else's is ever touched.
  std::optional<AccountLink::Deleted> gone;
  const auto deleted = [&](const launcher::LeaderboardRun& run) {
    s.link->Delete(run);
    return s.Until([&](const ServerView&) { return (gone = s.link->TakeDeleted()).has_value(); }) && gone->problem.empty();
  };
  launcher::LeaderboardRun own{.courseId = ask.courseId, .gameId = "ssx3", .type = launcher::EventType::TimeChallenge, .characterId = "ssx3/rider/mac", .character = {}, .time = 99.0};
  s.server.Say("GET /v1/runs/mine", 200, R"({"runs":[{"id":"r-7","game":"ssx3","course":"ssx3/course/ARA1","rider":"ssx3/rider/mac","event":"race","time":99,"state":"waiting"},{"id":"r-8","game":"ssx3","course":"ssx3/course/ARA1","rider":"ssx3/rider/mac","event":"race","time":98},3]})");
  s.server.Say("DELETE /v1/runs/r-7", 503, R"({"error":"busy"})");
  CHECK(!deleted(own) && gone && !gone->problem.empty());
  s.server.Say("DELETE /v1/runs/r-7", 200, "{}");
  CHECK(deleted(own) && s.server.Count("DELETE /v1/runs/r-7") == 2 && s.server.Count("DELETE /v1/runs/r-8") == 0);
  own.onServer = "r-9";
  s.server.Say("DELETE /v1/runs/r-9", 404, R"({"error":"no_run"})");
  CHECK(deleted(own) && s.link->LookAt(ask).loaded && s.server.Count("DELETE /v1/runs/r-9") == 1 && s.server.Count("GET /v1/runs/mine") == 2);

  // A run goes once; one the server has no time for is kept for later.
  CHECK(s.link->CanSend());
  s.link->Send("a.ghost", {1, 2, 3});
  std::optional<AccountLink::Sent> sent;
  CHECK(s.Until([&](const ServerView&) { return (sent = s.link->TakeSent()).has_value(); }) && sent->name == "a.ghost" && sent->taken);
  s.server.Say("POST /v1/runs", 409, R"({"error":"not_better"})");
  s.link->Send("c.ghost", {1});
  CHECK(s.Until([&](const ServerView&) { return (sent = s.link->TakeSent()).has_value(); }) && sent->name == "c.ghost" && !sent->taken);
  s.server.Say("POST /v1/runs", 503, R"({"error":"busy"})");
  s.link->Send("b.ghost", {1});
  CHECK(s.Until([&](const ServerView&) { return s.server.Count("POST /v1/runs") == 3; }));
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  CHECK(!s.link->TakeSent() && !s.link->CanSend());

  // Out of reach: the launcher shows this machine's runs then.
  {
    const std::lock_guard lock(s.server.mutex);
    s.server.down = true;
  }
  launcher::BoardAsk other = ask;
  other.courseId = "ssx3/course/BSA1";
  CHECK(s.Until([&](const ServerView&) { return s.link->LookAt(other).state == State::Unreachable; }));
  CHECK(s.link->LookAt(ask).state == State::Ready && s.link->LookAt(ask).loaded);  // what is known stays
}

SSX_TEST(PartiesGoThroughTheServer) {
  Scene s;
  const std::string key(64, 'a');
  const std::string relay = std::format(R"("relay":{{"address":"127.0.0.1:5","connection":"00000000000000ff","slot":2,"sendKey":"{}","receiveKey":"{}"}})", key, key);
  const auto ticket = [&] {
    std::optional<AccountLink::Ticket> got;
    s.Until([&](const ServerView&) { return (got = s.link->TakeTicket()) || s.link->TakeSaid(); });
    return got;
  };
  s.link->Do({.action = ServerAction::JoinParty, .partyId = "p1"});  // a guest has to have a code
  s.link->ListParties();
  s.server.Say("POST /v1/join", 200, "{" + relay + "}");
  s.link->Do({.action = ServerAction::JoinCode, .code = "ABC234"});
  auto got = ticket();
  CHECK(got && !got->host && got->relay.connection == 0xFF && got->relay.slot == 2 && got->relay.sendKey[31] == 0xAA && got->relay.address == "127.0.0.1:5");
  CHECK(s.server.asked.size() == 1 && s.server.asked[0].session.empty() && s.server.asked[0].json.find("ABC234") != std::string::npos);
  s.server.Say("POST /v1/join", 200, R"({"relay":{"address":"127.0.0.1:5","connection":"xyz"}})");
  s.link->Do({.action = ServerAction::JoinCode, .code = "ABC234"});
  CHECK(!ticket());

  s.server.Say("GET /v1/me", 200, R"({"account":"a1","name":"Mac"})");
  s.server.Say("GET /v1/status", 200, R"({"players":7})");
  s.server.Say("GET /v1/parties?compatibility=0", 200, R"({"parties":[{"party":"full","host":"A","game":"ssx3","course":"c","event":"race","players":6,"most":6},{"party":"p/../x"},{"party":"p2","host":"B","event":"freeride","players":1,"most":4,"race":true},{"party":"p3","host":"C","name":"Snow only","ping":30,"event":"race","players":1,"most":4}]})");
  s.server.Say("POST /v1/parties", 200, R"({"party":"mine","code":"XYZ789","hostToken":"tok",)" + relay + "}");
  s.server.Say("POST /v1/parties/mine/about", 200, "{}");
  const auto [back, state] = s.Press();
  s.Browse(back + "?code=fine&state=" + state);
  CHECK(s.Reaches(ServerAccount::State::SignedIn));
  CHECK(s.Until([&](const ServerView& v) { return s.link->ListParties(), v.hasParties; }));
  const ServerView view = s.link->View();
  CHECK(view.parties.size() == 3 && view.playersOnline == 7 && view.parties[2].name == "Snow only" && view.parties[2].ping == -1 && view.parties[1].raceOn && view.parties[1].type == launcher::EventType::Freeride);
  s.server.Say("POST /v1/join", 200, "{" + relay + "}");
  s.link->Do({.action = ServerAction::QuickMatch});  // one with room, where no race is on
  CHECK(ticket() && s.server.asked.back().json.find("p3") != std::string::npos && s.server.asked.back().session == "secret-session");

  s.link->Do({.action = ServerAction::CreateParty, .listed = true, .most = 4});
  got = ticket();
  CHECK(got && got->host && got->code == "XYZ789" && got->listed && got->most == 4);
  const AccountLink::About about{.listed = true, .open = true, .gameId = "ssx3", .courseId = "c", .event = "race", .most = 4};
  for (int i = 0; i < 20; ++i) s.link->Tell(*got, about), std::this_thread::sleep_for(std::chrono::milliseconds(5));
  CHECK_EQ(s.server.Count("POST /v1/parties/mine/about"), 1);  // it stays as it is
  CHECK(s.server.asked.back().session == "tok");

  s.server.Say("POST /v1/parties/mine/remove", 200, "{}");
  s.link->Remove(*got, 3, "Zoe");
  CHECK(s.Until([&](const ServerView&) { return s.server.Count("POST /v1/parties/mine/remove") == 1; }));
  CHECK(s.server.asked.back().session == "tok" && s.server.asked.back().json == R"({"slot":3})");
  s.server.Say("POST /v1/parties/mine/remove", 403, R"({"error":"not_host"})");
  s.link->Remove(*got, 3, "Zoe");
  std::optional<AccountLink::Said> said;
  CHECK(s.Until([&](const ServerView&) { return (said = s.link->TakeSaid()).has_value(); }) && said->title.find("Zoe") != std::string::npos);

  // Tags and powers are the server's word alone.
  s.server.Say("GET /v1/parties/mine/players", 200, R"({"players":[{"slot":2,"account":"a","name":"Mac","tags":["tester","admin"]},{"slot":3,"account":"b","name":"Zoe","tags":["king"]},{"slot":900}]})");
  std::vector<AccountLink::Seat> seats;
  CHECK(s.Until([&](const ServerView&) { return !(seats = s.link->Seats(*got)).empty(); }));
  CHECK(seats == std::vector<AccountLink::Seat>({{2, "Mac", "Admin", "a"}, {3, "Zoe", "", "b"}}));
  s.server.Say("POST /v1/parties/mine/staff", 403, R"({"error":"no_power"})");
  s.link->Staff(*got, "hide", 3, "Zoe");
  CHECK(s.Until([&](const ServerView&) { return (said = s.link->TakeSaid()).has_value(); }) && s.server.asked.back().json == R"({"do":"hide","slot":3})" && s.server.asked.back().session == "secret-session");
  s.server.Say("POST /v1/parties/mine/room", 200, "{}");
  s.link->Order(*got, "pick", "ssx3/course/ARA1", launcher::EventType::MirrorRace);
  CHECK(s.Until([&](const ServerView&) { return s.server.Count("POST /v1/parties/mine/room") == 1; }) && s.server.asked.back().json == R"({"do":"pick","course":"ssx3/course/ARA1","event":"mirror-race"})");

  // What somebody wears from mods, for the others there.
  got->party = "mine";
  std::optional<std::string> sent;
  s.server.Say("POST /v1/parties/mine/look?slot=2&of=ssx3%2Frider%2Fmac%230123456789ab", 200, "{}");
  s.link->SendLook(*got, "ssx3/rider/mac#0123456789ab", {1, 0, 2});
  CHECK(s.Until([&](const ServerView&) { return (sent = s.link->TakeLookSent()).has_value(); }) && sent->empty());
  CHECK(s.server.asked.back().file && s.server.asked.back().json == std::string("\1\0\2", 3) && s.server.asked.back().session == "secret-session");
  s.server.Say("DELETE /v1/parties/mine/look?slot=2", 403, R"({"error":"not_trusted"})");
  s.link->SendLook(*got, {}, {});
  CHECK(s.Until([&](const ServerView&) { return (sent = s.link->TakeLookSent()).has_value(); }) && *sent == "not_trusted");
  std::optional<std::vector<u8>> look;
  s.server.Say("GET /v1/parties/mine/looks/2", 200, "abc");
  s.link->GetLook(*got, 2);
  CHECK(s.Until([&](const ServerView&) { return (look = s.link->TakeLook()).has_value(); }) && look->size() == 3);
  s.server.Say("GET /v1/parties/mine/looks/2", 404, R"({"error":"no_look"})");
  s.link->GetLook(*got, 2);
  CHECK(s.Until([&](const ServerView&) { return (look = s.link->TakeLook()).has_value(); }) && look->empty());
  std::optional<AccountLink::Looks> looks;
  s.server.Say("GET /v1/parties/mine/looks", 200, std::format(R"({{"looks":[{{"slot":2,"of":"x","hash":"{}","size":9}},{{"slot":300,"hash":"{}"}},{{"slot":1,"hash":7}},5]}})", std::string(64, 'a'), std::string(64, 'b')));
  s.link->ListLooks(*got);
  CHECK(s.Until([&](const ServerView&) { return (looks = s.link->TakeLooks()).has_value(); }) && looks->size() == 1 && looks->front() == std::pair(u8{2}, std::string(64, 'a')));
  s.server.Say("POST /v1/parties/mine/report?of=ssx3%2Frider%2Fmac", 200, "{}");
  s.link->Report(*got, "ssx3/rider/mac", {1, 2, 3}, "Zoe");
  CHECK(s.Until([&](const ServerView&) { return (said = s.link->TakeSaid()).has_value(); }) && said->title == "Reported" && s.server.asked.back().json.size() == 3);
  s.server.Say("POST /v1/parties/mine/report-chat", 200, "{}");
  s.link->ReportChat(*got, "b", "say \"that\"", {"one", "two"}, "Zoe");
  CHECK(s.Until([&](const ServerView&) { return (said = s.link->TakeSaid()).has_value(); }) && said->title == "Reported");
  CHECK(s.server.asked.back().json == R"({"account":"b","text":"say \"that\"","before":["one","two"]})" && s.server.asked.back().session == "secret-session");
}

// A report has to be about the account of who wrote it, or there is none.
SSX_TEST(ChatIsReportedOfTheRightAccount) {
  using Player = app::ChatReports::Player;
  app::ChatReports r;
  const Player me{0, "Me", true}, zoe{1, "Zoe"}, mac{2, "Mac"};
  std::vector<AccountLink::Seat> seats{{1, "Me", "", "a"}, {2, "Zoe", "", "b"}, {3, "Mac", "", "c"}, {4, "Guest", "", ""}};
  std::vector<online::Party::Line> chat{{0, "Me", "mine", 1}, {1, "Zoe", "one", 2}, {2, "Mac", "other", 3}};
  r.Update(chat, {me, zoe, mac}, seats, 5.0, 10.0);  // the server was asked before they came
  CHECK(r.All().empty());
  for (u32 n = 4; n < 10; ++n) chat.push_back({1, "Zoe", std::to_string(n), n});
  r.Update(chat, {me, zoe, mac}, seats, 11.0, 12.0);
  CHECK(r.All().size() == 8 && !r.Find(1) && r.Find(3)->account == "c" && r.Find(3)->before.empty());
  CHECK(r.Find(9)->account == "b" && r.Find(9)->before == std::vector<std::string>({"5", "6", "7", "8"}));
  // Who comes after them with the same id, or under the same name, isn't them; what they wrote still is theirs.
  chat.push_back({1, "Kaori", "new", 10});
  r.Update(chat, {me, {1, "Kaori"}, mac}, seats, 13.0, 14.0);
  chat.push_back({3, "Zoe", "again", 11});
  r.Update(chat, {me, {3, "Zoe"}, mac}, seats, 13.0, 15.0);
  CHECK(!r.Find(10) && !r.Find(11) && r.Find(9)->account == "b");
  r.Update(chat, {me, {3, "Zoe"}, {4, "Zoe"}, mac}, seats, 16.0, 17.0);  // two of them
  CHECK(!r.Find(11));
  r.Update({{1, "Zoe", "another party", 1}}, {me, zoe}, seats, 17.0, 18.0);
  CHECK(r.All().empty());
  // By the slot, whatever they call themselves; and who came in twice is still one.
  r.Clear(), seats.push_back({7, "Mac", "", "c"});
  r.Update({{1, "Mac", "not me", 1}, {2, "Mac", "me", 2}, {3, "Nobody", "guest", 3}}, {me, {1, "Mac", false, 2}, {2, "Mac", false, 3}, {3, "Nobody", false, 9}}, seats, 20.0, 20.0);
  CHECK(r.All().size() == 2 && r.Find(1)->account == "b" && r.Find(2)->account == "c");
  r.Clear();
  r.Update({{2, "Mac", "me", 1}}, {me, mac}, seats, 20.0, 20.0);
  CHECK(r.All().size() == 1 && r.All()[0].account == "c");
}
