#include "account_link.h"

#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/core/sha256.h"
#include "ssx/net/relay.h"
#include "ssx/net/session.h"
#include "ssx/online/ghost.h"
#include "ssx/platform/browser_answer.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/secret.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <format>
#include <map>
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
constexpr u64 kMostGhost = 2 * 1024 * 1024;   // a file larger than that isn't taken by the server either
constexpr u64 kMostLook = 256 * 1024;         // what somebody wears from mods
constexpr u64 kMostData = 16 * 1024 * 1024;   // of everything the server has about somebody
constexpr double kBoardLasts = 60.0;          // and until a leaderboard is asked for again
constexpr double kBoardRetry = 20.0;          // when it couldn't be had
constexpr double kSendRetry = 300.0;          // a run that the server had no time or room for
constexpr double kListEvery = 5.0;           // the open parties
constexpr double kMeasureEvery = 60.0;       // how far the relays are, while the list is open
constexpr double kDirectLasts = 20.0;        // a place in a room, unused; the room gives it away after 30
constexpr double kSeatsEvery = 10.0;         // who is in the party the player is in
constexpr double kTellEvery = 2.0;           // how the player's own is
constexpr double kTellAgain = 10.0;          // when the server had no time for it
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
       : *word == "mirror-slopestyle" ? std::optional(MirrorSlopestyle) : *word == "freeride" ? std::optional(Freeride) : *word == "knockdown" ? std::optional(Knockdown) : *word == "time-challenge" ? std::optional(TimeChallenge) : std::nullopt;
}

// What the server's owner made somebody, by the tag that says most.
std::string TagOf(const JsonValue* tags) {
  constexpr std::pair<std::string_view, const char*> kTags[] = {{"admin", "Admin"}, {"dev", "Dev"}, {"tester", "Tester"}};
  for (const auto& [word, shown] : kTags) {
    for (const JsonValue& t : tags ? tags->items : std::vector<JsonValue>{}) {
      if (t.type == JsonValue::Type::String && t.text == word) return shown;
    }
  }
  return {};
}

launcher::StaffPowers PowersOf(const JsonValue* powers) {
  launcher::StaffPowers out;
  for (const JsonValue& p : powers ? powers->items : std::vector<JsonValue>{}) {
    if (p.type != JsonValue::Type::String) continue;
    if (p.text == "remove") out.remove = true;
    else if (p.text == "hide") out.hide = true;
    else if (p.text == "close") out.close = true;
    else if (p.text == "rooms") out.rooms = out.control = true;
  }
  return out;
}

// What `profile` says of the player themself.
void Read(const JsonValue& profile, ServerAccount& account) {
  account.name = Shown(profile.Text("name"), 32);
  account.rider = Shown(profile.Text("rider"), 64);
  account.board = Shown(profile.Text("board"), 64);
  account.shown = !Yes(profile, "hidden");
  account.since = DateText(profile.Text("since"));
  account.tag = TagOf(profile.Find("tags"));
  account.powers = PowersOf(profile.Find("powers"));
  account.nameFrom.clear();
  const std::chrono::year_month_day today{std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now())};  // UTC, as the server's
  const std::string now = std::format("{:04}-{:02}-{:02}", static_cast<int>(today.year()), static_cast<unsigned>(today.month()), static_cast<unsigned>(today.day()));
  if (const std::string* from = profile.Text("nameChange"); from && from->substr(0, 10) > now) account.nameFrom = DateText(from);
  account.runs.clear();
  const JsonValue* places = profile.Find("places");
  for (const JsonValue& p : places ? places->items : std::vector<JsonValue>{}) {
    auto event = EventOf(p.Text("event"));
    if (!event) continue;
    if (Yes(p, "timeChallenge") && *event == launcher::BoardOf(launcher::EventType::TimeChallenge)) event = launcher::EventType::TimeChallenge;
    account.runs.push_back({.courseId = Shown(p.Text("course"), 64), .gameId = Shown(p.Text("game"), 32), .riderId = Shown(p.Text("rider"), 64), .type = *event,
                            .place = static_cast<int>(std::min(Number(p, "place"), 1e9)), .of = static_cast<int>(std::min(Number(p, "of"), 1e9)), .time = Number(p, "time"),
                            .points = static_cast<u32>(Number(p, "points")), .old = Yes(p, "old")});
  }
}

const char* EventWord(launcher::EventType type) {
  using enum launcher::EventType;
  return type == Race ? "race" : type == Slopestyle ? "slopestyle" : type == MirrorRace ? "mirror-race" : type == MirrorSlopestyle ? "mirror-slopestyle" : type == Freeride ? "freeride"
       : type == Knockdown ? "knockdown" : type == TimeChallenge ? "time-challenge" : "";
}

// 64 hex digits.
bool ReadKey(const std::string* text, std::array<u8, 32>& key) {
  if (!text || text->size() != 64) return false;
  for (size_t i = 0; i < key.size(); ++i) {
    const char* const at = text->data() + 2 * i;
    if (const auto [end, error] = std::from_chars(at, at + 2, key[i], 16); error != std::errc{} || end != at + 2) return false;
  }
  return true;
}

// The server's "relay".
std::optional<net::RelayTicket> ReadRelay(const JsonValue* from, bool withAddress = true) {
  net::RelayTicket out;
  if (!from || from->type != JsonValue::Type::Object) return std::nullopt;
  const std::string *address = from->Text("address"), *connection = from->Text("connection");
  if (withAddress && (!address || address->empty() || address->size() > 255 || !std::all_of(address->begin(), address->end(), [](char c) { return PlainLetter(c) || c == ':'; }))) return std::nullopt;
  if (!connection || connection->size() != 16) return std::nullopt;
  if (const auto [end, error] = std::from_chars(connection->data(), connection->data() + 16, out.connection, 16); error != std::errc{} || end != connection->data() + 16) return std::nullopt;
  if (!ReadKey(from->Text("sendKey"), out.sendKey) || !ReadKey(from->Text("receiveKey"), out.receiveKey)) return std::nullopt;
  if (withAddress) out.address = *address;
  out.slot = static_cast<u8>(std::min(Number(*from, "slot"), 255.0));
  return out;
}

// The server's list, without what makes no sense.
// `ways`: of each, the relay it is on, and in `ping` the way from there to its host.
std::vector<launcher::ListedRoom> ReadParties(const JsonValue& said, std::vector<std::string>& ways) {
  std::vector<launcher::ListedRoom> out;
  const JsonValue* const parties = said.Find("parties");
  for (const JsonValue& p : parties ? parties->items : std::vector<JsonValue>{}) {
    const auto event = EventOf(p.Text("event"));
    launcher::ListedRoom room{.id = Shown(p.Text("party"), 64), .name = Shown(p.Text("name"), 32), .host = Shown(p.Text("host"), 32), .gameId = Shown(p.Text("game"), 32), .courseId = Shown(p.Text("course"), 64), .type = event.value_or(launcher::EventType::Race),
                              .players = static_cast<int>(std::min(Number(p, "players"), 99.0)), .most = static_cast<int>(std::min(Number(p, "most"), 99.0)), .raceOn = Yes(p, "race")};
    const JsonValue* const ping = p.Find("ping");
    room.ping = ping && ping->type == JsonValue::Type::Number ? static_cast<int>(std::min(Number(p, "ping"), 9999.0)) : Yes(p, "room") && room.host.empty() && !Yes(p, "direct") ? 0 : -1;  // the server's own are beside its relay
    const std::string* const relay = p.Text("relay");
    room.tag = TagOf(p.Find("hostTags"));
    room.direct = Yes(p, "direct");
    if (Yes(p, "room")) {
      room.mine = true, room.owner = room.host;  // if it is the asker's own is looked at with their name
      // which nobody hosts: the server's, or somebody's own
      const std::string region = Shown(p.Text("region"), 16);
      if (room.name.empty()) room.name = !room.host.empty() ? room.host + "'s room" : region.empty() ? "Server room" : "Server room, " + region;
      if (room.name == room.host + "'s room") room.host.clear();
    }
    if (!room.id.empty() && std::all_of(room.id.begin(), room.id.end(), PlainLetter) && out.size() < 100) {
      ways.push_back(relay && relay->size() < 256 && std::all_of(relay->begin(), relay->end(), [](char c) { return PlainLetter(c) || c == ':'; }) ? *relay : std::string());
      out.push_back(std::move(room));
    }
  }
  return out;
}

// "2026-12-29", or with "T10:15:00Z" behind it, as Unix time; 0 for anything else. A day alone is its noon: the same day for
// nearly everybody.
i64 TimeOf(const std::string* text) {
  if (!text || (text->size() != 10 && text->size() < 20) || text->size() > 40) return 0;
  const auto number = [&](size_t at, size_t digits) {
    int n = 0;
    for (size_t i = at; i < at + digits; ++i) n = (*text)[i] >= '0' && (*text)[i] <= '9' && n >= 0 ? n * 10 + ((*text)[i] - '0') : -1;
    return n;
  };
  const int year = number(0, 4), month = number(5, 2), day = number(8, 2), hour = text->size() == 10 ? 12 : number(11, 2), minute = text->size() == 10 ? 0 : number(14, 2), second = text->size() == 10 ? 0 : number(17, 2);
  const std::chrono::year_month_day date{std::chrono::year(year), std::chrono::month(static_cast<unsigned>(month)), std::chrono::day(static_cast<unsigned>(day))};
  if (year < 0 || month < 0 || day < 0 || !date.ok() || hour < 0 || minute < 0 || second < 0) return 0;
  return i64{std::chrono::sys_days(date).time_since_epoch().count()} * 86400 + hour * 3600 + minute * 60 + second;
}

// A run on one of the server's leaderboards.
// It becomes part of an address and of a file's name.
std::string RunId(const std::string* id) {
  return id && id->size() <= 64 && std::all_of(id->begin(), id->end(), [](char c) { return PlainLetter(c) && c != '.' && c != '~'; }) ? *id : std::string();
}

launcher::LeaderboardRun RunOf(const JsonValue& from, const launcher::BoardAsk& ask, std::string course) {
  launcher::LeaderboardRun run{.courseId = std::move(course), .gameId = ask.gameId, .type = ask.type, .characterId = Shown(from.Text("rider"), 64), .character = {}, .time = Number(from, "time"), .points = static_cast<u32>(Number(from, "points")), .when = TimeOf(from.Text("received"))};
  if (Yes(from, "timeChallenge") && ask.type == launcher::BoardOf(launcher::EventType::TimeChallenge)) run.type = launcher::EventType::TimeChallenge;
  run.shared = !Yes(from, "me");
  run.player = Shown(from.Text("name"), 32);
  if (Yes(from, "old")) {
    const std::string* by = from.Text("version");  // not every server says it
    const std::string number = by ? online::VersionNumber(*by) : std::string();
    run.version = number.empty() ? "Old version" : "Version " + number;
  }
  run.place = static_cast<int>(std::min(Number(from, "place"), 1e9));
  run.onServer = RunId(from.Text("run"));
  return run;
}

const char* Explain(const std::string& word) {
  constexpr std::pair<std::string_view, const char*> kAll[] = {
      {"not_approved", "Discord didn't confirm it. Try signing in again."},
      {"discord", "Discord can't be reached. Try again later."},
      {"name_not_allowed", "This name can't be used."},
      {"name_taken", "Somebody has this name, or one very like it."},
      {"name_too_soon", "A name can be changed once in 30 days."},
      {"no_party", "There is no such party. It may be over, or full."},
      {"other_version", "They have another version of SSX Universe. Only the same version plays together."},
      {"server_full", "The server has no room for another party right now."},
      {"full", "The party is full."},
      {"struck", "It was taken off the leaderboards."},
      {"sign_in", "Sign in first. This server has no guests."},
      {"no_name", "Choose a name for your account first."},
      {"no_power", "The server doesn't let you do that."},
      {"staff", "They look after the server, and can't be put out."},
      {"no_rooms", "The server has no place for another room of this version."},
      {"offline", "The official server is offline. Try again later."},
      {"busy", "The server is busy. Try again in a minute."},
      {"too_many", "Too many tries. Wait a few minutes and try again."},
      {"no_look", "Nobody there had these pictures on."},
      {"no_run", "It isn't on the leaderboard any more."},
  };
  for (const auto& [known, text] : kAll) {
    if (word == known) return text;
  }
  return "Something went wrong on the server. Try again later.";
}

}  // namespace

std::optional<net::RelayTicket> ReadRelayTicket(const JsonValue* from, bool withAddress) { return ReadRelay(from, withAddress); }
const char* ExplainServer(const std::string& word) { return Explain(word); }

std::string KeptSession(const std::string& file, const std::string& server) {
  std::vector<u8> kept;
  if (file.empty() || !platform::PathExists(file) || !platform::ReadFile(file, kept)) return {};
  const auto plain = platform::Unprotect(kept);
  if (!plain) return {};
  const std::string text(plain->begin(), plain->end());
  const size_t line = text.find('\n');
  return line != std::string::npos && text.substr(0, line) == server ? text.substr(line + 1) : std::string();
}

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
  // The leaderboards by the address they are asked for on.
  struct Board {
    double asked = -1e9;
    bool came = false;
    std::vector<launcher::LeaderboardRun> runs;
    int of = 0;
  };
  std::map<std::string, Board> boards;
  bool boardAsked = false, boardsDown = false, boardsOffline = false, noName = false;  // one at a time
  bool sending = false, saidOtherVersion = false;
  double sendFrom = -1e9;  // not before
  std::optional<Sent> sent;
  std::string fetching;  // the run whose ghost the player waits for
  std::optional<Fetched> fetched;
  std::deque<Deleted> deleted;
  u32 lookSend = 0, lookGet = 0;  // the latest of each
  std::optional<std::string> lookSent;
  std::optional<std::vector<u8>> look;
  u32 looksAsked = 0;
  std::optional<Looks> looks;
  bool listAsked = false;
  double listFrom = -1e9;
  bool joins = false;  // a way into a party is being asked for
  std::optional<Ticket> ticket;
  std::string toldParty;
  About told;
  bool telling = false;
  double tellFrom = -1e9;
  double measureFrom = -1e9;  // of the thread that asks
  std::map<std::string, int> relayWays;  // ms there and back, by address; only for the few that the server names
  struct AsksDirect {
    Ticket ticket;
    std::string code, id;
    double since = 0.0;
  };
  std::optional<AsksDirect> asksDirect;  // until the player has said whether they want to
  std::string seatsOf;  // the party
  double seatsFrom = -1e9;
  double seatsAsked = -1e9;  // for the ones there are
  std::vector<Seat> seats;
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
    ForgetBoards();
    sending = listAsked = joins = telling = false;
    listFrom = -1e9;
  }
  void ForgetBoards() {  // they say which runs are the player's
    boards.clear();
    boardAsked = boardsDown = boardsOffline = noName = false;
    sendFrom = -1e9;
  }
  void Guest(std::string problem = {}) {
    ForgetBoards();
    view.account = {};
    view.account.problem = std::move(problem);
    view.parties.clear();
    view.hasParties = false;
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

  Answer Ask(const char* method, const char* path, std::string json, std::string whose, u64 most = kMostAnswer, bool file = false, bool wantsFile = false) {
    Answer out;
    platform::HttpAnswer got;
    std::string error;
    // It isn't cut off when it is called off: whether the server did it has to be known, to undo it.
    if (!setup.talk({.method = method, .url = setup.server + path, .json = std::move(json), .file = file, .session = std::move(whose), .build = setup.build}, {.most = most, .thisMachine = setup.thisMachine}, got, error)) {
      log::Warn("The official server can't be reached: {}", error);
      if (IsAboutPlaying(method, path)) IsOffline(false);
      return out;
    }
    if (wantsFile && got.status == 200) {  // whoever asked for it has to look what it is
      TakesThis({});
      out.kind = Answer::Kind::Fine;
      out.body = std::move(got.body);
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
    // It tells every version how it is doing, so an answer to that doesn't say that this one will do.
    if (std::string_view(path) != "/v1/status" || out.word == "wrong_version") TakesThis(out);
    if (out.word == "offline" || IsAboutPlaying(method, path)) IsOffline(out.word == "offline");
    out.body = std::move(got.body);
    return out;
  }
  // Its owner can switch online play off while the server runs; the leaderboards and the rest of an account may go on then, so
  // an answer about those doesn't say that it is on again.
  static bool IsAboutPlaying(std::string_view method, std::string_view path) {
    if (path == "/v1/me") return method == "GET";
    return path == "/v1/signin" || path == "/v1/join" || path == "/v1/ping" || path == "/v1/rooms" || path.starts_with("/v1/parties");
  }
  void IsOffline(bool offline) {
    const std::lock_guard lock(mutex);
    view.offline = offline;
  }
  // A testers' server takes only the newest build. Nobody is signed out by that, and a party goes on.
  void TakesThis(const Answer& a) {
    const std::lock_guard lock(mutex);
    view.wrongVersion = a.word == "wrong_version";
    view.wants = view.wrongVersion ? WantedVersion(a) : std::string();
  }
  static std::string WantedVersion(const Answer& a) {  // three numbers, or nothing
    const std::string wants = Shown(a.said.Text("wants"), 16);
    int dots = 0;
    for (size_t i = 0; i < wants.size(); ++i) {
      const bool digit = wants[i] >= '0' && wants[i] <= '9';
      if (!digit && (wants[i] != '.' || i == 0 || wants[i - 1] == '.' || i + 1 == wants.size())) return {};
      dots += !digit;
    }
    return dots == 2 ? wants : std::string();
  }
  static std::string Why(const Answer& a) {
    if (a.kind == Answer::Kind::NoServer) return kNoServer;
    if (a.word != "wrong_version") return Explain(a.word);
    const std::string wants = WantedVersion(a);
    return wants.empty() ? "Incorrect version. The server needs another one." : std::format("Incorrect version. The server needs {}.", wants);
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
      view.account.problem = "The sign-in that was kept can't be read on this computer. Sign in again here.";
      return;
    }
    session = KeptSession(setup.keepIn, setup.server);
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

  // For who isn't signed in, whether the server is there again.
  void IsItOn(const Stop& stop) {
    const Answer a = Ask("GET", "/v1/signin", {}, {});
    Show(stop, [&] {
      asked = Now();
      if (view.state != ServerView::State::Online) view.state = a.kind == Answer::Kind::Fine ? ServerView::State::Ready : ServerView::State::Unreachable;
    });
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
      me.problem = Why(a);
    } else {
      if (me.state == ServerAccount::State::SigningIn) me = {};
      view.state = ServerView::State::Unreachable;
      asked = Now();
    }
  }

  // One question about the leaderboards: a list of runs, or of maps with the best on each.
  void AskBoard(const Stop& stop, const std::string& path, const launcher::BoardAsk& ask, bool bests, const std::string& whose) {
    const Answer a = Ask("GET", path.c_str(), {}, whose);
    Board got;
    const JsonValue* list = a.kind == Answer::Kind::Fine ? a.said.Find(bests ? "boards" : "runs") : nullptr;
    const bool good = list && list->type == JsonValue::Type::Array;
    for (const JsonValue& v : good ? list->items : std::vector<JsonValue>{}) {
      if (got.runs.size() >= 1000) break;
      if (!bests) got.runs.push_back(RunOf(v, ask, ask.courseId));
      else if (const JsonValue* best = v.Find("best"); best && best->type == JsonValue::Type::Object) got.runs.push_back(RunOf(*best, ask, Shown(v.Text("course"), 64)));
    }
    got.of = static_cast<int>(std::min(Number(a.said, "of"), 1e9));
    got.came = true;
    Show(stop, [&] {
      boardAsked = false;
      if (Ended(a)) return;
      noName = a.word == "no_name";
      boardsDown = !good && !noName;
      boardsOffline = a.word == "offline";
      if (!good) return void(boards[path].asked = Now() - kBoardLasts + kBoardRetry);  // this one alone is asked for again soon
      got.asked = Now();
      boards[path] = std::move(got);
    });
  }

  void DeleteRun(const Stop& stop, const launcher::LeaderboardRun& run, const std::string& whose) {
    std::vector<std::string> ids;
    Answer a;
    if (!run.onServer.empty()) ids.push_back(run.onServer);
    else {
      a = Ask("GET", "/v1/runs/mine", {}, whose);
      const JsonValue* const list = a.kind == Answer::Kind::Fine ? a.said.Find("runs") : nullptr;
      for (const JsonValue& v : list && list->type == JsonValue::Type::Array ? list->items : std::vector<JsonValue>{}) {
        const auto event = EventOf(v.Text("event"));
        const auto is = [&](const char* name, const std::string& wanted) { return v.Text(name) && *v.Text(name) == wanted; };
        if (!event || launcher::BoardOf(*event) != launcher::BoardOf(run.type) || !is("course", run.courseId) || !is("game", run.gameId) || !is("rider", run.characterId)) continue;
        if (std::abs(Number(v, "time") - run.time) > 0.001 || static_cast<u32>(Number(v, "points")) != run.points) continue;
        if (std::string id = RunId(v.Text("id")); !id.empty()) ids.push_back(std::move(id));
      }
    }
    for (const std::string& id : ids) {
      a = Ask("DELETE", ("/v1/runs/" + id).c_str(), {}, whose);
      if (a.word == "no_run") a = {.kind = Answer::Kind::Fine};
      if (a.kind != Answer::Kind::Fine) break;
    }
    Show(stop, [&] {
      const bool fine = a.kind == Answer::Kind::Fine;
      // Gone at once from what is known, which is asked for again.
      for (auto& [path, board] : boards) {
        if (!fine || !board.came) continue;
        board.of -= static_cast<int>(std::erase_if(board.runs, [&](const launcher::LeaderboardRun& r) { return std::find(ids.begin(), ids.end(), r.onServer) != ids.end(); }));
        board.asked = Now() - kBoardLasts;
      }
      deleted.push_back({run, fine ? std::string() : Why(a)});
      Ended(a);
    });
  }

  void AskList(const Stop& stop, const std::string& whose) {
    const Answer a = Ask("GET", std::format("/v1/parties?compatibility={}", setup.version).c_str(), {}, whose), how = Ask("GET", "/v1/status", {}, {});
    std::vector<std::string> ways;
    std::vector<int> toHost;
    Show(stop, [&] {
      listAsked = false;
      listFrom = Now() + (a.kind == Answer::Kind::Fine ? kListEvery : kBoardRetry);
      if (Ended(a)) return;
      if (a.kind == Answer::Kind::NoServer || a.word == "offline" || a.word == "wrong_version") return void(view.state = ServerView::State::Unreachable);
      if (a.kind != Answer::Kind::Fine) return;
      view.state = ServerView::State::Online;
      view.hasParties = true;
      view.parties = ReadParties(a.said, ways);
      for (launcher::ListedRoom& r : view.parties) r.mine = r.mine && !view.account.name.empty() && r.owner == view.account.name;
      for (size_t i = 0; i < view.parties.size(); ++i) toHost.push_back(view.parties[i].ping), view.parties[i].ping = Whole(ways[i], toHost[i]);
      if (how.kind == Answer::Kind::Fine) view.playersOnline = static_cast<int>(std::min(Number(how.said, "players"), 1e6));
    });
    // Then how far it is to their relays, now and then.
    if (std::all_of(ways.begin(), ways.end(), [](const std::string& w) { return w.empty(); }) || Now() < measureFrom) return;
    measureFrom = Now() + kMeasureEvery;
    MeasureWays(stop, whose);
    Show(stop, [&] {
      if (view.parties.size() != ways.size()) return;
      for (size_t i = 0; i < ways.size(); ++i) view.parties[i].ping = Whole(ways[i], toHost[i]);
    });
  }

  // From this machine to a party's host by its relay; -1 if either part isn't known.
  int Whole(const std::string& relay, int toHost) const {
    const auto way = relayWays.find(relay);
    return way == relayWays.end() || way->second < 0 || toHost < 0 ? -1 : way->second + toHost;
  }

  // With tickets of the server's that are good for nothing else. It keeps this thread for a second.
  void MeasureWays(const Stop& stop, const std::string& whose) {
    const Answer a = Ask("POST", "/v1/ping", "{}", whose);
    struct Way {
      std::string address;
      platform::UdpSocket* socket;
      std::unique_ptr<net::RelayLine> line;
    };
    std::vector<Way> ways;
    constexpr size_t kMostRelays = 8;
    const JsonValue* const relays = a.kind == Answer::Kind::Fine ? a.said.Find("relays") : nullptr;
    for (const JsonValue& r : relays ? relays->items : std::vector<JsonValue>{}) {
      const std::optional<net::RelayTicket> ticket = ReadRelay(&r);
      const std::optional<platform::NetAddress> at = ticket && ways.size() < kMostRelays ? platform::ResolveAddress(ticket->address, net::kDefaultPort) : std::nullopt;
      std::unique_ptr<platform::UdpSocket> socket = at ? platform::OpenUdpSocket(0, setup.thisMachine) : nullptr;
      if (!socket) continue;
      platform::UdpSocket* const raw = socket.get();
      ways.push_back({ticket->address, raw, std::make_unique<net::RelayLine>(net::MakeUdpTransport(std::move(socket)), *at, *ticket, true)});
    }
    for (const double until = Now() + 1.0; !ways.empty() && Now() < until && !*stop;) {
      for (Way& w : ways) {
        u8 slot = 0;
        std::vector<u8> packet;
        w.line->Update(Now());
        while (w.line->Receive(slot, packet)) {}
      }
      ways[0].socket->Wait(ways.size() == 1 ? 0.01 : 0.002);  // the others are looked at in between
    }
    const std::lock_guard lock(mutex);
    for (const Way& w : ways) relayWays[w.address] = w.line->RoundTrip() ? static_cast<int>(*w.line->RoundTrip() * 1000.0 + 0.5) : -1;
  }

  // Into a party: by its code, by its name in the list, or the first with room if there is neither.
  // `room`: one that was just opened there for this player, with its code. `agreed`: they know that a direct one sees their address.
  void JoinParty(const Stop& stop, const std::string& code, std::string id, const std::string& whose, std::optional<Ticket> room = std::nullopt, bool agreed = false) {
    std::vector<std::string> tries{id};
    if (code.empty() && id.empty()) {
      tries.clear();
      const Answer list = Ask("GET", std::format("/v1/parties?compatibility={}", setup.version).c_str(), {}, whose);
      if (list.kind != Answer::Kind::Fine) return NoWayIn(stop, "Couldn't join a party", list);
      std::vector<std::string> ways;
      std::vector<launcher::ListedRoom> rooms = ReadParties(list.said, ways);
      std::erase_if(rooms, [](const launcher::ListedRoom& r) { return r.players >= r.most || r.direct; });  // nor one that they have to be asked about
      std::stable_partition(rooms.begin(), rooms.end(), [](const launcher::ListedRoom& r) { return !r.raceOn; });  // no waiting, if possible
      for (size_t i = 0; i < std::min<size_t>(rooms.size(), 3); ++i) tries.push_back(rooms[i].id);
      if (tries.empty()) {
        Show(stop, [&] { joins = false, said = Said{"No open party has room right now", {"Create one, and others can join you."}, {}}; });
        return;
      }
    }
    Answer a;
    for (const std::string& party : tries) {
      a = Ask("POST", "/v1/join", std::format("{{\"{}\":{},\"compatibility\":{}}}", party.empty() ? "code" : "party", JsonQuoted(party.empty() ? code : party), setup.version), whose);
      if (a.kind == Answer::Kind::Fine || a.kind == Answer::Kind::NoServer || (a.word != "full" && a.word != "no_party")) break;
    }
    auto relay = a.kind == Answer::Kind::Fine ? ReadRelay(a.said.Find("relay")) : std::nullopt;
    if (!relay) return NoWayIn(stop, "Couldn't join the party", a);
    std::string party = Shown(a.said.Text("party"), 64);
    if (!std::all_of(party.begin(), party.end(), PlainLetter)) party.clear();
    Show(stop, [&] {
      joins = false;
      Ticket got = room.value_or(Ticket{.listed = code.empty()});
      got.relay = std::move(*relay), got.party = std::move(party);
      for (const launcher::ListedRoom& r : view.parties) {
        if (r.id != got.party) continue;
        if (r.mine) got.mine = true;
        if (got.title.empty()) got.title = r.name;  // a room that no player hosts doesn't know its own
      }
      got.direct = Yes(a.said, "direct");
      got.rides = got.mine && !got.direct;
      if (!got.direct || got.mine || agreed) return void(ticket = std::move(got));
      asksDirect = AsksDirect{std::move(got), code, id, Now()};
      view.asksDirect = true;
    });
  }

  void CreateParty(const Stop& stop, bool listed, int most, const std::string& whose) {
    const Answer a = Ask("POST", "/v1/parties", std::format("{{\"compatibility\":{},\"most\":{}}}", setup.version, most), whose);
    auto relay = a.kind == Answer::Kind::Fine ? ReadRelay(a.said.Find("relay")) : std::nullopt;
    const std::string party = Shown(a.said.Text("party"), 64), token = Shown(a.said.Text("hostToken"), 200), code = launcher::SanitizeCode(Shown(a.said.Text("code"), 16));
    if (!relay || party.empty() || token.empty() || !std::all_of(party.begin(), party.end(), PlainLetter) || !std::all_of(token.begin(), token.end(), PlainLetter)) return NoWayIn(stop, "Couldn't create a party", a);
    Show(stop, [&] { joins = false, ticket = Ticket{.relay = std::move(*relay), .host = true, .party = party, .token = token, .code = code, .listed = listed, .most = most}; });
  }

  // A room of this player's on the server, which goes on without them. Where there is no place for one they host the party themself.
  void CreateOwnRoom(const Stop& stop, const launcher::ServerResult& what, const std::string& whose) {
    const char* const how = what.next == launcher::NextEvent::Host ? "pick" : what.next == launcher::NextEvent::VoteRandom ? "random" : "vote";
    const Answer a = Ask("POST", "/v1/rooms", std::format("{{\"mine\":true,\"compatibility\":{},\"game\":{},\"most\":{},\"next\":\"{}\",\"listed\":{},\"name\":{}}}", setup.version, JsonQuoted(what.gameId), what.most, how, what.listed, JsonQuoted(what.name)), whose);
    const std::string party = Shown(a.said.Text("party"), 64), code = launcher::SanitizeCode(Shown(a.said.Text("code"), 16));
    if (a.kind == Answer::Kind::Fine && !party.empty() && std::all_of(party.begin(), party.end(), PlainLetter)) {
      std::string title;
      Show(stop, [&] { title = what.name.empty() ? view.account.name + "'s room" : what.name; });
      return JoinParty(stop, {}, party, whose, Ticket{.code = code, .listed = what.listed, .most = what.most, .mine = true, .title = title});
    }
    if (a.kind == Answer::Kind::NoServer || (!a.word.empty() && a.word != "no_rooms" && a.word != "server_full" && a.word != "busy")) return NoWayIn(stop, "The room couldn't be opened", a);
    log::Info("SSX Online: the server has no place for a room, so this player hosts the party");
    CreateParty(stop, what.listed, std::min(what.most, launcher::kMostServerPlayers), whose);
  }

  // For those with powers. `title`: what to say if it doesn't work.
  void Tend(const Stop& stop, const std::string& path, const std::string& json, const std::string& title, const std::string& whose) {
    const Answer a = Ask("POST", path.c_str(), json, whose);
    Show(stop, [&] {
      seatsFrom = -1e9;
      if (Ended(a) || a.kind == Answer::Kind::Fine) return;
      said = Said{title, {a.word == "bad_request" ? std::string("They may have just left.") : Why(a)}, {}};
    });
  }

  void NoWayIn(const Stop& stop, const char* title, const Answer& a) {
    Show(stop, [&] {
      joins = false;
      const bool guest = a.word == "sign_in" && session.empty();  // nobody was signed out
      if (guest || !Ended(a)) said = Said{title, {Why(a)}, {}};
    });
  }

  void SendAbout(const Stop& stop, const Ticket& party, const About& about) {
    const Answer a = Ask("POST", ("/v1/parties/" + party.party + "/about").c_str(),
                         std::format("{{\"listed\":{},\"open\":{},\"game\":{},\"course\":{},\"event\":{},\"most\":{},\"race\":{},\"computers\":{},\"modifiers\":{},\"name\":{}{}}}", about.listed, about.open, JsonQuoted(about.gameId), JsonQuoted(about.courseId),
                                     JsonQuoted(about.event), about.most, about.raceOn, about.computers, about.modifiers, JsonQuoted(about.name), about.ping < 0 ? std::string() : std::format(",\"ping\":{}", about.ping)), party.token);
    Show(stop, [&] {
      telling = false;
      const bool later = a.kind == Answer::Kind::NoServer || a.word == "too_many" || a.word == "busy";
      tellFrom = Now() + (later ? kTellAgain : kTellEvery);
      if (later) toldParty.clear();
    });
  }

  void RemovePlayer(const Stop& stop, const Ticket& party, int slot, const std::string& name) {
    const Answer a = Ask("POST", ("/v1/parties/" + party.party + "/remove").c_str(), std::format("{{\"slot\":{}}}", slot), party.token);
    if (a.kind == Answer::Kind::Fine || a.word == "bad_request") return;  // the latter: they have just left by themselves
    Show(stop, [&] { said = Said{std::format("{} couldn't be removed", name), {Why(a)}, {}}; });
  }

  void SendRun(const Stop& stop, const std::string& name, std::string ghost, const std::string& whose) {
    const Answer a = Ask("POST", "/v1/runs", std::move(ghost), whose, kMostAnswer, true);
    constexpr std::string_view kForGood[] = {"twice", "struck", "not_better", "not_counted", "other_version", "deleted", "not_a_ghost", "bad_request", "not_allowed"};
    const bool done = a.kind == Answer::Kind::Fine || std::find(std::begin(kForGood), std::end(kForGood), a.word) != std::end(kForGood);
    if (a.kind == Answer::Kind::Fine) log::Info("The run {} is on the server, and is shown once it is checked", name);
    Show(stop, [&] {
      sending = false;
      if (Ended(a)) return;
      if (a.word == "struck") said = Said{"A run wasn't taken", {Why(a)}, {}};
      if (a.word == "other_version" && !std::exchange(saidOtherVersion, true)) said = Said{"A run wasn't taken", {"The server has another version of how this game rides.", "Your run stays on this computer."}, {}};
      if (done) sent = Sent{name, a.kind == Answer::Kind::Fine};
      else sendFrom = Now() + kSendRetry;
    });
  }

  void SignIn(const Stop& stop) {
    const auto failed = [&](std::string why) { Show(stop, [&] { Guest(std::move(why)); }); };
    const Answer how = Ask("GET", "/v1/signin", {}, {});
    if (*stop) return;
    if (how.kind != Answer::Kind::Fine) return failed(Why(how));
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
      if (a.word == "not_invited") {  // a server for testers: their own id is what whoever runs it needs
        const std::string id = Shown(a.said.Text("discord"), 24);
        const bool digits = !id.empty() && std::all_of(id.begin(), id.end(), [](char c) { return c >= '0' && c <= '9'; });
        said = Said{"You aren't invited yet", {"This server is for invited testers."}, {}, digits ? id : std::string()};
        if (digits) said->lines.insert(said->lines.end(), {"To become one, send whoever runs it your Discord ID:", id});
        return Guest("Your Discord account isn't invited to this server.");
      }
      if (!good) return Guest(Why(a));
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
  ServerView view = shared_->view;
  view.account.kept = !shared_->session.empty();
  view.guests = shared_->setup.guests;
  return view;
}

std::optional<AccountLink::Said> AccountLink::TakeSaid() {
  const std::lock_guard lock(shared_->mutex);
  return std::exchange(shared_->said, std::nullopt);
}

std::string AccountLink::TakeLink() {
  const std::lock_guard lock(shared_->mutex);
  return std::exchange(shared_->link, {});
}

launcher::OnlineBoards AccountLink::LookAt(const launcher::BoardAsk& ask) {
  using Boards = launcher::OnlineBoards;
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  Boards out{.state = Boards::State::SignIn, .ask = ask};
  if (s.session.empty() || s.view.account.state == ServerAccount::State::Banned) return out;
  const std::string about = std::format("game={}&event={}{}", InAddress(ask.gameId), EventWord(launcher::BoardOf(ask.type)), ask.riderId.empty() ? std::string() : "&rider=" + InAddress(ask.riderId));
  const std::string bests = "/v1/boards?" + about, runs = "/v1/boards/runs?course=" + InAddress(ask.courseId) + "&" + about;
  for (const std::string& path : {runs, bests}) {
    const auto known = s.boards.find(path);
    if (s.boardAsked || ask.courseId.empty() || (known != s.boards.end() && Now() - known->second.asked < kBoardLasts)) continue;
    s.boardAsked = true;
    s.boards[path].asked = Now();
    s.Add([path, ask, isBests = path == bests, whose = s.session](Shared& t, const Stop& stop) { t.AskBoard(stop, path, ask, isBests, whose); });
  }
  if (const auto b = s.boards.find(bests); b != s.boards.end()) out.bests = b->second.runs;
  if (const auto r = s.boards.find(runs); r != s.boards.end() && r->second.came) out.loaded = true, out.runs = r->second.runs, out.of = r->second.of;
  const bool any = std::any_of(s.boards.begin(), s.boards.end(), [](const auto& b) { return b.second.came; });
  out.wrongVersion = s.view.wrongVersion;
  out.offline = s.boardsOffline;
  // What came before still holds when the server can't be asked just now.
  if (!s.noName) out.state = s.boardsDown && !out.loaded ? Boards::State::Unreachable : any ? Boards::State::Ready : Boards::State::Loading;
  return out;
}

bool AccountLink::SignedIn() const {
  const std::lock_guard lock(shared_->mutex);
  const ServerAccount::State state = shared_->view.account.state;
  return !shared_->session.empty() && state != ServerAccount::State::Banned && state != ServerAccount::State::NeedsName && state != ServerAccount::State::SigningIn;
}

bool AccountLink::CanSend() const {
  if (!SignedIn()) return false;
  const std::lock_guard lock(shared_->mutex);
  const Shared& s = *shared_;
  return !s.sending && !s.sent && Now() >= s.sendFrom;
}

void AccountLink::Send(std::string name, std::vector<u8> ghost) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  if (s.session.empty()) return;
  s.sending = true;
  s.Add([name = std::move(name), ghost = std::string(ghost.begin(), ghost.end()), whose = s.session](Shared& t, const Stop& stop) { t.SendRun(stop, name, ghost, whose); });
}

void AccountLink::Fetch(const std::string& run) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  s.fetched.reset();
  s.fetching = run;
  if (s.session.empty() || run.empty()) {
    s.fetched = Fetched{run, {}, "Sign in to get it."};
    return;
  }
  s.Add([run, whose = s.session](Shared& t, const Stop& stop) {
    Shared::Answer a = t.Ask("GET", std::format("/v1/runs/{}/ghost", run).c_str(), {}, whose, kMostGhost, false, true);
    t.Show(stop, [&] {
      if (t.fetching != run) return;
      t.fetching.clear();
      t.fetched = Fetched{run, {}, {}};
      if (a.kind == Shared::Answer::Kind::Fine) t.fetched->ghost.assign(a.body.begin(), a.body.end());
      else t.fetched->problem = Shared::Why(a);
      t.Ended(a);
    });
  });
}

std::optional<AccountLink::Fetched> AccountLink::TakeFetched() {
  const std::lock_guard lock(shared_->mutex);
  return std::exchange(shared_->fetched, std::nullopt);
}

void AccountLink::Delete(const launcher::LeaderboardRun& run) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  if (s.session.empty()) return s.deleted.push_back({run, "Sign in to delete it online."});
  s.Add([run, whose = s.session](Shared& t, const Stop& stop) { t.DeleteRun(stop, run, whose); });
}

std::optional<AccountLink::Deleted> AccountLink::TakeDeleted() {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  if (s.deleted.empty()) return std::nullopt;
  Deleted first = std::move(s.deleted.front());
  s.deleted.pop_front();
  return first;
}

std::optional<AccountLink::Sent> AccountLink::TakeSent() {
  const std::lock_guard lock(shared_->mutex);
  return std::exchange(shared_->sent, std::nullopt);
}

std::string AccountLink::EventName(launcher::EventType type) { return EventWord(type); }

void AccountLink::ListParties() {
  if (!SignedIn()) return;
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  if (s.view.account.state != ServerAccount::State::SignedIn || s.listAsked || Now() < s.listFrom) return;
  s.listAsked = true;
  s.Add([whose = s.session](Shared& t, const Stop& stop) { t.AskList(stop, whose); });
}

std::optional<AccountLink::Ticket> AccountLink::TakeTicket() {
  const std::lock_guard lock(shared_->mutex);
  return std::exchange(shared_->ticket, std::nullopt);
}

void AccountLink::Tell(const Ticket& party, const About& about) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  if (s.telling || Now() < s.tellFrom || (s.toldParty == party.party && s.told == about)) return;
  s.telling = true, s.toldParty = party.party, s.told = about;
  s.Add([party, about](Shared& t, const Stop& stop) { t.SendAbout(stop, party, about); });
}

void AccountLink::Remove(const Ticket& party, int slot, const std::string& name) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  s.Add([party, slot, name](Shared& t, const Stop& stop) { t.RemovePlayer(stop, party, slot, name); });
}

std::vector<AccountLink::Seat> AccountLink::Seats(const Ticket& party) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  if (s.seatsOf != party.party) s.seatsOf = party.party, s.seats.clear(), s.seatsFrom = s.seatsAsked = -1e9;
  if (party.party.empty() || s.session.empty() || Now() < s.seatsFrom) return s.seats;
  s.seatsFrom = Now() + kSeatsEvery;
  s.Add([party = party.party, whose = s.session](Shared& t, const Stop& stop) {
    const double asked = Now();
    const Shared::Answer a = t.Ask("GET", ("/v1/parties/" + party + "/players").c_str(), {}, whose);
    t.Show(stop, [&] {
      const JsonValue* const list = a.kind == Shared::Answer::Kind::Fine ? a.said.Find("players") : nullptr;
      if (list && t.seatsOf == party) {
        t.seats.clear(), t.seatsAsked = asked;
        for (const JsonValue& p : list->items) {
          if (Number(p, "slot") < 256.0 && t.seats.size() < 64) t.seats.push_back({static_cast<int>(Number(p, "slot")), Shown(p.Text("name"), 32), TagOf(p.Find("tags")), Shown(p.Text("account"), 64)});
        }
      }
      t.Ended(a);
    });
  });
  return s.seats;
}

double AccountLink::SeatsAge() const {
  const std::lock_guard lock(shared_->mutex);
  return Now() - shared_->seatsAsked;
}

void AccountLink::Staff(const Ticket& party, const std::string& what, int slot, const std::string& name) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  if (party.party.empty() || s.session.empty()) return;
  const std::string json = what == "close" ? std::string(R"({"do":"close"})") : std::format("{{\"do\":{},\"slot\":{}}}", JsonQuoted(what), slot);
  const std::string title = what == "close" ? "The party couldn't be closed" : what == "hide" ? std::format("What {} painted couldn't be hidden", name) : std::format("{} couldn't be removed", name);
  s.Add([path = "/v1/parties/" + party.party + "/staff", json, title, whose = s.session](Shared& t, const Stop& stop) { t.Tend(stop, path, json, title, whose); });
}

void AccountLink::Order(const Ticket& party, const std::string& what, const std::string& courseId, launcher::EventType event, int slot) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  if (party.party.empty() || s.session.empty()) return;
  const std::string json = what == "pick" ? std::format("{{\"do\":\"pick\",\"course\":{},\"event\":{}}}", JsonQuoted(courseId), JsonQuoted(EventWord(event))) : what == "give" ? std::format("{{\"do\":\"give\",\"slot\":{}}}", slot) : std::format("{{\"do\":{}}}", JsonQuoted(what));
  s.Add([path = "/v1/parties/" + party.party + "/room", json, whose = s.session](Shared& t, const Stop& stop) { t.Tend(stop, path, json, "The room didn't do that", whose); });
}

void AccountLink::SendLook(const Ticket& party, const std::string& what, std::vector<u8> packed) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  const u32 number = ++s.lookSend;
  s.lookSent.reset();
  if (s.session.empty() || party.party.empty()) return void(s.lookSent = "sign_in");
  s.Add([number, path = std::format("/v1/parties/{}/look?slot={}", party.party, party.relay.slot), what, packed = std::string(packed.begin(), packed.end()), whose = s.session](Shared& t, const Stop& stop) {
    const Shared::Answer a = packed.empty() ? t.Ask("DELETE", path.c_str(), {}, whose) : t.Ask("POST", (path + "&of=" + InAddress(what)).c_str(), packed, whose, kMostAnswer, true);
    t.Show(stop, [&] {
      if (t.lookSend == number) t.lookSent = a.kind == Shared::Answer::Kind::Fine ? std::string() : a.kind == Shared::Answer::Kind::NoServer ? "no_server" : a.word.empty() ? "refused" : a.word;
      t.Ended(a);
    });
  });
}

std::optional<std::string> AccountLink::TakeLookSent() {
  const std::lock_guard lock(shared_->mutex);
  return std::exchange(shared_->lookSent, std::nullopt);
}

void AccountLink::GetLook(const Ticket& party, u8 slot) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  const u32 number = ++s.lookGet;
  s.look.reset();
  if (s.session.empty() || party.party.empty()) return void(s.look.emplace());
  s.Add([number, path = std::format("/v1/parties/{}/looks/{}", party.party, slot), whose = s.session](Shared& t, const Stop& stop) {
    const Shared::Answer a = t.Ask("GET", path.c_str(), {}, whose, kMostLook, false, true);
    t.Show(stop, [&] {
      if (t.lookGet == number) t.look = a.kind == Shared::Answer::Kind::Fine ? std::vector<u8>(a.body.begin(), a.body.end()) : std::vector<u8>();
      t.Ended(a);
    });
  });
}

std::optional<std::vector<u8>> AccountLink::TakeLook() {
  const std::lock_guard lock(shared_->mutex);
  return std::exchange(shared_->look, std::nullopt);
}

void AccountLink::ListLooks(const Ticket& party) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  const u32 number = ++s.looksAsked;
  s.looks.reset();
  if (s.session.empty() || party.party.empty()) return;
  s.Add([number, path = std::format("/v1/parties/{}/looks", party.party), whose = s.session](Shared& t, const Stop& stop) {
    const Shared::Answer a = t.Ask("GET", path.c_str(), {}, whose);
    t.Show(stop, [&] {
      const JsonValue* const said = a.kind == Shared::Answer::Kind::Fine ? a.said.Find("looks") : nullptr;
      if (t.looksAsked == number && said && said->type == JsonValue::Type::Array) {
        t.looks.emplace();
        for (const JsonValue& look : said->items) {
          const double slot = Number(look, "slot");
          if (const std::string* hash = look.Text("hash"); hash && hash->size() == 64 && slot < 256.0) t.looks->emplace_back(static_cast<u8>(slot), *hash);
        }
      }
      t.Ended(a);
    });
  });
}

std::optional<AccountLink::Looks> AccountLink::TakeLooks() {
  const std::lock_guard lock(shared_->mutex);
  return std::exchange(shared_->looks, std::nullopt);
}

void AccountLink::Report(const Ticket& party, const std::string& what, std::vector<u8> packed, const std::string& name) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  if (s.session.empty() || party.party.empty()) return;
  s.Add([path = std::format("/v1/parties/{}/report?of={}", party.party, InAddress(what)), packed = std::string(packed.begin(), packed.end()), name, whose = s.session](Shared& t, const Stop& stop) {
    const Shared::Answer a = t.Ask("POST", path.c_str(), packed, whose, kMostAnswer, true);
    t.Show(stop, [&] {
      if (a.kind == Shared::Answer::Kind::Fine) t.said = Said{"Reported", {std::format("Whoever runs the server will look at what {} painted.", name), "You don't see it in this party any more."}, {}};
      else t.said = Said{"It couldn't be reported", {a.word == "too_many" ? "You have reported enough for today. Try again tomorrow." : Shared::Why(a), "You don't see it in this party any more, though."}, {}};
      t.Ended(a);
    });
  });
}

void AccountLink::ReportChat(const Ticket& party, const std::string& whose, const std::string& text, const std::vector<std::string>& before, const std::string& name) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  if (s.session.empty() || party.party.empty() || whose.empty()) return;
  std::string json = std::format("{{\"account\":{},\"text\":{}", JsonQuoted(whose), JsonQuoted(text));
  for (size_t i = 0; i < before.size(); ++i) json += (i == 0 ? ",\"before\":[" : ",") + JsonQuoted(before[i]);
  json += before.empty() ? "}" : "]}";
  s.Add([path = "/v1/parties/" + party.party + "/report-chat", json, name, session = s.session](Shared& t, const Stop& stop) {
    const Shared::Answer a = t.Ask("POST", path.c_str(), json, session);
    t.Show(stop, [&] {
      if (a.kind == Shared::Answer::Kind::Fine) t.said = Said{"Reported", {std::format("Whoever runs the server will look at what {} wrote.", name)}, {}};
      else t.said = Said{"It couldn't be reported", {a.word == "too_many" ? "You have reported enough for today. Try again tomorrow." : a.word == "bad_request" ? "The server didn't take it." : Shared::Why(a), "You can mute them under Room settings."}, {}};
      t.Ended(a);
    });
  });
}

void AccountLink::Look() { LookNow(true); }
void AccountLink::KeepLooking() { LookNow(false); }

void AccountLink::LookNow(bool opened) {
  Shared& s = *shared_;
  const std::lock_guard lock(s.mutex);
  // For who isn't signed in only whether the server is on, so that they needn't try to sign in to find out (ADR 0012).
  const bool failed = s.view.offline || s.view.state == ServerView::State::Unreachable;
  if (!opened && !failed) return;
  if (s.view.account.state == ServerAccount::State::SigningIn || s.view.state == ServerView::State::Connecting) return;
  if (!(opened && failed) && Now() - s.asked < kAskAgain) return;
  s.asked = Now();
  if (opened && (failed || (!s.session.empty() && s.view.state != ServerView::State::Online))) s.view.state = ServerView::State::Connecting;
  s.Add([guest = s.session.empty()](Shared& t, const Stop& stop) { guest ? t.IsItOn(stop) : t.WhoAmI(stop); });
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
    case ServerAction::CreateParty:
      if (s.joins || whose.empty()) return;
      s.joins = true;
      if (what.room) return s.Add([whose, what](Shared& t, const Stop& stop) { t.CreateOwnRoom(stop, what, whose); });
      s.Add([whose, listed = what.listed, most = what.most](Shared& t, const Stop& stop) { t.CreateParty(stop, listed, most, whose); });
      return;
    case ServerAction::QuickMatch:
    case ServerAction::JoinParty:
    case ServerAction::JoinCode:
      if (s.joins || (whose.empty() && what.action != ServerAction::JoinCode)) return;  // a guest needs a code
      s.joins = true;
      s.Add([whose, code = what.action == ServerAction::JoinCode ? what.code : std::string(), id = what.action == ServerAction::JoinParty ? what.partyId : std::string()](Shared& t, const Stop& stop) { t.JoinParty(stop, code, id, whose); });
      return;
    case ServerAction::JoinDirect:
    case ServerAction::DropDirect: {
      s.view.asksDirect = false;
      std::optional<Shared::AsksDirect> was = std::exchange(s.asksDirect, std::nullopt);
      if (!was || what.action == ServerAction::DropDirect || s.joins) return;
      if (Now() - was->since < kDirectLasts) return void(s.ticket = std::move(was->ticket));
      s.joins = true;
      s.Add([whose, was = std::move(*was)](Shared& t, const Stop& stop) { t.JoinParty(stop, was.code, was.id, whose, std::nullopt, true); });
      return;
    }
    case ServerAction::Refresh:
      s.asked = s.listFrom = -1e9;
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
          if (a.kind != Shared::Answer::Kind::Fine) return void(t.view.account.problem = Shared::Why(a));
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
          if (a.kind != Shared::Answer::Kind::Fine) return void(t.view.account.problem = Shared::Why(a));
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
