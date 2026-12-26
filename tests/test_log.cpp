#include "test_framework.h"

#include "ssx/core/log.h"

#include <string>

using namespace ssx;

namespace {
std::string g_heard;
}

// What happens over and over stays out of the log until it is asked for.
SSX_TEST(TheLogLeavesThePlayByPlayOut) {
  log::SetCopy([](log::Level, std::string_view message) { g_heard += std::string(message) + ";"; });
  log::Detail("shakes at {}", 1);
  log::Debug("ready");
  log::SetMinLevel(log::Level::Detail);
  log::Detail("shakes at {}", 2);
  log::SetMinLevel(log::Level::Debug);
  log::Detail("shakes at {}", 3);
  log::SetCopy(nullptr);
  CHECK_EQ(g_heard, std::string("ready;shakes at 2;"));
}
