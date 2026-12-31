// How the SSX 3 module's threads end (games/ssx3/port/core/threads.h), as it is outside Windows.
#include "core/threads.h"
#include "test_framework.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>
#include <utility>

namespace {

std::atomic<bool> g_quit{false};

// What a thread still has to clean up once its work is done.
struct SlowToGo {
  std::atomic<bool>* gone;
  ~SlowToGo() {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    *gone = true;
  }
};

}  // namespace

namespace port {
bool quit_requested() { return g_quit; }
}  // namespace port

// One test, as a module's threads stop only once.
SSX_TEST(TheModulesThreadsAreGoneOnceTheyHaveStopped) {
  g_quit = true;
  std::atomic<bool> stayed{false};
  std::thread leaves = port::start_thread([&stayed] {
    port::check_leaving();
    stayed = true;
  });
  leaves.join();
  CHECK(!stayed);
  g_quit = false;

  std::atomic<bool> gone{false};
  std::unique_ptr<SlowToGo> last(new SlowToGo{&gone});
  port::start_thread([last = std::move(last)] {}).detach();
  CHECK(port::stop_threads(std::chrono::seconds(4)));
  CHECK(port::threads_stopped());
#if defined(__GLIBC__)
  CHECK(gone);  // elsewhere it may still be on its way out
#endif
  while (!gone) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}
