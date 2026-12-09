#pragma once

// Minimal test harness. The real test framework is still an open decision (ROADMAP Phase 0);
// this keeps the first tests dependency-free.
#include <vector>

namespace ssx::test {

struct TestCase {
  const char* name;
  void (*fn)();
};

std::vector<TestCase>& Registry();
void ReportFailure(const char* expr, const char* file, int line);

struct Registrar {
  Registrar(const char* name, void (*fn)()) { Registry().push_back({name, fn}); }
};

}  // namespace ssx::test

#define SSX_TEST(name)                                          \
  static void name();                                           \
  static ::ssx::test::Registrar registrar_##name(#name, name);  \
  static void name()

#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) ::ssx::test::ReportFailure(#cond, __FILE__, __LINE__);  \
  } while (false)

#define CHECK_EQ(a, b) CHECK((a) == (b))
