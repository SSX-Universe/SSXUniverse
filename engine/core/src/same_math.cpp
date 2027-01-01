#include "ssx/core/same_math.h"

#include <cmath>
#include <limits>

// Everything is worked out in doubles with nothing but + - * / and sqrt, which IEEE 754 fixes to the last bit, and rounded to
// a float once. The series are as short as those of the Windows library, which runs were ridden with up to 0.0.6: longer ones
// are closer to the truth, but gave another last bit about once in 400 times, and those runs went another way. What still
// differs from that library is less than one in ten thousand, near nothing. The build must not fuse a multiplication with an addition (cmake/SSXTargetDefaults.cmake).
namespace ssx::same {
namespace {

constexpr double kHalfPi = 1.5707963267948966;
constexpr double kPi = 3.141592653589793;

// An angle as what is left of it, at most an eighth of a turn, beyond a number of quarter turns.
struct Turned {
  double rest;
  int quarters;
};

Turned Turn(float angle) {
  // A quarter turn in two parts: the first has few enough digits that its multiples up to 2^20 are exact.
  constexpr double kHigh = 1.5707963267341256, kLow = 6.077100506506192e-11;
  double x = angle;
  if (std::fabs(x) > 1.0e6) x = std::fmod(x, 4.0 * kHalfPi);
  const double n = std::floor(x / kHalfPi + 0.5);
  return {(x - n * kHigh) - n * kLow, static_cast<int>(static_cast<long long>(n) & 3)};
}

double SinOf(double x) {
  const double t = x * x;
  double sum = 0.0;
  for (int n = 9; n >= 3; n -= 2) sum = (1.0 + sum) * -t / (n * (n - 1));
  return x + x * sum;
}

double CosOf(double x) {
  const double t = x * x;
  if (std::fabs(x) < 1.0 / 128.0) return 1.0 - t / 2.0;
  double sum = 0.0;
  for (int n = 10; n >= 2; n -= 2) sum = (1.0 + sum) * -t / (n * (n - 1));
  return 1.0 + sum;
}

float SinAt(Turned at) {
  const double value = (at.quarters & 1) != 0 ? CosOf(at.rest) : SinOf(at.rest);
  return static_cast<float>((at.quarters & 2) != 0 ? -value : value);
}

// For x from 0 to 1: from the nearest eighth, whose arc tangent is known, a short way on.
double AtanOf(double x) {
  if (x < 1.0e-4) return x;
  constexpr double kEighths[] = {0.0, 0.12435499454676144, 0.24497866312686414, 0.35877067027057225, 0.4636476090008061,
                                 0.5585993153435624, 0.6435011087932844, 0.7188299996216245, 0.7853981633974483};
  const int k = static_cast<int>(x * 8.0 + 0.5);
  const double from = k / 8.0, u = (x - from) / (1.0 + x * from), t = u * u;
  double sum = 0.0;
  for (int n = 15; n >= 3; n -= 2) sum = (1.0 / n + sum) * -t;
  return kEighths[k] + (u + u * sum);
}

}  // namespace

float Sin(float x) {
  if (!std::isfinite(x)) return std::numeric_limits<float>::quiet_NaN();
  if (x == 0.0f) return x;
  return SinAt(Turn(x));
}

float Cos(float x) {
  if (!std::isfinite(x)) return std::numeric_limits<float>::quiet_NaN();
  Turned at = Turn(x);
  at.quarters = (at.quarters + 1) & 3;
  return SinAt(at);
}

float Atan2(float y, float x) {
  if (std::isnan(x) || std::isnan(y)) return std::numeric_limits<float>::quiet_NaN();
  const double across = std::fabs(static_cast<double>(x)), up = std::fabs(static_cast<double>(y));
  double angle = 0.0;
  if (std::isinf(up)) {
    angle = std::isinf(across) ? kPi / 4.0 : kHalfPi;
  } else if (up > across) {
    angle = kHalfPi - AtanOf(across / up);
  } else if (up > 0.0) {
    angle = AtanOf(up / across);
  }
  if (std::signbit(x)) angle = kPi - angle;
  return std::copysign(static_cast<float>(angle), y);
}

float Hypot(float x, float y) {
  const double a = x, b = y;
  return static_cast<float>(std::sqrt(a * a + b * b));
}

float Exp(float x) {
  if (std::isnan(x)) return x;
  if (x > 89.0f) return std::numeric_limits<float>::infinity();
  if (x < -104.0f) return 0.0f;
  constexpr double kHigh = 0.6931471803691238, kLow = 1.9082149292705877e-10;  // ln 2 in two parts
  const double n = std::floor(x / 0.6931471805599453 + 0.5), r = (x - n * kHigh) - n * kLow;
  double sum = 1.0;
  for (int k = 14; k >= 1; --k) sum = 1.0 + sum * r / k;
  return static_cast<float>(std::ldexp(sum, static_cast<int>(n)));
}

float Log(float x) {
  if (std::isnan(x) || x < 0.0f) return std::numeric_limits<float>::quiet_NaN();
  if (x == 0.0f) return -std::numeric_limits<float>::infinity();
  if (std::isinf(x)) return x;
  int exponent = 0;
  double m = std::frexp(static_cast<double>(x), &exponent);
  if (m < 0.7071067811865476) m *= 2.0, --exponent;
  const double s = (m - 1.0) / (m + 1.0), t = s * s;
  double sum = 0.0;
  for (int n = 23; n >= 1; n -= 2) sum = 1.0 / n + sum * t;
  return static_cast<float>(exponent * 0.6931471805599453 + 2.0 * s * sum);
}

}  // namespace ssx::same
