// A game module made up for test_game_session.cpp: its run asks for its options from several threads at once and
// returns how many answers weren't what the test had set.
#include "ssx/host/host_api.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <thread>

#if defined(_WIN32)
#define TEST_EXPORT extern "C" __declspec(dllexport)
#else
#define TEST_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace {

// The host's pictures of buttons: how many answers were wrong.
int Buttons(const SsxHostApi* host) {
  int wrong = 0;
  uint8_t pixels[2 * 3 * 4] = {};
  if (host->button_pictures(host->host) == 0) ++wrong;
  if (host->button_picture(host->host, SSX_BUTTON_START, 2, 3, pixels) != 1 || pixels[0] != 7 || pixels[23] != 7) ++wrong;
  if (host->button_picture(host->host, SSX_BUTTON_SOUTH, 2, 3, pixels) != 0) ++wrong;
  if (host->button_picture(host->host, SSX_BUTTON_COUNT, 2, 3, pixels) != 0) ++wrong;
  for (int i = 0; i < 500 && host->button_pictures(host->host) != 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  if (host->button_pictures(host->host) != 0 || host->button_picture(host->host, SSX_BUTTON_START, 2, 3, pixels) != 0) ++wrong;
  return wrong;
}

int Run(const SsxHostApi* host, int argc, char** argv) {
  if (argc > 1 && std::strcmp(argv[1], "buttons") == 0) return Buttons(host);
  host->set_activity(host->host, "Race on nothing");
  const SsxTiming timings[] = {{"update", 2.5f, 2, 0}, {nullptr, 1.0f, 3, 1}};
  if (host->timings_wanted(host->host) != 0) host->frame_timings(host->host, timings, 2);
  std::atomic<int> wrong{0};
  const auto ask = [&](const char* key, char letter, size_t length) {
    for (int i = 0; i < 50000; ++i) {
      const char* value = host->option(host->host, key);
      if (!value) {
        ++wrong;
        continue;
      }
      // Read as a game reads it, after the call: every letter has to be this option's own.
      size_t n = 0;
      while (n < length && value[n] == letter) ++n;
      if (n != length || value[n] != '\0') ++wrong;
    }
  };
  std::thread a(ask, "a", 'a', 3);
  std::thread b(ask, "b", 'b', 12);
  std::thread c(ask, "c", 'c', 1);
  a.join();
  b.join();
  c.join();
  return wrong;
}

}  // namespace

TEST_EXPORT const SsxGameModule* ssx_game_module(void) {
  static const SsxGameModule module = [] {
    SsxGameModule m{};
    m.version = SSX_HOST_API_VERSION;
    m.size = sizeof(SsxGameModule);
    m.game_id = "test";
    m.run = Run;
    return m;
  }();
  return &module;
}
