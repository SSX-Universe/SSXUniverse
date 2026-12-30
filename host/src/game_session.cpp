// A game module on its own thread (game_session.h): the host table it is given (host_api.h) and the handover of its
// frames to the main thread.
#include "ssx/host/game_session.h"

#include "ssx/platform/file.h"
#include "ssx/platform/png.h"
#include "ssx/core/log.h"
#include "ssx/platform/audio.h"
#include "ssx/platform/module.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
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
  std::vector<void*> reserved;  // the module's address space (the game thread, then Stop once that has ended)

  std::atomic<bool> quit{false};
  std::atomic<bool> finished{false};
  std::atomic<int> exitCode{0};

  std::mutex optionLock;  // launch.options: the main thread changes them, the game thread reads them

  std::mutex padLock;
  SsxPadState pads[4]{};
  bool padConnected[4]{};
  GameSession::Motors motors[4]{};  // padLock

  std::mutex audioLock;  // the game thread opens the output, the main thread sets its volume
  std::unique_ptr<platform::AudioOutput> audio;
  float volume = 1.0f;
  bool paused = false;  // audioLock; the main thread's view (Update reads it there too)
  std::mutex buttonLock;
  ButtonPainter buttonPainter;              // under buttonLock
  uint32_t buttonChanges = 0;               // the main thread's
  std::atomic<uint32_t> buttonRevision{0};  // 0 without a painter
  std::atomic<float> displayAspect{4.0f / 3.0f};  // set by the main thread, read by the game's
  std::atomic<int> frameRate{60};                 // the same
  std::atomic<bool> unlimited{false};             // the same
  std::atomic<int> renderScale{1};                // the same
  std::atomic<float> soundVolumes[3]{1.0f, 1.0f, 1.0f};  // the same, by SsxSoundKind
  std::atomic<bool> timingsWanted{false};         // set by the main thread, read by the game's
  std::mutex timingLock;
  std::vector<GameSession::Timing> timings;  // timingLock; the latest frame's
  std::mutex activityLock;
  std::string activity;  // the game's word of what the player does
  std::atomic<bool> menuRequest{false};           // set by the game's thread, taken by the main one
  std::atomic<bool> pictureRequest{false};        // the game's thread: the next frame it hands over is a picture
  bool pendingPicture = false;                    // lock; whether `pending` is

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
    if (s.quit) return 1;
    s.pending = frame;
    s.pendingPicture = s.pictureRequest.exchange(false);
    s.changed.notify_all();
    s.changed.wait(guard, [&] { return s.pending == nullptr || s.quit; });
    s.pending = nullptr;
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

  static void Rumble(void* host, int player, float low, float high) {
    Impl& s = From(host);
    if (player < 0 || player >= 4) return;
    std::lock_guard<std::mutex> guard(s.padLock);
    s.motors[player] = {low, high};
  }

  static void StartAudio(void* host, SsxAudioPull pull, void* user, int rate, int channels) {
    Impl& s = From(host);
    std::lock_guard<std::mutex> guard(s.audioLock);
    if (s.audio) return;
    s.audio = platform::OpenAudioOutput(rate, channels, pull, user);
    if (s.audio) {
      s.audio->SetVolume(s.volume);
      s.audio->SetPaused(s.paused);
    }
  }

  static const char* InstallDirectory(void* host) { return From(host).launch.installDir.c_str(); }
  static const char* SaveDirectory(void* host) { return From(host).launch.saveDir.c_str(); }
  static const char* MemoryCardDirectory(void* host) { return From(host).launch.memoryCardDir.c_str(); }

  static int FrameRate(void* host) { return static_cast<Impl*>(host)->frameRate.load(std::memory_order_relaxed); }

  static int FrameRateUnlimited(void* host) { return From(host).unlimited.load(std::memory_order_relaxed) ? 1 : 0; }

  static int RenderScale(void* host) { return From(host).renderScale.load(std::memory_order_relaxed); }

  static uint32_t ButtonPictures(void* host) { return From(host).buttonRevision.load(std::memory_order_acquire); }

  static int ButtonPicture(void* host, int button, uint32_t width, uint32_t height, uint8_t* rgba) {
    Impl& s = From(host);
    if (button < 0 || button >= SSX_BUTTON_COUNT || width == 0 || height == 0 || !rgba) return 0;
    std::lock_guard<std::mutex> guard(s.buttonLock);
    return s.buttonPainter && s.buttonPainter(button, width, height, rgba) ? 1 : 0;
  }

  static const char* ModListPath(void* host) {
    const std::string& path = From(host).launch.modList;
    return path.empty() ? nullptr : path.c_str();
  }

  static void SetActivity(void* host, const char* text) {
    constexpr size_t kLongest = 200;
    Impl& s = From(host);
    std::lock_guard<std::mutex> guard(s.activityLock);
    s.activity.assign(text ? text : "", text ? strnlen(text, kLongest) : 0);
  }

  static int TimingsWanted(void* host) { return From(host).timingsWanted.load(std::memory_order_relaxed) ? 1 : 0; }

  static void FrameTimings(void* host, const SsxTiming* timings, uint32_t count) {
    constexpr uint32_t kMost = 256;
    constexpr size_t kLongestName = 60;
    Impl& s = From(host);
    if (!timings || !s.timingsWanted.load(std::memory_order_relaxed)) return;
    std::lock_guard<std::mutex> guard(s.timingLock);
    s.timings.resize(std::min(count, kMost));
    for (size_t i = 0; i < s.timings.size(); ++i) {
      const SsxTiming& t = timings[i];
      s.timings[i].name.assign(t.name ? t.name : "?", t.name ? strnlen(t.name, kLongestName) : 1);
      s.timings[i].ms = t.ms;
      s.timings[i].times = t.times;
      s.timings[i].inside = t.inside != 0;
    }
  }

  static void OpenMenu(void* host) { From(host).menuRequest = true; }
  static void SavePicture(void* host) { From(host).pictureRequest = true; }

  static float SoundVolume(void* host, int kind) {
    return kind < 0 || kind >= 3 ? 1.0f : From(host).soundVolumes[kind].load(std::memory_order_relaxed);
  }

  static float DisplayAspect(void* host) {
    return static_cast<Impl*>(host)->displayAspect.load(std::memory_order_relaxed);
  }

  static const char* Option(void* host, const char* key) {
    Impl& s = From(host);
    if (!key) return nullptr;
    // What the caller copies after this has let go of the lock: each of a game's threads needs a text of its own, or one
    // changes what another is reading.
    thread_local std::string value;
    std::lock_guard<std::mutex> guard(s.optionLock);
    for (const auto& [k, v] : s.launch.options) {
      if (k == key) {
        value = v;
        return value.c_str();
      }
    }
    return nullptr;
  }

  static void* ReserveMemory(void* host, uint64_t size) {
    void* address = platform::ReserveAddressSpace(size);
    if (address) From(host).reserved.push_back(address);
    return address;
  }
  static int CommitMemory(void*, void* address, uint64_t size) {
    return platform::CommitAddressSpace(address, size) ? 1 : 0;
  }
};

GameSession::GameSession(GfxPlayer& player) : impl_(std::make_unique<Impl>(player)) {}

GameSession::~GameSession() {
  // Only a game that would not stop (Stop returned false): the process ends with it.
  if (impl_->thread.joinable()) impl_->thread.detach();
}

bool GameSession::Start(const GameLaunch& launch) {
  Impl& s = *impl_;
  s.launch = launch;
  s.player.ForgetMeshes();

  s.library = platform::LoadDynamicLibrary(launch.modulePath);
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
  api.reserve_memory = &Impl::ReserveMemory;
  api.commit_memory = &Impl::CommitMemory;
  api.display_aspect = &Impl::DisplayAspect;
  api.frame_rate = &Impl::FrameRate;
  api.frame_rate_unlimited = &Impl::FrameRateUnlimited;
  api.open_menu = &Impl::OpenMenu;
  api.save_picture = &Impl::SavePicture;
  api.rumble = &Impl::Rumble;
  api.memory_card_directory = &Impl::MemoryCardDirectory;
  api.sound_volume = &Impl::SoundVolume;
  api.button_pictures = &Impl::ButtonPictures;
  api.button_picture = &Impl::ButtonPicture;
  api.render_scale = &Impl::RenderScale;
  api.mod_list = &Impl::ModListPath;
  api.set_activity = &Impl::SetActivity;
  api.timings_wanted = &Impl::TimingsWanted;
  api.frame_timings = &Impl::FrameTimings;

  log::Info("Starting {} ({})", s.module->game_id ? s.module->game_id : "game", launch.modulePath);
  s.thread = std::thread([&s] {
    platform::RaiseThreadPriority();
    std::vector<std::string> argStrings;
    argStrings.push_back(s.launch.modulePath);
    for (const std::string& a : s.launch.args) argStrings.push_back(a);
    std::vector<char*> argv;
    for (std::string& a : argStrings) argv.push_back(a.data());
    argv.push_back(nullptr);
    const int code = s.module->run(&s.api, static_cast<int>(argStrings.size()), argv.data());
    log::Info("The game returned {}", code);
    std::lock_guard<std::mutex> guard(s.lock);
    s.exitCode = code;
    s.finished = true;
    s.changed.notify_all();
  });
  return true;
}

bool GameSession::Update(rhi::CommandList& cl) {
  Impl& s = *impl_;
  if (Paused()) return false;
  std::lock_guard<std::mutex> guard(s.lock);
  if (!s.pending) return false;
  s.player.Play(cl, *s.pending);
  s.pending = nullptr;
  s.changed.notify_all();
  return true;
}

bool GameSession::WaitForFrame(double seconds) {
  Impl& s = *impl_;
  std::unique_lock<std::mutex> guard(s.lock);
  return s.changed.wait_for(guard, std::chrono::duration<double>(seconds),
                            [&] { return s.pending != nullptr || s.finished; }) &&
         s.pending != nullptr;
}

void GameSession::SetPad(int player, const SsxPadState& state, bool connected) {
  Impl& s = *impl_;
  if (player < 0 || player >= 4) return;
  std::lock_guard<std::mutex> guard(s.padLock);
  s.pads[player] = state;
  s.padConnected[player] = connected;
}

GameSession::Motors GameSession::Rumble(int player) const {
  if (player < 0 || player >= 4 || Paused() || Finished()) return {};
  std::lock_guard<std::mutex> guard(impl_->padLock);
  return impl_->motors[player];
}

bool GameSession::Stop(double timeoutSeconds) {
  Impl& s = *impl_;
  {
    std::unique_lock<std::mutex> guard(s.lock);
    s.quit = true;
    s.changed.notify_all();
    if (s.thread.joinable() &&
        !s.changed.wait_for(guard, std::chrono::duration<double>(timeoutSeconds), [&] { return s.finished.load(); })) {
      log::Error("The game did not stop");
      return false;
    }
  }
  if (s.thread.joinable()) s.thread.join();
  if (s.exitCode == SSX_RUN_STILL_BUSY) return false;
  {
    // The output calls into the module.
    std::lock_guard<std::mutex> guard(s.audioLock);
    s.audio.reset();
  }
  s.module = nullptr;
  if (s.library && !s.library->Unload(timeoutSeconds)) {
    log::Error("The game's module could not be unloaded");
    return false;
  }
  s.library.reset();
  for (void* address : s.reserved) platform::ReleaseAddressSpace(address);
  s.reserved.clear();
  return true;
}

bool GameSession::Finished() const { return impl_->finished; }
int GameSession::ExitCode() const { return impl_->exitCode; }

void GameSession::SetFrameRate(int rate) {
  if (rate > 0) impl_->frameRate.store(rate, std::memory_order_relaxed);
}

void GameSession::SetTimingsWanted(bool wanted) { impl_->timingsWanted.store(wanted, std::memory_order_relaxed); }

std::vector<GameSession::Timing> GameSession::TakeTimings() {
  std::lock_guard<std::mutex> guard(impl_->timingLock);
  return std::exchange(impl_->timings, {});
}

void GameSession::SetFrameRateUnlimited(bool unlimited) { impl_->unlimited.store(unlimited, std::memory_order_relaxed); }

void GameSession::SetRenderScale(int scale) { impl_->renderScale.store(std::max(scale, 1), std::memory_order_relaxed); }

void GameSession::SetButtonPainter(ButtonPainter painter) {
  Impl& s = *impl_;
  std::lock_guard<std::mutex> guard(s.buttonLock);
  s.buttonPainter = std::move(painter);
  if (++s.buttonChanges == 0) s.buttonChanges = 1;
  s.buttonRevision.store(s.buttonPainter ? s.buttonChanges : 0, std::memory_order_release);
}

void GameSession::SetDisplayAspect(float aspect) {
  if (aspect > 0.0f) impl_->displayAspect.store(aspect, std::memory_order_relaxed);
}

std::vector<GameSession::Cheat> GameSession::Cheats() const {
  std::vector<Cheat> list;
  const SsxGameModule* m = impl_->module;
  if (!m || !m->cheats) return list;
  for (uint32_t i = 0; i < m->cheat_count; ++i) {
    const SsxCheat& c = m->cheats[i];
    if (!c.key || !c.label) continue;
    Cheat cheat{c.key, c.label, c.note ? c.note : "", c.kind == SSX_CHEAT_TOGGLE, c.kind == SSX_CHEAT_MENU_ROW, {}, {}};
    if (c.kind == SSX_CHEAT_CHOICE) {
      for (const char* const* choice = c.choices; choice && *choice; ++choice) cheat.choices.push_back(*choice);
      if (cheat.choices.empty()) continue;
    }
    if (c.category) cheat.category = c.category;
    list.push_back(std::move(cheat));
  }
  return list;
}

int GameSession::GetCheat(const std::string& key) const {
  const SsxGameModule* m = impl_->module;
  return m && m->get_cheat && Paused() ? m->get_cheat(key.c_str()) : 0;
}

void GameSession::SetOptions(const std::vector<std::pair<std::string, std::string>>& options) {
  std::lock_guard<std::mutex> guard(impl_->optionLock);
  impl_->launch.options = options;
}

void GameSession::SetCheat(const std::string& key, int value) {
  const SsxGameModule* m = impl_->module;
  if (m && m->set_cheat && Paused()) m->set_cheat(key.c_str(), value);
}

void GameSession::SetPaused(bool paused) {
  std::lock_guard<std::mutex> guard(impl_->audioLock);
  impl_->paused = paused;
  if (impl_->audio) impl_->audio->SetPaused(paused);
}

bool GameSession::Paused() const {
  std::lock_guard<std::mutex> guard(impl_->audioLock);
  return impl_->paused;
}

void GameSession::SetSoundVolumes(float music, float effects, float voice) {
  impl_->soundVolumes[SSX_SOUND_MUSIC].store(music, std::memory_order_relaxed);
  impl_->soundVolumes[SSX_SOUND_EFFECTS].store(effects, std::memory_order_relaxed);
  impl_->soundVolumes[SSX_SOUND_VOICE].store(voice, std::memory_order_relaxed);
}

bool GameSession::PicturePending() const {
  std::lock_guard<std::mutex> guard(impl_->lock);
  return impl_->pending && impl_->pendingPicture;
}

std::string GameSession::Activity() const {
  std::lock_guard<std::mutex> guard(impl_->activityLock);
  return impl_->activity;
}

bool GameSession::TakeMenuRequest() { return impl_->menuRequest.exchange(false); }

void GameSession::SetVolume(float volume) {
  std::lock_guard<std::mutex> guard(impl_->audioLock);
  impl_->volume = volume;
  if (impl_->audio) impl_->audio->SetVolume(volume);
}

}  // namespace ssx::host
