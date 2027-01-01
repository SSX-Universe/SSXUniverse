#include "ssx/core/same_math.h"
#include "ssx/core/types.h"
#include "test_framework.h"

#include <bit>
#include <cmath>

using namespace ssx;

// Runs ridden on one system are ridden again on others, so the last bit counts: the numbers here are the same everywhere.
SSX_TEST(SameMathGivesTheSameBitsEverywhere) {
  u32 seed = 1, hash = 2166136261u;
  const auto next = [&] { return seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5, static_cast<float>(static_cast<i32>(seed)) / 2147483648.0f; };
  int wrong = 0;
  const auto take = [&](float value, double right) {
    hash = (hash ^ std::bit_cast<u32>(value)) * 16777619u;
    if (std::fabs(value - right) > std::fabs(right) * 1.2e-7) ++wrong;
  };
  for (int i = 0; i < 1000000; ++i) {
    const float x = next() * ((i & 1) != 0 ? 3.3f : 40.0f), y = next() * 3.0f;
    const double dx = x, dy = y;
    take(same::Sin(x), std::sin(dx));
    take(same::Cos(x), std::cos(dx));
    take(same::Atan2(y, x), std::atan2(dy, dx));
    take(same::Hypot(x, y), std::hypot(dx, dy));
    take(same::Exp(x), std::exp(dx));
    take(same::Log(std::fabs(x)), std::log(std::fabs(dx)));
  }
  CHECK(hash == 0x53975629u);
  CHECK(wrong == 0);
  CHECK(same::Atan2(0.0f, -1.0f) == 3.14159274f && std::signbit(same::Atan2(-0.0f, 1.0f)) && same::Exp(0.0f) == 1.0f && same::Log(1.0f) == 0.0f);
}
