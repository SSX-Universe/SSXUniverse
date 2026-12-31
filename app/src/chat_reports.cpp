#include "chat_reports.h"

#include <algorithm>

namespace ssx::app {

void ChatReports::Update(const std::vector<online::Party::Line>& chat, const std::vector<Player>& players, const std::vector<AccountLink::Seat>& seats, double asked, double now) {
  if ((chat.empty() ? 0 : chat.back().number) < seen_) Clear();  // another party
  // Who has left, or is somebody else by now, is forgotten; what they said keeps the account it has.
  std::erase_if(known_, [&](const auto& k) { return std::none_of(players.begin(), players.end(), [&](const Player& p) { return p.id == k.first && p.name == k.second.name; }); });
  std::erase_if(waiting_, [&](const auto& w) { return !known_.contains(w.second); });
  for (const Player& p : players) {
    if (p.me) continue;
    Known& who = known_.try_emplace(p.id, Known{p.name, {}, now}).first->second;
    if (!who.account.empty() || asked < who.since) continue;
    // Who has just come in again can be in the list twice, as the same account.
    std::string found;
    bool one = p.slot >= 0 || std::count_if(players.begin(), players.end(), [&](const Player& other) { return other.name == p.name; }) == 1;
    for (const AccountLink::Seat& s : seats) {
      if (p.slot >= 0 ? s.slot != p.slot : s.name != p.name) continue;
      if (!found.empty() && found != s.account) one = false;
      found = s.account;
    }
    if (one) who.account = found;
  }
  bool changed = false;
  for (const online::Party::Line& l : chat) {
    if (l.number <= seen_) continue;
    seen_ = l.number, changed = true;
    if (known_.contains(l.from)) waiting_[l.number] = l.from;
  }
  for (auto w = waiting_.begin(); w != waiting_.end();) {
    const Known& who = known_.at(w->second);
    if (who.account.empty()) {
      ++w;
      continue;
    }
    accounts_[w->first] = who.account, changed = true;
    w = waiting_.erase(w);
  }
  if (!changed) return;
  const u32 oldest = chat.empty() ? seen_ + 1 : chat.front().number;
  std::erase_if(accounts_, [&](const auto& a) { return a.first < oldest; });
  std::erase_if(waiting_, [&](const auto& w) { return w.first < oldest; });
  messages_.clear();
  for (const online::Party::Line& l : chat) {
    const auto account = accounts_.find(l.number);
    if (account == accounts_.end()) continue;
    Message m{.number = l.number, .name = l.name, .account = account->second, .text = l.text};
    for (const Message& earlier : messages_) {
      if (earlier.account == m.account) m.before.push_back(earlier.text);
    }
    if (m.before.size() > kMostBefore) m.before.erase(m.before.begin(), m.before.end() - static_cast<std::ptrdiff_t>(kMostBefore));
    messages_.push_back(std::move(m));
  }
}

std::optional<ChatReports::Message> ChatReports::Find(u32 number) const {
  for (const Message& m : messages_) {
    if (m.number == number) return m;
  }
  return std::nullopt;
}

}  // namespace ssx::app
