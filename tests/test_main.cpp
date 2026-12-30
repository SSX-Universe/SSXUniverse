#include "test_framework.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <random>
#include <string>

namespace ssx::test {

namespace {
int g_failuresInCurrentTest = 0;
}

std::vector<TestCase>& Registry() {
  static std::vector<TestCase> tests;
  return tests;
}

void ReportFailure(const char* expr, const char* file, int line) {
  ++g_failuresInCurrentTest;
  std::printf("    FAILED: %s (%s:%d)\n", expr, file, line);
}

namespace {

// The tests' files have fixed names in the system's temporary folder. This gives each run one of its own there, so that
// several runs at once, such as those of other work trees, don't delete each other's.
class OwnTempFolder {
public:
  OwnTempFolder() {
    std::error_code ec;
    const std::filesystem::path own = std::filesystem::temp_directory_path(ec) / ("ssx_tests_" + std::to_string(std::random_device{}()));
    if (ec || !std::filesystem::create_directories(own, ec)) return;  // then they share the system's, as they are
    path_ = own;
#ifdef _WIN32
    _wputenv_s(L"TMP", path_.c_str());
    _wputenv_s(L"TEMP", path_.c_str());
#else
    setenv("TMPDIR", path_.c_str(), 1);
    setenv("XDG_DATA_HOME", (path_ / "data").c_str(), 1);  // the key of platform::Protect, which isn't to be the player's
#endif
  }
  ~OwnTempFolder() {
    std::error_code ec;
    if (!path_.empty()) std::filesystem::remove_all(path_, ec);
  }

private:
  std::filesystem::path path_;
};

}  // namespace

}  // namespace ssx::test

// ssx_tests [part of a name] | ssx_tests --part=I/N: the I-th of N shares of all tests (from 1), to run them side by side.
int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);  // so that after a crash the last line says which test it was
  const char* filter = argc > 1 ? argv[1] : nullptr;
  int part = 1, parts = 1, index = 0;
  if (filter && std::strncmp(filter, "--part=", 7) == 0) {
    if (std::sscanf(filter + 7, "%d/%d", &part, &parts) != 2 || part < 1 || part > parts) {
      std::printf("--part= takes I/N, with I from 1 to N\n");
      return 1;
    }
    filter = nullptr;
  }
  const ssx::test::OwnTempFolder temp;
  int failed = 0;
  int ran = 0;
  for (const auto& test : ssx::test::Registry()) {
    if (filter && !std::strstr(test.name, filter)) continue;
    if (index++ % parts != part - 1) continue;
    ssx::test::g_failuresInCurrentTest = 0;
    std::printf("[ RUN  ] %s\n", test.name);
    test.fn();
    ++ran;
    if (ssx::test::g_failuresInCurrentTest > 0) {
      ++failed;
      std::printf("[ FAIL ] %s\n", test.name);
    } else {
      std::printf("[  OK  ] %s\n", test.name);
    }
  }
  std::printf("\n%d test(s) run, %d failed\n", ran, failed);
  return failed == 0 ? 0 : 1;
}
