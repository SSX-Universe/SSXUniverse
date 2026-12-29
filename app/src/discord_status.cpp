#include "discord_status.h"

#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/platform/process.h"

#include <chrono>
#include <cstring>
#include <format>
#include <vector>

namespace ssx::app {
namespace {

using Clock = std::chrono::steady_clock;

enum class Op : u32 { Handshake = 0, Frame = 1, Close = 2, Ping = 3, Pong = 4 };

constexpr u32 kLongest = 64 * 1024;  // bytes of an answer, as Discord has it
constexpr double kPatience = 3.0;    // seconds

std::chrono::milliseconds Milliseconds(double seconds) { return std::chrono::milliseconds(static_cast<long long>(seconds * 1000.0)); }

// Each message is what it is and how long, both little-endian, and then JSON.
bool Send(platform::LocalPipe& pipe, Op op, std::string_view json) {
  std::vector<u8> out(8 + json.size());
  const u32 head[2] = {static_cast<u32>(op), static_cast<u32>(json.size())};
  for (size_t i = 0; i < 8; ++i) out[i] = static_cast<u8>(head[i / 4] >> (8 * (i % 4)));
  std::memcpy(out.data() + 8, json.data(), json.size());
  return pipe.Write(out, kPatience);
}

bool Receive(platform::LocalPipe& pipe, Op& op, std::string& json) {
  u8 head[8];
  if (!pipe.Read(head, kPatience)) return false;
  const auto word = [&](size_t at) { return u32{head[at]} | u32{head[at + 1]} << 8 | u32{head[at + 2]} << 16 | u32{head[at + 3]} << 24; };
  op = static_cast<Op>(word(0));
  const u32 size = word(4);
  if (size > kLongest) return false;
  json.resize(size);
  return size == 0 || pipe.Read({reinterpret_cast<u8*>(json.data()), size}, kPatience);
}

// Reads what has come. False once the line is of no more use.
template <class Hear>
bool Listen(platform::LocalPipe& pipe, const Hear& hear) {
  int waiting = 0;
  while ((waiting = pipe.Waiting()) > 0) {
    Op op{};
    std::string json;
    if (!Receive(pipe, op, json) || op == Op::Close) return false;
    if (op == Op::Ping && !Send(pipe, Op::Pong, json)) return false;
    if (op == Op::Frame) hear(json);
  }
  return waiting == 0;
}

std::unique_ptr<platform::LocalPipe> Connect(const DiscordStatus::Setup& setup) {
  for (int i = 0; i < 10; ++i) {  // one for each Discord that runs
    std::unique_ptr<platform::LocalPipe> pipe = setup.open(std::format("discord-ipc-{}", i));
    if (!pipe) continue;
    Op op{};
    std::string answer;
    if (Send(*pipe, Op::Handshake, std::format("{{\"v\":1,\"client_id\":{}}}", JsonQuoted(setup.client))) && Receive(*pipe, op, answer) && op == Op::Frame) return pipe;
    if (op == Op::Close) log::Detail("Discord doesn't know this program");
  }
  return nullptr;
}

// Discord refuses lines of less than 2 or more than 128 bytes.
std::string Line(const char* name, std::string text) {
  if (text.size() < 2) return {};
  if (text.size() > 128) {
    size_t end = 125;
    while (end > 0 && (static_cast<u8>(text[end]) & 0xC0) == 0x80) --end;  // not in the middle of a letter
    text = text.substr(0, end) + "...";
  }
  return std::format("\"{}\":{},", name, JsonQuoted(text));
}

constexpr size_t kLongestSecret = 128;  // bytes, as Discord has it
constexpr size_t kMostAskers = 8;       // who wait for an answer; the first ones are forgotten
constexpr size_t kLongestName = 64;     // bytes

// A name of somebody at Discord, to be shown.
std::string Shown(const std::string& name) {
  std::string out;
  for (const char c : name) {
    if (static_cast<u8>(c) >= 0x20 && c != 0x7F) out += c;
  }
  if (out.size() > kLongestName) {
    size_t end = kLongestName;
    while (end > 0 && (static_cast<u8>(out[end]) & 0xC0) == 0x80) --end;
    out.resize(end);
  }
  return out.empty() ? "Somebody" : out;
}

std::string PartyText(const DiscordStatus::Activity::Party& p) {
  return std::format("\"party\":{{\"id\":{},\"size\":[{},{}],\"privacy\":{}}},\"secrets\":{{\"join\":{}}},", JsonQuoted(p.id), p.players, p.most, p.friends ? 1 : 0, JsonQuoted(p.secret));
}

}  // namespace

DiscordStatus::DiscordStatus(Setup setup) : setup_(std::move(setup)) {}

DiscordStatus::~DiscordStatus() {
  {
    const std::lock_guard lock(mutex_);
    stop_ = true;
  }
  wake_.notify_all();
  if (thread_.joinable()) thread_.join();
}

void DiscordStatus::Show(std::optional<Activity> activity) {
  {
    const std::lock_guard lock(mutex_);
    if (activity == wanted_) return;
    if (activity && (!wanted_ || wanted_->details != activity->details)) since_ = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    wanted_ = std::move(activity);
  }
  if (!thread_.joinable()) thread_ = std::thread([this] { Work(); });
  wake_.notify_all();
}

std::optional<std::string> DiscordStatus::TakeJoin() {
  const std::lock_guard lock(mutex_);
  return std::exchange(join_, std::nullopt);
}

std::optional<DiscordStatus::Asker> DiscordStatus::TakeAsker() {
  const std::lock_guard lock(mutex_);
  if (askers_.empty()) return std::nullopt;
  Asker first = std::move(askers_.front());
  askers_.pop_front();
  return first;
}

void DiscordStatus::Answer(const std::string& id, bool letIn) {
  {
    const std::lock_guard lock(mutex_);
    answers_.emplace_back(id, letIn);
  }
  wake_.notify_all();
}

void DiscordStatus::Hear(std::string_view json) {
  JsonValue said;
  std::string error;
  if (!ParseJson(json, said, error)) return;
  const std::string* const event = said.Text("evt");
  const JsonValue* const data = said.Find("data");
  if (!event || !data) return;
  if (*event == "ERROR") {
    const std::string* const what = said.Text("cmd");
    log::Warn("Discord doesn't take {}", what && *what == "SET_ACTIVITY" ? "what is played" : "an answer or a question about joining");
  } else if (*event == "ACTIVITY_JOIN") {
    const std::string* const secret = data->Text("secret");
    if (!secret || secret->empty() || secret->size() > kLongestSecret) return;
    const std::lock_guard lock(mutex_);
    join_ = *secret;
  } else if (*event == "ACTIVITY_JOIN_REQUEST") {
    const JsonValue* const user = data->Find("user");
    const std::string* const id = user ? user->Text("id") : nullptr;
    if (!id || id->empty() || id->size() > 20 || id->find_first_not_of("0123456789") != std::string::npos) return;
    const std::string* name = user->Text("global_name");
    if (!name || name->empty()) name = user->Text("username");
    const std::lock_guard lock(mutex_);
    std::erase_if(askers_, [&](const Asker& a) { return a.id == *id; });
    if (askers_.size() >= kMostAskers) askers_.pop_front();
    askers_.push_back({*id, Shown(name ? *name : std::string())});
  }
}

void DiscordStatus::Work() {
  std::unique_ptr<platform::LocalPipe> pipe;
  std::optional<Activity> shown;
  Clock::time_point next{};  // before that nothing is sent, and nobody looked for
  u32 number = 0;
  std::unique_lock lock(mutex_);
  while (!stop_) {
    if (!wanted_) {
      pipe.reset(), shown.reset();
      wake_.wait(lock, [&] { return stop_ || wanted_; });
      continue;
    }
    const bool due = !pipe || shown != wanted_;
    if (due && Clock::now() >= next) {
      const Activity activity = *wanted_;
      const long long since = since_;
      lock.unlock();
      if (!pipe && (pipe = Connect(setup_))) {
        log::Info("Discord shows what is played");
        shown.reset();
        for (const char* event : {"ACTIVITY_JOIN", "ACTIVITY_JOIN_REQUEST"}) {
          if (pipe && !Send(*pipe, Op::Frame, std::format("{{\"cmd\":\"SUBSCRIBE\",\"evt\":\"{}\",\"nonce\":\"{}\"}}", event, ++number))) pipe.reset();
        }
      }
      if (pipe && !Send(*pipe, Op::Frame,
                        std::format("{{\"cmd\":\"SET_ACTIVITY\",\"args\":{{\"pid\":{},\"activity\":{{{}{}{}\"timestamps\":{{\"start\":{}}}}}}},\"nonce\":\"{}\"}}", platform::ProcessId(), Line("details", activity.details),
                                    Line("state", activity.state), activity.party ? PartyText(*activity.party) : std::string(), since, ++number))) {
        pipe.reset();
      }
      if (pipe) shown = activity;
      next = Clock::now() + Milliseconds(pipe ? setup_.between : setup_.again);
      lock.lock();
      continue;
    }
    if (!pipe) answers_.clear();  // of a Discord that is gone
    if (pipe) {
      const std::vector<std::pair<std::string, bool>> answers = std::exchange(answers_, {});
      lock.unlock();
      bool fine = true;
      for (const auto& [id, letIn] : answers) {
        fine = fine && Send(*pipe, Op::Frame, std::format("{{\"cmd\":\"{}\",\"args\":{{\"user_id\":{}}},\"nonce\":\"{}\"}}", letIn ? "SEND_ACTIVITY_JOIN_INVITE" : "CLOSE_ACTIVITY_JOIN_REQUEST", JsonQuoted(id), ++number));
      }
      if (!fine || !Listen(*pipe, [this](const std::string& json) { Hear(json); })) pipe.reset(), next = Clock::now() + Milliseconds(setup_.again);
      lock.lock();
      if (!pipe) continue;
    }
    // While it is connected a look now and then at what Discord says, which also tells when it was closed.
    const auto look = Clock::now() + std::chrono::seconds(1);
    wake_.wait_until(lock, due && next < look ? next : pipe ? look : next, [&] { return stop_ || !wanted_ || !answers_.empty(); });
  }
}

}  // namespace ssx::app
