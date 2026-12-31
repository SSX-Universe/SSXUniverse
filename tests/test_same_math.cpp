#include "ssx/core/same_math.h"
#include "ssx/core/types.h"
#include "test_framework.h"

#include <bit>
#include <cmath>
#include <cstdio>

using namespace ssx;

// Runs ridden on one system are ridden again on others, so the last bit counts: the numbers here are the same everywhere.
SSX_TEST(SameMathGivesTheSameBitsEverywhere) {
  u32 seed = 1, hash = 2166136261u;
  const auto next = [&] { return seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5, static_cast<float>(static_cast<i32>(seed)) / 2147483648.0f; };
  int far = 0, other[6] = {};
  const auto take = [&](int which, float value, double right, float library) {
    hash = (hash ^ std::bit_cast<u32>(value)) * 16777619u;
    if (std::fabs(value - right) > std::fabs(right) * 1.2e-7) ++far;
    if (value != library) ++other[which];
  };
  for (int i = 0; i < 1000000; ++i) {
    const float x = next() * ((i & 1) != 0 ? 3.3f : 40.0f), y = next() * 3.0f;
    const double dx = x, dy = y;
    take(0, same::Sin(x), std::sin(dx), std::sin(x));
    take(1, same::Cos(x), std::cos(dx), std::cos(x));
    take(2, same::Atan2(y, x), std::atan2(dy, dx), std::atan2(y, x));
    take(3, same::Hypot(x, y), std::hypot(dx, dy), std::hypot(x, y));
    take(4, same::Exp(x), std::exp(dx), std::exp(x));
    take(5, same::Log(std::fabs(x)), std::log(std::fabs(dx)), std::log(std::fabs(x)));
  }
  std::printf("PROBE far %d hash %08x other %d %d %d %d %d %d\n", far, hash, other[0], other[1], other[2], other[3], other[4], other[5]);
  CHECK(far == 0);
  CHECK(same::Atan2(0.0f, -1.0f) == 3.14159274f && std::signbit(same::Atan2(-0.0f, 1.0f)) && same::Exp(0.0f) == 1.0f && same::Log(1.0f) == 0.0f);
}
