// A game module on its own thread (game_session.h): the host table it is given (host_api.h) and the handover of its
// frames to the main thread.
#include "ssx/host/game_session.h"

#include "ssx/core/log.h"
#include "ssx/platform/audio.h"
#include "ssx/platform/module.h"

#include <atomic>
#include <condition_variable>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <thread>

namespace ssx::host {

struct GameSession::Impl {
  explicit Impl(GfxPlayer& p) : player(p) {}

  GfxPlayer& player;
  GameLaunch launch;
  SsxHostApi api{};
  std::unique_ptr<platform::DynamicLibrary> library;
  const SsxGameModule* module = nullptr;
  std::thread thread;

  // The frame handover: the game thread waits in Present until the main thread has played its frame.
  std::mutex lock;
  std::condition_variable changed;
  const SsxGfxFrame* pending = nullptr;

  std::atomic<bool> quit{false};
  std::atomic<bool> finished{false};
  std::atomic<int> exitCode{0};

  std::mutex padLock;
  SsxPadState pads[4]{};
  bool padConnected[4]{};

  std::mutex audioLock;  // the game thread opens the output, the main thread sets its volume
  std::unique_ptr<platform::AudioOutput> audio;
  float volume = 1.0f;

  static Impl& From(void* host) { return *static_cast<Impl*>(host); }

  static void Log(void*, int level, const char* message) {
    switch (level) {
      case SSX_LOG_WARN: log::Warn("[game] {}", message); break;
      case SSX_LOG_ERROR: log::Error("[game] {}", message); break;
      default: log::Info("[game] {}", message); break;
    }
  }

  static int Present(void* host, const SsxGfxFrame* frame) {
    Impl& s = From(host);
    std::unique_lock<std::mutex> guard(s.lock);
    s.pending = frame;
    s.changed.notify_all();
    s.changed.wait(guard, [&] { return s.pending == nullptr; });
    return s.quit ? 1 : 0;
  }

  static int QuitRequested(void* host) { return From(host).quit ? 1 : 0; }

  static int ReadPad(void* host, int player, SsxPadState* out) {
    Impl& s = From(host);
    if (player < 0 || player >= 4 || !out) return 0;
    std::lock_guard<std::mutex> guard(s.padLock);
    *out = s.pads[player];
    return s.padConnected[player] ? 1 : 0;
  }

  static void StartAudio(void* host, SsxAudioPull pull, void* user, int rate, int channels) {
    Impl& s = From(host);
    std::lock_guard<std::mutex> guard(s.audioLock);
    if (s.audio) return;
    s.audio = platform::OpenAudioOutput(rate, channels, pull, user);
    if (s.audio) s.audio->SetVolume(s.volume);
  }

  static const char* InstallDirectory(void* host) { return From(host).launch.installDir.c_str(); }
  static const char* SaveDirectory(void* host) { return From(host).launch.saveDir.c_str(); }

  static const char* Option(void* host, const char* key) {
    Impl& s = From(host);
    if (!key) return nullptr;
    for (const auto& [k, v] : s.launch.options) {
      if (k == key) return v.c_str();
    }
    return nullptr;
  }

  static int CommitMemory(void*, void* address, uint64_t size) {
    return platform::CommitLowMemory(address, size) ? 1 : 0;
  }
};

GameSession::GameSession(GfxPlayer& player) : impl_(std::make_unique<Impl>(player)) {}

GameSession::~GameSession() {
  // A running game cannot be stopped from outside; the process ends with it (see the header).
  if (impl_->thread.joinable()) impl_->thread.detach();
}

bool GameSession::Start(const GameLaunch& launch) {
  Impl& s = *impl_;
  s.launch = launch;
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(reinterpret_cast<const char8_t*>(launch.saveDir.c_str())), ec);

  platform::LowMemory low;
  if (launch.lowMemory) {
    low = platform::GetLowMemory();
    if (!low.base || low.committed < SSX_LOW_HEADER_SIZE) {
      log::Error("{} needs memory below 2 GB, which this process could not keep free", launch.modulePath);
      return false;
    }
    // The window's header, for the module's static constructors (host_api.h).
    SsxLowMemoryHeader header{};
    header.magic = SSX_LOW_MAGIC;
    header.version = SSX_HOST_API_VERSION;
    header.size = low.size;
    header.committed = low.committed;
    std::memcpy(low.base, &header, sizeof(header));
  }

  s.library = platform::LoadDynamicLibrary(launch.modulePath, launch.lowMemory);
  if (!s.library) return false;
  auto entry = reinterpret_cast<SsxGetGameModule>(s.library->Find(SSX_GAME_MODULE_ENTRY));
  s.module = entry ? entry() : nullptr;
  if (!s.module || s.module->version != SSX_HOST_API_VERSION || s.module->size < sizeof(SsxGameModule) || !s.module->run) {
    log::Error("{} is not a game module for host API version {}", launch.modulePath, SSX_HOST_API_VERSION);
    return false;
  }

  SsxHostApi& api = s.api;
  api.version = SSX_HOST_API_VERSION;
  api.size = sizeof(SsxHostApi);
  api.host = &s;
  api.log = &Impl::Log;
  api.present = &Impl::Present;
  api.quit_requested = &Impl::QuitRequested;
  api.read_pad = &Impl::ReadPad;
  api.start_audio = &Impl::StartAudio;
  api.install_directory = &Impl::InstallDirectory;
  api.save_directory = &Impl::SaveDirectory;
  api.option = &Impl::Option;
  api.low_memory = launch.lowMemory ? low.base : nullptr;
  api.low_memory_size = launch.lowMemory ? low.size : 0;
  api.commit_memory = &Impl::CommitMemory;

  log::Info("Starting {} ({})", s.module->game_id ? s.module->game_id : "game", launch.modulePath);
  s.thread = std::thread([&s] {
    std::vector<std::string> argStrings;
    argStrings.push_back(s.launch.modulePath);
    for (const std::string& a : s.launch.args) argStrings.push_back(a);
    std::vector<char*> argv;
    for (std::string& a : argStrings) argv.push_back(a.data());
    argv.push_back(nullptr);
    const int code = s.module->run(&s.api, static_cast<int>(argStrings.size()), argv.data());
    s.exitCode = code;
    s.finished = true;
    log::Info("The game returned {}", code);
    std::lock_guard<std::mutex> guard(s.lock);
    s.changed.notify_all();
  });
  return true;
}

bool GameSession::Update(rhi::CommandList& cl) {
  Impl& s = *impl_;
  std::lock_guard<std::mutex> guard(s.lock);
  if (!s.pending) return false;
  s.player.Play(cl, *s.pending);
  s.pending = nullptr;
  s.changed.notify_all();
  return true;
}

void GameSession::SetPad(int player, const SsxPadState& state, bool connected) {
  Impl& s = *impl_;
  if (player < 0 || player >= 4) return;
  std::lock_guard<std::mutex> guard(s.padLock);
  s.pads[player] = state;
  s.padConnected[player] = connected;
}

void GameSession::RequestQuit() { impl_->quit = true; }
bool GameSession::QuitRequested() const { return impl_->quit; }
bool GameSession::Finished() const { return impl_->finished; }
int GameSession::ExitCode() const { return impl_->exitCode; }

void GameSession::SetVolume(float volume) {
  std::lock_guard<std::mutex> guard(impl_->audioLock);
  impl_->volume = volume;
  if (impl_->audio) impl_->audio->SetVolume(volume);
}

}  // namespace ssx::host
