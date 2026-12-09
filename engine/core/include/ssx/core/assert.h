#pragma once

#include "ssx/core/log.h"

#include <cstdlib>

// Asserts are active in every build configuration for now. Revisit once the
// engine is large enough for the cost to matter.
#define SSX_ASSERT(cond)                                                                   \
  do {                                                                                     \
    if (!(cond)) {                                                                         \
      ::ssx::log::Error("ASSERT FAILED: {} ({}:{})", #cond, __FILE__, __LINE__);           \
      std::abort();                                                                        \
    }                                                                                      \
  } while (false)

#define SSX_ASSERT_MSG(cond, ...)                                                          \
  do {                                                                                     \
    if (!(cond)) {                                                                         \
      ::ssx::log::Error("ASSERT FAILED: {} ({}:{}): {}", #cond, __FILE__, __LINE__,        \
                        ::std::format(__VA_ARGS__));                                       \
      std::abort();                                                                        \
    }                                                                                      \
  } while (false)
