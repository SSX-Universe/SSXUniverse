#include "account_link.h"

#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/core/sha256.h"
#include "ssx/platform/browser_answer.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/secret.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <format>
#include <mutex>
#include <span>
#include <thread>
#include <utility>

namespace ssx::app {
namespace {

using launcher::ServerAccount;
using launcher::ServerAction;
using launcher::ServerView;
using Stop = std::shared_ptr<std::atomic<bool>>;

constexpr u64 kMostAnswer = 256 * 1024;       // bytes
constexpr u64 kMostData = 16 * 1024 * 1024;   // of everything the server has about somebody
constexpr double kAskAgain = 60.0;            // seconds until looking at the screen asks the server again
constexpr const char* kNoServer = "The server can't be reached. Try again later.";

double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

bool PlainLetter(char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_' || c == '.' || c == '~'; }

// Bytes as text that can stand in an address.
std::string Base64Url(std::span<const u8> bytes) {
  constexpr std::string_view kLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  std::string out;
  for (size_t i = 0; i < bytes.size(); i += 3) {
    const size_t n = std::min<size_t>(3, bytes.size() - i);
    const u32 v = (u32{bytes[i]} << 16) | (n > 1 ? u32{bytes[i + 1]} << 8 : 0) | (n > 2 ? u32{bytes[i + 2]} : 0);
    for (size_t k = 0; k <= n; ++k) out += kLetters[(v >> (18 - 6 * k)) & 63];
  }
  return out;
}

std::string Random() {
  std::array<u8, 32> bytes{};
  return platform::SecretBytes(bytes) ? Base64Url(bytes) : std::string();
}

std::string InAddress(std::string_view text) {
  std::string out;
  for (const char c : text) out += PlainLetter(c) ? std::string(1, c) : std::format("%{:02X}", static_cast<unsigned char>(c));
  return out;
}

// What a server says, for the screen: a line of no more than `most` bytes.
std::string Shown(const std::string* text, size_t most) {
  std::string out;
  for (const char c : text ? *text : std::string()) out += static_cast<unsigned char>(c) < 0x20 || c == 0x7F ? ' ' : c;
  if (out.size() <= most) return out;
  while (most > 0 && (static_cast<unsigned char>(out[most]) & 0xC0) == 0x80) --most;
  return out.substr(0, most);
}

// "2027-01-28..." as "28 January 2027", "2026-12" as "December 2026". Empty for anything else.
std::string DateText(const std::string* text) {
  constexpr const char* kMonths[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
  int year = 0, month = 0, day = 0;
  if (!text) return {};
  const auto number = [&](size_t at, size_t digits, int& out) {
    if (text->size() < at + digits) return false;
    for (size_t i = at; i < at + digits; ++i) {
      if ((*text)[i] < '0' || (*text)[i] > '9') return false;
      out = out * 10 + ((*text)[i] - '0');
    }
    return true;
  };
  if (!number(0, 4, year) || !number(5, 2, month) || month < 1 || month > 12) return {};
  if (text->size() == 7) return std::format("{} {}", kMonths[month - 1], year);
  return number(8, 2, day) ? std::format("{} {} {}", day, kMonths[month - 1], year) : std::string();
}

std::string Page(const char* title, const char* text) {
  return std::format("<!doctype html><html lang=\"en\"><meta charset=\"utf-8\"><title>SSX Universe</title><style>body{{background:#0d1726;color:#eef3fa;font:20px system-ui,sans-serif;"
                     "display:grid;place-content:center;min-height:90vh;text-align:center}}p{{color:#9fb0c6}}</style><h1>{}</h1><p>{}</p></html>", title, text);
}

double Number(const JsonValue& from, std::string_view name) {
  const JsonValue* v = from.Find(name);
  return v && v->type == JsonValue::Type::Number && v->number >= 0.0 && v->number < 4e9 ? v->number : 0.0;
}
bool Yes(const JsonValue& from, std::string_view name) {
  const JsonValue* v = from.Find(name);
  return v && v->type == JsonValue::Type::Bool && v->boolean;
}

std::optional<launcher::EventType> EventOf(const std::string* word) {
  using enum launcher::EventType;
  if (!word) return std::nullopt;
  return *word == "race" ? std::optional(Race) : *word == "slopestyle" ? std::optional(Slopestyle) : *word == "mirror-race" ? std::optional(MirrorRace)
       : *word == "mirror-slopestyle" ? std::optional(MirrorSlopestyle) : std::nullopt;
}

// What `profile` says of the player themself.
void Read(const JsonValue& profile, ServerAccount& account) {
  account.name = Shown(profile.Text("name"), 32);
  account.rider = Shown(profile.Text("rider"), 64);
  account.board = Shown(profile.Text("board"), 64);
  account.shown = !Yes(profile, "hidden");
  account.since = DateText(profile.Text("since"));
  account.nameFrom.clear();
  const std::chrono::year_month_day today{std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now())};  // UTC, as the server's
  const std::string now = std::format("{:04}-{:02}-{:02}", static_cast<int>(today.year()), static_cast<unsigned>(today.month()), static_cast<unsigned>(today.day()));
  if (const std::string* from = profile.Text("nameChange"); from && from->substr(0, 10) > now) account.nameFrom = DateText(from);
  account.runs.clear();
  const JsonValue* places = profile.Find("places");
  for (const JsonValue& p : places ? places->items : std::vector<JsonValue>{}) {
    const auto event = EventOf(p.Text("event"));
    if (!event) continue;
    account.runs.push_back({.courseId = Shown(p.Text("course"), 64), .gameId = Shown(p.Text("game"), 32), .riderId = Shown(p.Text("rider"), 64), .type = *event,
                            .place = static_cast<int>(std::min(Number(p, "place"), 1e9)), .of = static_cast<int>(std::min(Number(p, "of"), 1e9)), .time = Number(p, "time"),
                            .points = static_cast<u32>(Number(p, "points")), .old = Yes(p, "old")});
  }
}

const char* Explain(const std::string& word) {
  constexpr std::pair<std::string_view, const char*> kAll[] = {
      {"not_approved", "Discord didn't confirm it. Try signing in again."},
      {"discord", "Discord can't be reached. Try again later."},
      {"name_not_allowed", "This name can't be used."},
      {"name_taken", "Somebody has this name, or one very like it."},
      {"name_too_soon", "A name can be changed once in 30 days."},
      {"busy", "The server is busy. Try again in a minute."},
      {"too_many", "Too many tries. Wait a few minutes and try again."},
  };
  for (const auto& [known, text] : kAll) {
    if (word == known) return text;
  }
  return "Something went wrong on the server. Try again later.";
}

}  // namespace

std::string SignInLink(std::string_view authorize, std::string_view client, std::string_view state, std::string_view verifier, int port, bool thisMachine) {
  const bool plain = std::all_of(authorize.begin(), authorize.end(), [](char c) { return PlainLetter(c) || c == '/' || c == ':'; });
  if (!plain || (authorize != "https://discord.com/oauth2/authorize" && !(thisMachine && authorize.starts_with("http://127.0.0.1:")))) return {};
  return std::format("{}?client_id={}&response_type=code&scope=identify&state={}&redirect_uri={}&code_challenge={}&code_challenge_method=S256", authorize, InAddress(client), InAddress(state),
                     InAddress(std::format("http://127.0.0.1:{}/", port)), Base64Url(Sha256::Of(verifier.data(), verifier.size())));
}

std::optional<SignInAnswer> ReadSignInAnswer(std::string_view query, std::string_view state) {
  std::string code, error, whose;
  while (!query.empty()) {
    const std::string_view one = query.substr(0, query.find('&'));
    query.remove_prefix(std::min(query.size(), one.size() + 1));
    const size_t is = one.find('=');
    if (is == std::string_view::npos) continue;
    const std::string_view name = one.substr(0, is), value = one.substr(is + 1);
    if (name == "code") code = value;
    else if (name == "error") error = value;
    else if (name == "state") whose = value;
  }
  if (state.empty() || whose != state) return std::nullopt;
  if (!error.empty()) return SignInAnswer{};
  // All of these can stand in an address as they are, so nothing has to be decoded.
  if (code.empty() || code.size() > 200 || !std::all_of(code.begin(), code.end(), PlainLetter)) return std::nullopt;
  return SignInAnswer{code};
}

struct AccountLink::Shared {
  struct Job {
    std::function<void(Shared&, const Stop&)> work;
    Stop stop;
    bool always = false;  // also once it is called off, or the program ends
  };
  struct Answer {
    enum class Kind { Fine, Refused, NoServer } kind = Kind::NoServer;
    std::string word;  // why it was refused
    JsonValue said;
    std::string body;
  };

  explicit Shared(Setup s) : setup(std::move(s)) {}

  const Setup setup;
  mutable std::mutex mutex;  // of everything below
  std::condition_variable wake;
  std::deque<Job> jobs;
  Stop now;  // of the job that is being done
  bool quit = false, done = false;
  ServerView view;
  std::string session;
  std::string link;
  std::optional<Said> said;
  double asked = -1e9;    // when the server was last asked who this is
  int changesToSend = 0;  // of the profile: until they are through, the player's word holds, not the server's

  // --- For whoever holds the lock ---
  void Add(std::function<void(Shared&, const Stop&)> work, bool always = false) {
    jobs.push_back({std::move(work), std::make_shared<std::atomic<bool>>(false), always});
    wake.notify_all();
  }
  void StopAll() {
    if (now) *now = true;
    for (const Job& j : jobs) *j.stop = true;
    changesToSend = 0;
  }
  void Guest(std::string problem = {}) {
    view.account = {};
    view.account.problem = std::move(problem);
    view.state = ServerView::State::Ready;
  }

  // --- The thread's ---
  void Run() {
    std::unique_lock lock(mutex);
    while (true) {
      wake.wait(lock, [&] { return quit || !jobs.empty(); });
      if (jobs.empty()) break;  // what was still to be sent is through
      Job job = std::move(jobs.front());
      jobs.pop_front();
      if (*job.stop && !job.always) continue;
      now = job.stop;
      lock.unlock();
      job.work(*this, job.stop);
      lock.lock();
      now = nullptr;
    }
    done = true;
    wake.notify_all();
  }

  // Changes what is shown, unless the job was called off meanwhile.
  template <class Change>
  bool Show(const Stop& stop, Change change) {
    const std::lock_guard lock(mutex);
    if (*stop) return false;
    change();
    return true;
  }

  Answer Ask(const char* method, const char* path, std::string json, std::string whose, u64 most = kMostAnswer) const {
    Answer out;
    platform::HttpAnswer got;
    std::string error;
    // It isn't cut off when it is called off: whether the server did it has to be known, to undo it.
    if (!setup.talk({.method = method, .url = setup.server + path, .json = std::move(json), .session = std::move(whose)}, {.most = most, .thisMachine = setup.thisMachine}, got, error)) {
      log::Warn("The official server can't be reached: {}", error);
      return out;
    }
    // Something in between can answer too, such as the page of a hotel's network.
    if (!ParseJson(got.body, out.said, error) || out.said.type != JsonValue::Type::Object) {
      log::Warn("What answered (with {}) isn't the official server", got.status);
      return out;
    }
    out.kind = got.status == 200 ? Answer::Kind::Fine : Answer::Kind::Refused;
    if (const std::string* word = out.said.Text("error")) out.word = Shown(word, 32);
    if (out.kind == Answer::Kind::Refused) log::Warn("The official server said no: {} ({})", out.word, got.status);
    out.body = std::move(got.body);
    return out;
  }

  // What ends being signed in, whatever was asked. The lock is held.
  bool Ended(const Answer& a) {
    if (a.kind != Answer::Kind::Refused) return false;
    if (a.word == "sign_in") {
      Forget();
      Guest("You are signed out. Sign in again.");
      return true;
    }
    if (a.word == "banned") {
      view.account = {.state = ServerAccount::State::Banned, .banReason = Shown(a.said.Text("reason"), 200), .banUntil = DateText(a.said.Text("until"))};
      view.state = ServerView::State::Online;
      return true;
    }
    return false;
  }

  // The session's file holds the server's address too: a session is never sent to another one.
  void Keep(const std::string& fresh) {
    session = fresh;
    if (setup.keepIn.empty()) return;
    const std::string text = setup.server + "\n" + session;
    const auto kept = platform::Protect({reinterpret_cast<const u8*>(text.data()), text.size()});
    if (const size_t slash = setup.keepIn.find_last_of("/\\"); slash != std::string::npos) platform::CreateDirectories(setup.keepIn.substr(0, slash));
    if (!kept || !platform::WriteFile(setup.keepIn, {reinterpret_cast<const char*>(kept->data()), kept->size()})) log::Warn("Signed in, but only until SSX Universe is closed: it can't be kept safely here");
  }
  void Forget() {
    session.clear();
    if (!setup.keepIn.empty() && platform::PathExists(setup.keepIn)) platform::RemovePath(setup.keepIn);
  }
  void Remember() {
    std::vector<u8> kept;
    if (setup.keepIn.empty() || !platform::PathExists(setup.keepIn) || !platform::ReadFile(setup.keepIn, kept)) return;
    const auto plain = platform::Unprotect(kept);
    if (!plain) {
      // Left where it is: on the computer it is from it still works.
      view.account.problem = "This copy was signed in on another computer. Sign in again here.";
      return;
    }
    const std::string text(plain->begin(), plain->end());
    if (const size_t line = text.find('\n'); line != std::string::npos && text.substr(0, line) == setup.server) session = text.substr(line + 1);
  }

  void WhoAmI(const Stop& stop) {
    std::string whose;
    {
      const std::lock_guard lock(mutex);
      whose = session;
    }
    if (whose.empty()) return;
    const Answer a = Ask("GET", "/v1/me", {}, whose);
    Show(stop, [&] { Took(a); });
  }

  // An answer with the player's own profile. The lock is held.
  void Took(const Answer& a, bool change = false) {
    ServerAccount& me = view.account;
    me.busy = false;
    if (Ended(a)) return;
    if (a.kind == Answer::Kind::Fine) {
      const ServerAccount before = me;
      me = {};
      Read(a.said, me);
      me.state = me.name.empty() ? ServerAccount::State::NeedsName : ServerAccount::State::SignedIn;
      me.suggested = before.suggested;
      if (changesToSend > 0) me.rider = before.rider, me.board = before.board, me.shown = before.shown;
      view.state = ServerView::State::Online;
      asked = Now();
    } else if (change) {
      me.problem = a.kind == Answer::Kind::NoServer ? kNoServer : Explain(a.word);
    } else {
      if (me.state == ServerAccount::State::SigningIn) me = {};
      view.state = ServerView::State::Unreachable;
      asked = -1e9;
    }
  }

  void SignIn(const Stop& stop) {
    const auto failed = [&](std::string why) { Show(stop, [&] { Guest(std::move(why)); }); };
    const Answer how = Ask("GET", "/v1/signin", {}, {});
    if (*stop) return;
    if (how.kind != Answer::Kind::Fine) return failed(how.kind == Answer::Kind::NoServer ? kNoServer : Explain(how.word));
    const std::string state = Random(), verifier = Random();
    const auto browser = platform::BrowserAnswer::Open();
    if (state.empty() || verifier.empty() || !browser) return failed("This computer doesn't let the browser answer SSX Universe.");
    const std::string* authorize = how.said.Text("authorize");
    const std::string* client = how.said.Text("client");
    const std::string page = authorize && client ? SignInLink(*authorize, *client, state, verifier, browser->Port(), setup.thisMachine) : std::string();
    if (page.empty()) return failed("The server didn't say where to sign in.");
    if (!Show(stop, [&] { view.account.link = link = page; })) return;

    SignInAnswer answer;
    const bool came = browser->Wait(setup.patience, *stop, [&](std::string_view query) -> std::optional<std::string> {
      const auto got = ReadSignInAnswer(query, state);
      if (!got) return std::nullopt;
      answer = *got;
      return answer.code.empty() ? Page("Not signed in", "You can close this page and go back to SSX Universe.") : Page("That's it", "You can close this page and go back to SSX Universe.");
    });
    if (*stop) return;
    if (!came) return failed("That took too long. Try again.");
    if (answer.code.empty()) return failed("It wasn't approved on Discord.");
    Show(stop, [&] { view.account.busy = true, view.account.link.clear(); });

    const Answer a = Ask("POST", "/v1/signin", std::format("{{\"code\":{},\"verifier\":{},\"port\":{}}}", JsonQuoted(answer.code), JsonQuoted(verifier), browser->Port()), {});
    const std::string* fresh = a.said.Text("session");
    const bool good = a.kind == Answer::Kind::Fine && fresh && !fresh->empty() && fresh->size() <= 200 && std::all_of(fresh->begin(), fresh->end(), PlainLetter);
    const bool wanted = Show(stop, [&] {
      if (Ended(a)) return;
      if (!good) return Guest(a.kind == Answer::Kind::NoServer ? kNoServer : Explain(a.word));
      Keep(*fresh);
      view.account.suggested = Shown(a.said.Text("suggested"), 32);
    });
    if (!good) return;
    if (!wanted) return void(Ask("POST", "/v1/me/signout", "{\"everywhere\":false}", *fresh));  // called off just then
    WhoAmI(stop);
  }
};

AccountLink::AccountLink(Setup setup) : shared_(std::make_shared<Shared>(std::move(setup))) {
  shared_->view.state = ServerView::State::Ready;
  shared_->Remember();
  std::thread([shared = shared_] { shared->Run(); }).detach();
}

AccountLink::~AccountLink() {
  std::unique_lock lock(shared_->mutex);
  if (shared_->view.account.state == ServerAccount::State::SigningIn) shared_->StopAll();
  shared_->quit = true;
  shared_->wake.notify_all();
  // A server that doesn't answer never keeps the program from ending.
  shared_->wake.wait_for(lock, std::chrono::seconds(2), [&] { return shared_->done; });
}

launcher::ServerView AccountLink::View() const {
  const std::lock_guard lock(shared_->mutex);
  return shared_->view;
}

std::optional<AccountLink::Said> AccountLink::TakeSaid() {
  const std::lock_guard lock(shared_->mutex);
  return std::exchange(shared_->said, std::nullopt);
}

std::string AccountLink::TakeLink() {
  const std::lock_guard lock(shared_->mutex);
  return std::exchange(shared_->link, {});
}

void AccountLink::Look() {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  if (s.session.empty() || Now() - s.asked < kAskAgain) return;
  s.asked = Now();
  if (s.view.state != ServerView::State::Online) s.view.state = ServerView::State::Connecting;
  s.Add([](Shared& t, const Stop& stop) { t.WhoAmI(stop); });
}

void AccountLink::Do(const launcher::ServerResult& what) {
  Shared& s = *shared_;
  std::unique_lock lock(s.mutex);
  ServerAccount& me = s.view.account;
  const std::string whose = s.session;
  // Sends a change of the profile.
  const auto change = [&](std::string json, bool counted) {
    s.Add([json = std::move(json), whose, counted](Shared& t, const Stop& stop) {
      const Shared::Answer a = t.Ask("POST", "/v1/me", json, whose);
      t.Show(stop, [&] {
        if (counted && t.changesToSend > 0) --t.changesToSend;
        t.Took(a, true);
      });
    });
  };
  switch (what.action) {
    case ServerAction::Refresh:
      s.asked = -1e9;
      lock.unlock();
      return Look();
    case ServerAction::SignIn:
      if (me.state == ServerAccount::State::SigningIn) return;
      s.StopAll();
      me = {.state = ServerAccount::State::SigningIn};
      s.view.state = ServerView::State::Ready;
      s.Add([](Shared& t, const Stop& stop) { t.SignIn(stop); });
      return;
    case ServerAction::CancelSignIn:
      if (me.state != ServerAccount::State::SigningIn) return;
      s.StopAll();
      s.link.clear();
      return s.Guest();
    case ServerAction::SignOut:
      s.StopAll();
      s.Forget();
      s.Guest();
      // Here it is done; the server is told when it can be.
      if (!whose.empty()) s.Add([whose](Shared& t, const Stop&) { t.Ask("POST", "/v1/me/signout", "{\"everywhere\":false}", whose); }, true);
      return;
    case ServerAction::SignOutEverywhere:
    case ServerAction::DeleteAccount: {
      if (whose.empty() || me.busy) return;
      me.busy = true, me.problem.clear();
      const bool gone = what.action == ServerAction::DeleteAccount;
      s.Add([whose, gone](Shared& t, const Stop& stop) {
        const Shared::Answer a = gone ? t.Ask("DELETE", "/v1/me", {}, whose) : t.Ask("POST", "/v1/me/signout", "{\"everywhere\":true}", whose);
        t.Show(stop, [&] {
          t.view.account.busy = false;
          if (t.Ended(a)) return;
          if (a.kind != Shared::Answer::Kind::Fine) return void(t.view.account.problem = a.kind == Shared::Answer::Kind::NoServer ? kNoServer : Explain(a.word));
          t.Forget();
          t.Guest();
          t.said = gone ? Said{"Your account is deleted", {"Your name, your profile and your online runs are gone from the server.", "What is on this computer is still here."}, {}}
                        : Said{"Signed out everywhere", {"Every computer and phone has to sign in again."}, {}};
        });
      });
      return;
    }
    case ServerAction::GetData:
      if (whose.empty() || me.busy) return;
      me.busy = true, me.problem.clear();
      s.Add([whose](Shared& t, const Stop& stop) {
        const Shared::Answer a = t.Ask("GET", "/v1/me/data", {}, whose, kMostData);
        const std::string& folder = t.setup.dataFolder;
        const std::string path = platform::JoinPath(folder, "SSX Online account.json");
        const bool written = a.kind == Shared::Answer::Kind::Fine && platform::CreateDirectories(folder) && platform::WriteFile(path, a.body);
        t.Show(stop, [&] {
          t.view.account.busy = false;
          if (t.Ended(a)) return;
          if (a.kind != Shared::Answer::Kind::Fine) return void(t.view.account.problem = a.kind == Shared::Answer::Kind::NoServer ? kNoServer : Explain(a.word));
          if (!written) return void(t.view.account.problem = "The file couldn't be written.");
          t.said = Said{"Your data is in a file", {"All that the server has about you:", path}, folder};
        });
      });
      return;
    case ServerAction::SetName:
      if (whose.empty() || me.busy) return;
      me.busy = true, me.problem.clear();
      return change("{\"name\":" + JsonQuoted(what.name) + "}", false);
    case ServerAction::SetProfile:
      if (whose.empty()) return;
      me.rider = what.rider, me.board = what.board, me.shown = what.shown, me.problem.clear();
      ++s.changesToSend;
      return change(std::format("{{\"rider\":{},\"board\":{},\"hidden\":{}}}", JsonQuoted(what.rider), JsonQuoted(what.board), !what.shown), true);
    default: return;
  }
}

}  // namespace ssx::app
