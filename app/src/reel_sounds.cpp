#include "reel_sounds.h"

#include "ssx/core/types.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

namespace ssx::app {
namespace {

constexpr int kRate = 48000;
constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

template <class At>
Sound Make(float seconds, At&& at) {
  Sound sound{.rate = kRate, .channels = 1};
  const int frames = static_cast<int>(seconds * kRate);
  sound.samples.reserve(static_cast<size_t>(frames));
  for (int i = 0; i < frames; ++i) {
    const float t = static_cast<float>(i) / kRate;
    const float ends = std::min(1.0f, (seconds - t) / 0.005f);  // without a click at the end
    sound.samples.push_back(static_cast<i16>(std::clamp(at(t) * ends, -1.0f, 1.0f) * 32767.0f));
  }
  return sound;
}

}  // namespace

Sound MakeReelTick(float pitch) {
  std::minstd_rand rng(7);
  std::uniform_real_distribution<float> noise(-1.0f, 1.0f);
  return Make(0.07f, [&](float t) {
    const float wood = std::sin(kTurn * 880.0f * pitch * t) * std::exp(-t * 70.0f) + 0.4f * std::sin(kTurn * 2310.0f * pitch * t) * std::exp(-t * 140.0f);
    return 0.42f * wood + 0.30f * noise(rng) * std::exp(-t * 500.0f);
  });
}

// A thump, and a chord whose notes come one after the other.
Sound MakeReelStop() {
  return Make(1.8f, [](float t) {
    float out = 0.5f * std::sin(kTurn * (62.0f * t + 60.0f * (1.0f - std::exp(-t * 30.0f)) / 30.0f)) * std::exp(-t * 11.0f);
    constexpr float kNotes[] = {523.25f, 659.26f, 783.99f, 1046.5f};
    for (size_t n = 0; n < std::size(kNotes); ++n) {
      const float since = t - static_cast<float>(n) * 0.07f;
      if (since < 0.0f) continue;
      const float rises = std::min(1.0f, since / 0.004f);
      for (int h = 1; h <= 3; ++h) out += 0.15f * rises / static_cast<float>(h * h) * std::sin(kTurn * kNotes[n] * static_cast<float>(h) * since) * std::exp(-since * (2.6f + static_cast<float>(h)));
    }
    return out;
  });
}

}  // namespace ssx::app
