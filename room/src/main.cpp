// A room of SSX Online's official server: a party's host that doesn't ride, without a window, a sound, a game's files or anything
// written to a disk. The server starts one for each room and talks to it in lines (docs/plans/dedicated-rooms.md).
#include "running.h"

#include "ssx/core/log.h"

#include <charconv>
#include <cstdio>
#include <format>
#include <iostream>
#include <mutex>
#include <sstream>
#include <thread>

namespace {

using namespace ssx;

constexpr size_t kLongestLine = 400;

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

int Fail(const std::string& why) {
  std::fprintf(stderr, "%s\n", why.c_str());
  return 1;
}

}  // namespace

int main(int argc, char** argv) {
  const std::vector<std::string> args(argv + 1, argv + argc);
  if (args.size() == 1 && args[0] == "--version") return Say(std::format("party {}", online::kPartyVersion)), 0;
  room::Setup setup;
  if (const std::string wrong = room::ReadSetup(args, setup); !wrong.empty()) return Fail(wrong);
  log::SetSink([](log::Level, std::string_view) {});  // players' names are in it

  std::string first;
  if (!std::getline(std::cin, first)) return 0;
  const std::optional<net::RelayTicket> ticket = TicketOf(Words(first));
  if (!ticket) return Fail("no ticket");
  std::string why;
  const std::unique_ptr<room::Room> room = room::Room::Open(*ticket, setup, why);
  if (!room) return Fail(why);
  std::thread(ReadLines).detach();

  bool ready = false;
  std::string told;
  double toldAt = -1e9;
  room::Keeper::Listing listed = room->HowListed();
  while (room->Update()) {
    std::vector<std::string> said;
    bool stop = false;
    {
      const std::lock_guard lock(Said().mutex);
      said.swap(Said().said);
      stop = Said().over;
    }
    for (const std::string& line : said) {
      if (line == "stop") stop = true;
      else if (room->Order(line) && line.starts_with("chat")) Say(room->ChatPasses() ? "chat 1" : "chat 0");  // a room that says nothing is too old for it
      // What isn't known is left alone.
    }
    if (stop) return 0;  // the party tells the others as it goes, and the line the relay
    if (!ready && room->Ready()) ready = true, Say("ready");
    const double now = room::Now();
    if (std::string about = "about " + room->About(); ready && about != told && now - toldAt >= 1.0) Say(about), told = std::move(about), toldAt = now;
    if (const room::Keeper::Listing how = room->HowListed(); ready && how != listed && now - toldAt >= 1.0) {
      Say(std::format("settings {} {} {}", how.most, how.open ? 1 : 0, how.listed == online::Listed::Unknown ? "-" : how.listed == online::Listed::Yes ? "1" : "0"));
      listed = how, toldAt = now;
    }
  }
  return Fail(room->Why());
}
