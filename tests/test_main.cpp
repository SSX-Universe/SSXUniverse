#include "test_framework.h"

#include <cstdio>
#include <cstring>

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
