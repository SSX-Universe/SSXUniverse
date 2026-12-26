// A game module made up for test_game_session.cpp: its run asks for its options from several threads at once and
// returns how many answers weren't what the test had set.
#include "ssx/host/host_api.h"

#include <atomic>
#include <cstddef>
#include <thread>

#if defined(_WIN32)
#define TEST_EXPORT extern "C" __declspec(dllexport)
#else
#define TEST_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace {

int Run(const SsxHostApi* host, int, char**) {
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
