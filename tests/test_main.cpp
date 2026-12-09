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

int main(int argc, char** argv) {
  const char* filter = argc > 1 ? argv[1] : nullptr;
  int failed = 0;
  int ran = 0;
  for (const auto& test : ssx::test::Registry()) {
    if (filter && !std::strstr(test.name, filter)) continue;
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
