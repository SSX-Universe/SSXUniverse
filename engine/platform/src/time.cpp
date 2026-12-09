#include "ssx/platform/time.h"

#include <SDL3/SDL_timer.h>

namespace ssx::platform {

double NowSeconds() {
  static const Uint64 freq = SDL_GetPerformanceFrequency();
  return static_cast<double>(SDL_GetPerformanceCounter()) / static_cast<double>(freq);
}

}  // namespace ssx::platform
