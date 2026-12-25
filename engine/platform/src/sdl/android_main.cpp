// The way into the program on Android, built into libmain.so with it (app/CMakeLists.txt). SDL's Java activity loads
// that library and calls SDL_main on a thread of its own; the program's main is compiled as SsxMain.
#include "ssx/platform/process.h"

#include <SDL3/SDL_main.h>

#include <android/log.h>
#include <unistd.h>

#include <cstdio>
#include <string>
#include <thread>

int SsxMain(int argc, char** argv);

namespace {

// What the program prints would be lost: it goes to the system's log instead (adb logcat -s SSXUniverse).
void SendOutputToLog() {
  int ends[2];
  if (pipe(ends) != 0) return;
  setvbuf(stdout, nullptr, _IOLBF, 0);
  setvbuf(stderr, nullptr, _IONBF, 0);
  dup2(ends[1], STDOUT_FILENO);
  dup2(ends[1], STDERR_FILENO);
  close(ends[1]);
  std::thread([from = ends[0]] {
    std::string line;
    char buffer[1024];
    for (ssize_t n; (n = read(from, buffer, sizeof(buffer))) > 0;) {
      for (ssize_t i = 0; i < n; ++i) {
        if (buffer[i] != '\n') {
          line.push_back(buffer[i]);
        } else {
          __android_log_write(ANDROID_LOG_INFO, "SSXUniverse", line.c_str());
          line.clear();
        }
      }
    }
  }).detach();
}

}  // namespace

extern "C" int SDL_main(int argc, char** argv) {
  SendOutputToLog();
  const int code = SsxMain(argc, argv);
  // Android would keep the process for the next start, with everything the last one left in its variables.
  ssx::platform::TerminateProcessNow(code);
}
