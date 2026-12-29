// A room of SSX Online's official server: a party's host that doesn't ride, without a window, a sound, a game's files or anything
// written to a disk. The server starts one for each room and talks to it in lines (docs/plans/dedicated-rooms.md).
#include "keeper.h"

#include "ssx/core/log.h"
#include "ssx/net/relay.h"

#include <charconv>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <mutex>
#include <random>
#include <sstream>
#include <thread>

namespace {

using namespace ssx;

constexpr size_t kLongestLine = 400;

double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// What the server says, read on a thread of its own as that waits. Nobody waits for the thread: it may still be reading at the end.
struct Lines {
  std::mutex mutex;
  std::vector<std::string> said;
  bool over = false;
};
Lines& Said() {
  static Lines* lines = new Lines;
  return *lines;
}

void ReadLines() {
  for (std::string line; std::getline(std::cin, line);) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.size() > kLongestLine) continue;
    const std::lock_guard lock(Said().mutex);
    if (Said().said.size() < 100) Said().said.push_back(std::move(line));
  }
  const std::lock_guard lock(Said().mutex);
  Said().over = true;
}

template <class T>
bool Hex(std::string_view text, T& out) {
  const auto [at, error] = std::from_chars(text.data(), text.data() + text.size(), out, 16);
  return error == std::errc() && at == text.data() + text.size() && text.size() == sizeof(T) * 2;
}

bool HexKey(std::string_view text, std::array<u8, 32>& key) {
  bool good = text.size() == key.size() * 2;
  for (size_t i = 0; good && i < key.size(); ++i) good = Hex(text.substr(i * 2, 2), key[i]);
  return good;
}

std::vector<std::string> Words(const std::string& line) {
  std::istringstream in(line);
  std::vector<std::string> words;
  for (std::string w; in >> w;) words.push_back(std::move(w));
  return words;
}

// "ticket <address:port> <connection> <sendKey> <receiveKey>"
std::optional<net::RelayTicket> TicketOf(const std::vector<std::string>& w) {
  net::RelayTicket t;
  if (w.size() < 5 || w[0] != "ticket" || !Hex(w[2], t.connection) || !HexKey(w[3], t.sendKey) || !HexKey(w[4], t.receiveKey)) return std::nullopt;
  t.address = w[1];
  return t;
}

void Say(const std::string& line) {
  std::fputs((line + "\n").c_str(), stdout);
  std::fflush(stdout);
}

int Fail(const char* why) {
  std::fprintf(stderr, "%s\n", why);
  return 1;
}

}  // namespace

int main(int argc, char** argv) {
  const std::vector<std::string> args(argv + 1, argv + argc);
  if (args.size() == 1 && args[0] == "--version") return Say(std::format("party {}", online::kPartyVersion)), 0;
  std::string game = "ssx3";
  int most = 6;
  online::NextPick next = online::NextPick::Vote;
  for (size_t i = 0; i < args.size(); i += 2) {
    if (i + 1 == args.size()) return Fail("an option without its value");
    const std::string &name = args[i], &value = args[i + 1];
    if (name == "--game") {
      if (std::find(room::AllGames().begin(), room::AllGames().end(), value) == room::AllGames().end()) return Fail("no such game");
      game = value;
    } else if (name == "--most") {
      const auto [at, error] = std::from_chars(value.data(), value.data() + value.size(), most);
      if (error != std::errc() || at != value.data() + value.size() || most < 2 || most > online::Party::kMostPlayers - 1) return Fail("--most is out of range");
    } else if (name == "--next") {
      if (value == "vote") next = online::NextPick::Vote;
      else if (value == "random") next = online::NextPick::VoteRandom;
      else if (value == "pick") next = online::NextPick::Host;
      else return Fail("--next is vote, random or pick");
    } else return Fail("an unknown option");
  }
  log::SetSink([](log::Level, std::string_view) {});  // players' names are in it

  std::string first;
  if (!std::getline(std::cin, first)) return 0;
  const std::optional<net::RelayTicket> ticket = TicketOf(Words(first));
  if (!ticket) return Fail("no ticket");
  const std::optional<platform::NetAddress> at = platform::ResolveAddress(ticket->address, 0);
  if (!at || at->port == 0) return Fail("the relay's address can't be found");
  std::unique_ptr<platform::UdpSocket> opened = platform::OpenUdpSocket(0, at->ip >> 24 == 127);
  if (!opened) return Fail("no network");
  platform::UdpSocket& socket = *opened;  // the line keeps it
  const auto line = std::make_shared<net::RelayLine>(net::MakeUdpTransport(std::move(opened)), *at, *ticket);
  line->Update(Now());
  const std::unique_ptr<online::Party> party = online::Party::Host(net::MakeRelayTransport(line), "Server room", online::PartyCompatibility());
  room::Keeper keeper(*party, game, most, next, std::random_device{}());
  std::thread(ReadLines).detach();

  bool ready = false;
  std::string told;
  double toldAt = -1e9;
  for (;;) {
    socket.Wait(0.01);  // what came is passed on at once
    const double now = Now();
    line->Update(now);
    party->Update(now);
    for (const u8 slot : line->TakeGone()) party->Drop(net::RelayAddress(slot));
    if (line->Ended() != net::RelayLine::End::None) return Fail("the relay ended it");
    if (party->GetStage() == online::Party::Stage::Closed) return Fail("the party closed");
    std::vector<std::string> said;
    bool stop = false;
    {
      const std::lock_guard lock(Said().mutex);
      said.swap(Said().said);
      stop = Said().over;
    }
    for (const std::string& l : said) {
      const std::vector<std::string> w = Words(l);
      if (w.empty()) continue;
      if (w[0] == "pick" && w.size() >= 3) {
        if (!keeper.Pick(w[1], w[2])) std::fputs("no such course or event\n", stderr);
      } else if (w[0] == "start") keeper.Start();
      else if (w[0] == "end") keeper.End();
      else if (w[0] == "stop") stop = true;
    }
    if (stop) return 0;  // the party tells the others as it goes, and the line the relay
    keeper.Update(now);
    if (!ready && line->RoundTrip()) ready = true, Say("ready");
    if (std::string about = "about " + keeper.About(); ready && about != told && now - toldAt >= 1.0) Say(about), told = std::move(about), toldAt = now;
  }
}
