#include "test_framework.h"

#include "../app/src/discord_status.h"
#include "ssx/core/json.h"

#include <chrono>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace ssx;

namespace {

// Discord, as far as the program sees it.
struct Pretend {
  std::mutex mutex;
  std::vector<std::pair<u32, std::string>> said;
  std::vector<u8> answers;
  int opened = 0;
  bool gone = false;  // it was closed

  static std::vector<u8> Message(u32 op, const std::string& json) {
    std::vector<u8> out(8 + json.size());
    const u32 size = static_cast<u32>(json.size());
    out[0] = static_cast<u8>(op), out[4] = static_cast<u8>(size), out[5] = static_cast<u8>(size >> 8);
    std::memcpy(out.data() + 8, json.data(), json.size());
    return out;
  }
  void Answer(u32 op, const std::string& json) {
    const std::vector<u8> m = Message(op, json);
    answers.insert(answers.end(), m.begin(), m.end());
  }
};

class Line final : public platform::LocalPipe {
public:
  explicit Line(Pretend& of) : of_(of) {}
  bool Write(std::span<const u8> b, double) override {
    const std::lock_guard lock(of_.mutex);
    if (of_.gone || b.size() < 8) return false;
    of_.said.emplace_back(b[0], std::string(b.begin() + 8, b.end()));
    if (b[0] == 0) of_.Answer(1, R"({"cmd":"DISPATCH","evt":"READY"})");
    return true;
  }
  bool Read(std::span<u8> b, double) override {
    const std::lock_guard lock(of_.mutex);
    if (of_.gone || of_.answers.size() < b.size()) return false;
    std::copy_n(of_.answers.begin(), b.size(), b.begin());
    of_.answers.erase(of_.answers.begin(), of_.answers.begin() + static_cast<std::ptrdiff_t>(b.size()));
    return true;
  }
  int Waiting() override {
    const std::lock_guard lock(of_.mutex);
    return of_.gone ? -1 : static_cast<int>(of_.answers.size());
  }

private:
  Pretend& of_;
};

template <class Is>
bool Until(Pretend& d, Is is) {
  for (int i = 0; i < 500; ++i) {
    {
      const std::lock_guard lock(d.mutex);
      if (is()) return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return false;
}

}  // namespace

SSX_TEST(DiscordHearsWhatIsPlayed) {
  Pretend d;
  app::DiscordStatus status({.client = "42",
                             .open = [&](const std::string& name) -> std::unique_ptr<platform::LocalPipe> {
                               const std::lock_guard lock(d.mutex);
                               if (name != "discord-ipc-1") return nullptr;
                               ++d.opened, d.gone = false, d.answers.clear();
                               return std::make_unique<Line>(d);
                             },
                             .between = 0.0,
                             .again = 0.0});
  status.Show(app::DiscordStatus::Activity{"SSX \"3\"", ""});
  CHECK(Until(d, [&] { return d.said.size() == 4; }));  // hello, two questions and the activity
  {
    const std::lock_guard lock(d.mutex);
    CHECK(d.said[0].first == 0 && d.said[0].second.find(R"("client_id":"42")") != std::string::npos);
    JsonValue v;
    std::string error;
    CHECK(d.said[1].second.find("\"ACTIVITY_JOIN\"") != std::string::npos && d.said[2].second.find("ACTIVITY_JOIN_REQUEST") != std::string::npos);
    CHECK(d.said[3].first == 1 && ParseJson(d.said[3].second, v, error));
    const JsonValue* const args = v.Find("args");
    const JsonValue* const activity = args ? args->Find("activity") : nullptr;
    CHECK(activity && activity->Text("details") && *activity->Text("details") == "SSX \"3\"" && !activity->Find("state"));
    d.Answer(3, "{}");  // a ping
  }
  CHECK(Until(d, [&] { return d.said.back().first == 4; }));
  {
    const std::lock_guard lock(d.mutex);
    d.gone = true;
  }
  CHECK(Until(d, [&] { return d.opened == 2 && d.said.back().first == 1; }));  // Discord was started again: it is told again
  status.Show(app::DiscordStatus::Activity{std::string(200, 'x'), "Race"});
  CHECK(Until(d, [&] { return d.said.back().second.find(std::string(125, 'x') + "...\"") != std::string::npos; }));
}

SSX_TEST(FriendsJoinThroughDiscord) {
  Pretend d;
  app::DiscordStatus status({.client = "42",
                             .open = [&](const std::string&) -> std::unique_ptr<platform::LocalPipe> { return std::make_unique<Line>(d); },
                             .between = 0.0,
                             .again = 0.0});
  status.Show(app::DiscordStatus::Activity{"SSX Online", "In the lobby", app::DiscordStatus::Activity::Party{.id = "p", .secret = "s 1", .players = 2, .most = 6}});
  CHECK(Until(d, [&] { return !d.said.empty() && d.said.back().second.find(R"("party":{"id":"p","size":[2,6],"privacy":0},"secrets":{"join":"s 1"})") != std::string::npos; }));
  {
    const std::lock_guard lock(d.mutex);
    d.Answer(1, R"({"cmd":"DISPATCH","evt":"ACTIVITY_JOIN","data":{"secret":""}})");
    d.Answer(1, R"({"cmd":"DISPATCH","evt":"ACTIVITY_JOIN","data":{"secret":"theirs"}})");
    d.Answer(1, R"({"cmd":"DISPATCH","evt":"ACTIVITY_JOIN_REQUEST","data":{"user":{"id":"1\"2","username":"bad"}}})");
    d.Answer(1, R"({"cmd":"DISPATCH","evt":"ACTIVITY_JOIN_REQUEST","data":{"user":{"id":"77","username":"zoe","global_name":"Zoe\nP"}}})");
  }
  std::optional<app::DiscordStatus::Asker> asker;
  CHECK(Until(d, [&] { return asker || (asker = status.TakeAsker()); }));
  CHECK(asker && asker->id == "77" && asker->name == "ZoeP");
  CHECK(!status.TakeAsker());
  CHECK_EQ(status.TakeJoin().value_or(""), std::string("theirs"));
  CHECK(!status.TakeJoin());
  status.Answer("77", true);
  CHECK(Until(d, [&] { return d.said.back().second.find(R"("SEND_ACTIVITY_JOIN_INVITE","args":{"user_id":"77"})") != std::string::npos; }));
  status.Answer("78", false);
  CHECK(Until(d, [&] { return d.said.back().second.find(R"("CLOSE_ACTIVITY_JOIN_REQUEST","args":{"user_id":"78"})") != std::string::npos; }));
}
